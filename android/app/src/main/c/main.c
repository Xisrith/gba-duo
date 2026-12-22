/* main.c: the libretro frontend of the duoboy APK (spec 9). One emulation thread owns the core from retro_init to
 * retro_deinit: it runs the frames, paced by the clock to the game's own rate, draws the two screens (video.c), feeds
 * the speaker (audio.c) and writes the save states. The Java shell (MainActivity) talks to it through the JNI entry
 * points at the end of this file, all called on the app's main thread: what they say waits under g_lock until the
 * emulation thread takes it between two frames, and those that must be done before they return wait for it.
 *
 * The core is used as core/README.md's "What a frontend must know" says, with core/tools/duo-run as the model. */
#include "app.h"

#include "ScreenProfile.h"
#include "duo.h"
#include "duo_screens.h"

#include <libretro.h>

#include <android/keycodes.h>
#include <android/native_window_jni.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#define PATH_SIZE 1024

/* Why the game stands still (setPaused's reasons, MainActivity's PAUSE_*). */
enum { PAUSE_MENU = 1, PAUSE_AWAY = 2, PAUSE_DEBUG = 4 };

/* A key press is held for at least this many frames, so that one shorter than a frame is not lost (the old app's
 * InputMapper.TAP_FRAMES; `adb shell input keyevent` sends down and up within a millisecond or two). */
#define TAP_FRAMES 3

/* ---- between the main thread and the emulation thread, under g_lock ---- */

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_changed = PTHREAD_COND_INITIALIZER;
static pthread_t g_thread;
static bool g_alive;    /* there is an emulation thread (from start to stop) */
static int g_loaded;    /* 0: loading; 1: the game runs; -1: it did not load */
static bool g_quit;
static unsigned g_pause; /* PAUSE_* bits; any set: no frames run */
static bool g_paused;    /* the emulation thread's answer to g_pause */

static char g_romPath[PATH_SIZE];
static char g_saveDirectory[PATH_SIZE];
static char g_savePath[PATH_SIZE];         /* the in-game save: <save directory>/<ROM name>.sav */
static char g_initialStatePath[PATH_SIZE]; /* optional save state loaded right after the ROM (empty: cold boot) */
static char g_autoStatePath[PATH_SIZE];    /* dedicated auto-resume slot written periodically and on pause/quit */

/* The two windows as Java last gave them, and whether the emulation thread has yet to take each. */
static ANativeWindow* g_window[SCREEN_COUNT];
static bool g_windowNew[SCREEN_COUNT];

/* The two displays as Android reports them. */
static struct {
	struct ScreenInfo top, bottom;
	bool hasBottom;
	bool changed;
} g_displays;

static struct {
	char path[PATH_SIZE];
	bool save;
	bool pending;
	bool ok;
} g_stateRequest;

/* ---- read by the emulation thread every frame, set by the main thread ---- */

static atomic_uint g_held;         /* libretro joypad bits held */
static atomic_uint g_edges;        /* those pressed since the emulation thread last looked */
static atomic_bool g_fastHeld;     /* the fast-forward button */
static atomic_int g_fastSpeed = 4; /* the menu's fast-forward speed */
static atomic_int g_fastLock;      /* a debug extra: fast-forward on at this speed, button or not (under 2: off) */

/* ---- the emulation thread's own ---- */

static unsigned g_keys;           /* this frame's joypad bits */
static unsigned g_tap[16];        /* frames each bit is still held for after its press */
static int g_speed = 1;           /* frames per shown frame now: 1, or the fast-forward speed */
static unsigned g_frame;          /* retro_run calls since the game or a debug extra's state was loaded */
static unsigned g_bottomCanvasW, g_bottomCanvasH;
static uint8_t* g_saveShadow;     /* last save RAM bytes written to or loaded from disk */
static size_t g_saveShadowSize;
static int64_t g_lastSaveCheck;
#define SAVE_CHECK_INTERVAL_NS 2000000000LL /* flush dirty save RAM at least every 2 seconds */

/* Non-blocking periodic auto-save writer so instant SIGKILL (e.g. GammaOS Nano Home/hold-Back) still has a recent state. */
#define AUTO_SAVE_INTERVAL_NS 5000000000LL /* serialize and write <ROM>.auto.ss every 5 seconds while unpaused */
static pthread_mutex_t g_autoLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_autoCond = PTHREAD_COND_INITIALIZER;
static pthread_t g_autoThread;
static bool g_autoAlive;
static bool g_autoQuit;
static bool g_autoPending;
static bool g_autoBusy;
static uint8_t* g_autoBuf;
static size_t g_autoBufSize;
static int64_t g_lastAutoSave;
static struct {
	int64_t from;
	unsigned runs;
	double runMs, runMsMax;
	unsigned late;      /* times the loop fell more than two frames behind the clock and started counting afresh */
	unsigned bottomNew; /* bottom frames that were a picture, not NULL */
	unsigned topW, topH;
} g_stats;

static int64_t now_ns(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (int64_t) time.tv_sec * 1000000000LL + time.tv_nsec;
}

static void sleep_until(int64_t when) {
	struct timespec time = { (time_t) (when / 1000000000LL), (long) (when % 1000000000LL) };
	clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &time, NULL);
}

/* ---- the debug extras (the debug build type only): a scripted walk as core/tools/duo-run runs one ---- */

#if DUOBOY_DEBUG_EXTRAS
static struct {
	bool pending;
	char state[PATH_SIZE];
	char keys[2048];
	int frames, fast, correction, smooth;
} g_debug;

struct KeyEvent {
	unsigned first, last, every, hold, keys;
};
static struct KeyEvent g_events[64];
static unsigned g_eventCount;
static unsigned g_frameLimit; /* the game freezes after this many frames; 0: never */

/* duo-run's --keys: events FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD], separated by spaces or commas. */
static void script_parse(const char* script) {
	static const struct {
		const char* name;
		unsigned id;
	} names[] = {
		{ "A", RETRO_DEVICE_ID_JOYPAD_A },         { "B", RETRO_DEVICE_ID_JOYPAD_B },
		{ "SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT }, { "START", RETRO_DEVICE_ID_JOYPAD_START },
		{ "RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT }, { "LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT },
		{ "UP", RETRO_DEVICE_ID_JOYPAD_UP },       { "DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN },
		{ "R", RETRO_DEVICE_ID_JOYPAD_R },         { "L", RETRO_DEVICE_ID_JOYPAD_L },
	};
	g_eventCount = 0;
	const char* at = script;
	while (*at && g_eventCount < sizeof(g_events) / sizeof(*g_events)) {
		at += strspn(at, ", \t\r\n");
		if (!*at) {
			break;
		}
		struct KeyEvent event = { .hold = 4 };
		char* end;
		event.first = (unsigned) strtoul(at, &end, 10);
		event.last = event.first;
		if (*end == '-') {
			event.last = (unsigned) strtoul(end + 1, &end, 10);
			event.every = *end == '/' ? (unsigned) strtoul(end + 1, &end, 10) : 0;
		}
		bool ok = *end == ':' && event.first && event.last >= event.first && (event.last == event.first || event.every);
		while (ok && (*end == ':' || *end == '+')) {
			size_t length = strcspn(++end, "+*, \t\r\n");
			unsigned key = 0;
			for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
				if (strlen(names[i].name) == length && memcmp(names[i].name, end, length) == 0) {
					key = 1u << names[i].id;
				}
			}
			ok = key != 0;
			event.keys |= key;
			end += length;
		}
		if (ok && *end == '*') {
			event.hold = (unsigned) strtoul(end + 1, &end, 10);
		}
		if (!ok || !event.hold || (*end && !strchr(", \t\r\n", *end))) {
			LOGE("debug: bad key event at \"%s\"", at);
			break;
		}
		g_events[g_eventCount++] = event;
		at = end;
	}
}

/* The script's keys for a frame (frames count from 1), as duo-run's keys_at. */
static unsigned script_keys(unsigned frame) {
	unsigned keys = 0;
	for (unsigned i = 0; i < g_eventCount; ++i) {
		const struct KeyEvent* event = &g_events[i];
		if (frame < event->first) {
			continue;
		}
		unsigned since = frame - event->first;
		if (event->every) {
			if (since / event->every > (event->last - event->first) / event->every) {
				continue;
			}
			since %= event->every;
		}
		if (since < event->hold) {
			keys |= event->keys;
		}
	}
	return keys;
}
#endif

/* ---- the core's callbacks ---- */

static void log_print(enum retro_log_level level, const char* format, ...) {
	static const int priority[] = { ANDROID_LOG_DEBUG, ANDROID_LOG_INFO, ANDROID_LOG_WARN, ANDROID_LOG_ERROR };
	char line[512];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	line[strcspn(line, "\n")] = '\0';
	__android_log_print(priority[level <= RETRO_LOG_ERROR ? level : RETRO_LOG_ERROR], LOG_TAG, "core: %s", line);
}

static bool environment(unsigned command, void* data) {
	switch (command) {
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
		return *(const enum retro_pixel_format*) data == RETRO_PIXEL_FORMAT_XRGB8888;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
		*(const char**) data = g_saveDirectory;
		return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
		((struct retro_log_callback*) data)->log = log_print;
		return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
	case RETRO_ENVIRONMENT_SET_GEOMETRY:
	case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
	case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
		return true;
	default:
		return false; /* the core has no options and asks for nothing else */
	}
}

/* The top frame: its size changes from frame to frame (duo.h's rule 2); video.c centres whatever arrives. */
static void video_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
	if (data) {
		video_frame(SCREEN_TOP, data, width, height, pitch);
		g_stats.topW = width;
		g_stats.topH = height;
	}
}

/* The bottom frame, before the top frame of the same retro_run: the bottom canvas; NULL: the picture the screen
 * already shows. */
static void bottom_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
	if (data) {
		video_frame(SCREEN_BOTTOM, data, width, height, pitch);
		++g_stats.bottomNew;
	}
}

static void audio_sample(int16_t left, int16_t right) {
	(void) left;
	(void) right;
}

static size_t audio_sample_batch(const int16_t* data, size_t pairs) {
	audio_push(data, pairs, g_speed);
	return pairs;
}

static void input_poll(void) {
}

static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
	if (port != 0 || device != RETRO_DEVICE_JOYPAD || index != 0) {
		return 0;
	}
	return id == RETRO_DEVICE_ID_JOYPAD_MASK ? (int16_t) g_keys : (int16_t) ((g_keys >> id) & 1);
}

/* ---- the emulation thread ---- */

/* The buttons for the next frame: those held, and each for TAP_FRAMES frames from its press. */
static unsigned keys_now(void) {
	unsigned edges = atomic_exchange(&g_edges, 0);
	unsigned keys = atomic_load(&g_held);
	for (unsigned bit = 0; bit < 16; ++bit) {
		if (edges & (1u << bit)) {
			g_tap[bit] = TAP_FRAMES;
		}
		if (g_tap[bit]) {
			--g_tap[bit];
			keys |= 1u << bit;
		}
	}
#if DUOBOY_DEBUG_EXTRAS
	keys |= script_keys(g_frame + 1);
#endif
	return keys;
}

/* Written beside the target and renamed over it, so a failed write or SIGKILL never leaves half a state. */
static bool state_write_file(const char* path, const void* data, size_t size) {
	char temp[PATH_SIZE + 8];
	snprintf(temp, sizeof(temp), "%s.tmp", path);
	FILE* file = fopen(temp, "wb");
	bool ok = file && fwrite(data, 1, size, file) == size && fflush(file) == 0 && fsync(fileno(file)) == 0;
	if (file) {
		ok = fclose(file) == 0 && ok;
	}
	ok = ok && rename(temp, path) == 0;
	if (!ok) {
		remove(temp);
	}
	return ok;
}

static void* auto_save_thread(void* unused) {
	(void) unused;
	for (;;) {
		pthread_mutex_lock(&g_autoLock);
		while (!g_autoPending && !g_autoQuit) {
			pthread_cond_wait(&g_autoCond, &g_autoLock);
		}
		if (g_autoQuit && !g_autoPending) {
			pthread_mutex_unlock(&g_autoLock);
			break;
		}
		g_autoPending = false;
		g_autoBusy = true;
		pthread_mutex_unlock(&g_autoLock);

		if (!state_write_file(g_autoStatePath, g_autoBuf, g_autoBufSize)) {
			LOGW("state: periodic auto-save failed for %s", g_autoStatePath);
		}

		pthread_mutex_lock(&g_autoLock);
		g_autoBusy = false;
		pthread_cond_broadcast(&g_autoCond);
		pthread_mutex_unlock(&g_autoLock);
	}
	return NULL;
}

static void auto_save_start(void) {
	if (!g_autoStatePath[0]) {
		return;
	}
	size_t size = retro_serialize_size();
	if (!size) {
		return;
	}
	g_autoBuf = malloc(size);
	if (!g_autoBuf) {
		return;
	}
	g_autoBufSize = size;
	g_autoQuit = false;
	g_autoPending = false;
	g_autoBusy = false;
	if (pthread_create(&g_autoThread, NULL, auto_save_thread, NULL) != 0) {
		free(g_autoBuf);
		g_autoBuf = NULL;
		g_autoBufSize = 0;
		return;
	}
	g_autoAlive = true;
	g_lastAutoSave = now_ns();
}

static void auto_save_wait_idle(bool dropPending) {
	if (!g_autoAlive) {
		return;
	}
	pthread_mutex_lock(&g_autoLock);
	if (dropPending) {
		g_autoPending = false;
	}
	while (g_autoBusy || (!dropPending && g_autoPending)) {
		pthread_cond_wait(&g_autoCond, &g_autoLock);
	}
	pthread_mutex_unlock(&g_autoLock);
}

static void auto_save_tick(int64_t now) {
	if (!g_autoAlive || now - g_lastAutoSave < AUTO_SAVE_INTERVAL_NS) {
		return;
	}
	g_lastAutoSave = now;
	pthread_mutex_lock(&g_autoLock);
	if (!g_autoPending && !g_autoBusy && g_autoBuf) {
		if (retro_serialize(g_autoBuf, g_autoBufSize)) {
			g_autoPending = true;
			pthread_cond_signal(&g_autoCond);
		}
	}
	pthread_mutex_unlock(&g_autoLock);
}

static void auto_save_stop(void) {
	if (!g_autoAlive) {
		return;
	}
	pthread_mutex_lock(&g_autoLock);
	g_autoPending = false;
	g_autoQuit = true;
	pthread_cond_broadcast(&g_autoCond);
	pthread_mutex_unlock(&g_autoLock);
	pthread_join(g_autoThread, NULL);
	free(g_autoBuf);
	g_autoBuf = NULL;
	g_autoBufSize = 0;
	g_autoAlive = false;
}

static bool state_save(const char* path) {
	if (g_autoAlive && strcmp(path, g_autoStatePath) == 0) {
		auto_save_wait_idle(true);
	}
	size_t size = retro_serialize_size();
	void* data = size ? malloc(size) : NULL;
	bool ok = data && retro_serialize(data, size) && state_write_file(path, data, size);
	free(data);
	return ok;
}

static bool state_load(const char* path) {
	FILE* file = fopen(path, "rb");
	if (!file) {
		return false;
	}
	fseek(file, 0, SEEK_END);
	long size = ftell(file);
	fseek(file, 0, SEEK_SET);
	void* data = size > 0 ? malloc((size_t) size) : NULL;
	bool ok = data && fread(data, 1, (size_t) size, file) == (size_t) size && retro_unserialize(data, (size_t) size);
	free(data);
	fclose(file);
	return ok;
}

/* Loads an existing .sav file into the core's RETRO_MEMORY_SAVE_RAM buffer and snapshots it for dirty detection. */
static void save_load(void) {
	free(g_saveShadow);
	g_saveShadow = NULL;
	g_saveShadowSize = 0;

	void* mem = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
	size_t size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
	if (!mem || !size) {
		return;
	}
	FILE* file = fopen(g_savePath, "rb");
	if (file) {
		size_t got = fread(mem, 1, size, file);
		fclose(file);
		LOGI("save: loaded %zu bytes from %s", got, g_savePath);
	}
	g_saveShadow = malloc(size);
	if (g_saveShadow) {
		memcpy(g_saveShadow, mem, size);
		g_saveShadowSize = size;
	}
	g_lastSaveCheck = now_ns();
}

/* Atomically writes RETRO_MEMORY_SAVE_RAM to g_savePath if its bytes changed since the last load or flush. */
static void save_flush(void) {
	const void* mem = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
	size_t size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
	if (!mem || !size) {
		return;
	}
	if (g_saveShadow && size <= g_saveShadowSize && memcmp(mem, g_saveShadow, size) == 0) {
		return;
	}
	char temp[PATH_SIZE + 8];
	snprintf(temp, sizeof(temp), "%s.tmp", g_savePath);
	FILE* file = fopen(temp, "wb");
	bool ok = file && fwrite(mem, 1, size, file) == size && fflush(file) == 0 && fsync(fileno(file)) == 0;
	if (file) {
		ok = fclose(file) == 0 && ok;
	}
	ok = ok && rename(temp, g_savePath) == 0;
	if (!ok) {
		remove(temp);
		LOGE("save: failed to write %s", g_savePath);
		return;
	}
	if (!g_saveShadow || size > g_saveShadowSize) {
		uint8_t* grown = realloc(g_saveShadow, size);
		if (grown) {
			g_saveShadow = grown;
			g_saveShadowSize = size;
		}
	}
	if (g_saveShadow && size <= g_saveShadowSize) {
		memcpy(g_saveShadow, mem, size);
	}
	LOGI("save: wrote %zu bytes to %s", size, g_savePath);
}

static void save_free(void) {
	free(g_saveShadow);
	g_saveShadow = NULL;
	g_saveShadowSize = 0;
}

/* Under g_lock: what the main thread left for the emulation thread. playing: the game is loaded (a state can be). */
static void take(bool playing) {
	for (int screen = 0; screen < SCREEN_COUNT; ++screen) {
		if (g_windowNew[screen]) {
			g_windowNew[screen] = false;
			video_set_window(screen, g_window[screen]);
			pthread_cond_broadcast(&g_changed);
		}
	}
	if (g_displays.changed) {
		g_displays.changed = false;
		/* The old app's rule (core/gfx/ScreenProfile.c): the top as tall as its screen allows at the game's shape, the
		 * bottom at the whole scale that gives one game pixel the same physical size on both. */
		struct ScreenProfile profile;
		ScreenProfile_init(&profile, &g_displays.top, g_displays.hasBottom ? &g_displays.bottom : NULL, NULL);
		char line[ScreenProfile_DESCRIBE_MAX];
		ScreenProfile_describe(&profile, line, sizeof(line));
		LOGI("screens: %s", line);
		unsigned w = profile.hasBottom ? (unsigned) profile.bottomCanvas.width : 0;
		unsigned h = profile.hasBottom ? (unsigned) profile.bottomCanvas.height : 0;
		w = w > 512 ? 512 : w; /* the core's largest bottom canvas (duo_screens.h) */
		h = h > 384 ? 384 : h;
		retro_duo_set_screens((unsigned) profile.topCanvas.width, (unsigned) profile.topCanvas.height, w, h);
		video_set_scales(profile.topScale, profile.hasBottom ? profile.bottomScale : 1.0f);
		if (w != g_bottomCanvasW || h != g_bottomCanvasH) {
			g_bottomCanvasW = w;
			g_bottomCanvasH = h;
			video_frame(SCREEN_BOTTOM, NULL, 0, 0, 0); /* black until the core's first frame for the new canvas */
		}
	}
	if (!playing) {
		return;
	}
#if DUOBOY_DEBUG_EXTRAS
	if (g_debug.pending) {
		g_debug.pending = false;
		if (g_debug.state[0]) {
			LOGI("debug: state %s %s", g_debug.state, state_load(g_debug.state) ? "loaded" : "NOT loaded");
		}
		script_parse(g_debug.keys);
		g_frame = 0;
		g_frameLimit = g_debug.frames > 0 ? (unsigned) g_debug.frames : 0;
		g_pause &= ~(unsigned) PAUSE_DEBUG;
		if (g_debug.fast >= 0) {
			atomic_store(&g_fastLock, g_debug.fast);
		}
		if (g_debug.correction >= 0) {
			video_set_color_correction(g_debug.correction != 0);
		}
		if (g_debug.smooth >= 0) {
			video_set_smooth(g_debug.smooth != 0);
		}
	}
#endif
	if (g_stateRequest.pending) {
		g_stateRequest.ok = g_stateRequest.save ? state_save(g_stateRequest.path) : state_load(g_stateRequest.path);
		g_stateRequest.pending = false;
		pthread_cond_broadcast(&g_changed);
	}
}

/* A new second of the stats line, from now. */
static void stats_restart(int64_t now) {
	g_stats.from = now;
	g_stats.runs = 0;
	g_stats.runMs = 0.0;
	g_stats.runMsMax = 0.0;
	g_stats.late = 0;
	g_stats.bottomNew = 0;
}

/* Once a second while the game runs: the line milestone 5 measures by (android/README.md names its fields). */
static void stats_log(int64_t now, double coreFps) {
	if (now - g_stats.from < 1000000000LL) {
		return;
	}
	double fps = g_stats.runs / ((double) (now - g_stats.from) / 1e9);
	int underruns, queued, target;
	audio_stats(&underruns, &queued, &target);
	LOGI("stats: frame=%u fps=%.2f speed=%.2f ff=%d run_avg_ms=%.3f run_max_ms=%.3f late=%u underruns=%d queued=%d "
	     "target=%d top=%ux%u bottom_new=%u",
	     g_frame, fps, fps / coreFps, g_speed > 1 ? g_speed : 0, g_stats.runs ? g_stats.runMs / g_stats.runs : 0.0, g_stats.runMsMax,
	     g_stats.late, underruns, queued, target, g_stats.topW, g_stats.topH, g_stats.bottomNew);
	stats_restart(now);
}

static void* emu_thread(void* unused) {
	(void) unused;
	/* Above the UI work, the level Android gives display work (the old app's EmuThread): the frame loop and the speaker
	 * it feeds are not pushed behind other threads. */
	setpriority(PRIO_PROCESS, 0, -8);

	retro_set_environment(environment);
	retro_set_video_refresh(video_refresh);
	retro_set_audio_sample(audio_sample);
	retro_set_audio_sample_batch(audio_sample_batch);
	retro_set_input_poll(input_poll);
	retro_set_input_state(input_state);
	retro_init();
	retro_duo_set_bottom_refresh(bottom_refresh);
	memset(g_tap, 0, sizeof(g_tap));
	memset(&g_stats, 0, sizeof(g_stats));
	g_frame = 0;
	g_bottomCanvasW = 0;
	g_bottomCanvasH = 0;

#if DUOBOY_DEBUG_EXTRAS
	g_eventCount = 0;
	g_frameLimit = 0;
#endif

	pthread_mutex_lock(&g_lock);
	take(false); /* the canvases, before retro_load_game */
	pthread_mutex_unlock(&g_lock);
	struct retro_game_info game = { .path = g_romPath };
	bool loaded = retro_load_game(&game);
	if (loaded) {
		save_load();
		if (g_initialStatePath[0]) {
			bool stateOk = state_load(g_initialStatePath);
			LOGI("state: initial %s %s", g_initialStatePath, stateOk ? "loaded" : "NOT loaded");
		}
		auto_save_start();
	}
	pthread_mutex_lock(&g_lock);
	g_loaded = loaded ? 1 : -1;
	pthread_cond_broadcast(&g_changed);
	pthread_mutex_unlock(&g_lock);
	if (!loaded) {
		retro_deinit();
		video_close();
		return NULL;
	}

	struct retro_system_av_info info;
	retro_get_system_av_info(&info);
	const int64_t period = (int64_t) (1e9 / info.timing.fps);
	LOGI("playing %s at %.4f frames a second, saves in %s", g_romPath, info.timing.fps, g_saveDirectory);
	audio_start();
	int64_t next = now_ns();
	g_stats.from = next;

	for (;;) {
		pthread_mutex_lock(&g_lock);
		if (g_quit) {
			pthread_mutex_unlock(&g_lock);
			break;
		}
		take(true);
		bool paused = g_pause != 0;
		if (paused != g_paused) {
			g_paused = paused;
			if (paused) {
				audio_stop(); /* what is queued does not play on after the game stopped */
				save_flush();
			} else {
				audio_start();
				next = now_ns();
				stats_restart(next);
			}
			pthread_cond_broadcast(&g_changed);
		}
		pthread_mutex_unlock(&g_lock);

		if (paused) {
			/* A window that came back while the game stands still gets its picture again. */
			video_present(SCREEN_TOP, false);
			video_present(SCREEN_BOTTOM, false);
			sleep_until(now_ns() + 16000000LL);
			continue;
		}

		int lock = atomic_load(&g_fastLock);
		g_speed = lock >= 2 ? lock : atomic_load(&g_fastHeld) ? atomic_load(&g_fastSpeed) : 1;
		for (int i = 0; i < g_speed; ++i) {
			g_keys = keys_now();
			int64_t from = now_ns();
			retro_run();
			double took = (double) (now_ns() - from) / 1e6;
			++g_stats.runs;
			g_stats.runMs += took;
			if (took > g_stats.runMsMax) {
				g_stats.runMsMax = took;
			}
			++g_frame;
#if DUOBOY_DEBUG_EXTRAS
			if (g_frame == g_frameLimit) {
				pthread_mutex_lock(&g_lock);
				g_pause |= PAUSE_DEBUG;
				pthread_mutex_unlock(&g_lock);
				LOGI("debug: frozen after frame %u", g_frame);
				break;
			}
#endif
		}
		/* Both screens show the same emulated frame: the bottom when its picture changed, then the top. */
		video_present(SCREEN_BOTTOM, false);
		video_present(SCREEN_TOP, true);

		/* The game's own rate by the clock (the speaker follows by its rate control); fast-forward: g_speed frames in
		 * the time of one. A loop that fell far behind does not run to catch up. */
		next += period;
		int64_t now = now_ns();
		if (now - g_lastSaveCheck >= SAVE_CHECK_INTERVAL_NS) {
			g_lastSaveCheck = now;
			save_flush();
		}
		auto_save_tick(now);
		stats_log(now, info.timing.fps);
		if (now < next) {
			sleep_until(next);
		} else if (now - next > 2 * period) {
			next = now;
			++g_stats.late;
		}
	}

	audio_stop();
	auto_save_stop();
	save_flush();
	retro_unload_game(); /* the core logs its own stats line */
	save_free();
	retro_deinit();
	video_close();
	return NULL;
}

/* ---- JNI: com.xisrith.duoboy.Native, on the app's main thread ---- */

static void string_copy(JNIEnv* env, jstring from, char* to, size_t size) {
	to[0] = '\0';
	if (from) {
		const char* text = (*env)->GetStringUTFChars(env, from, NULL);
		if (text) {
			snprintf(to, size, "%s", text);
			(*env)->ReleaseStringUTFChars(env, from, text);
		}
	}
}

/* Starts the game and waits until it is loaded; false when it does not load (no emulation thread is left then).
 * initialState (nullable): a save state loaded right after the ROM; a missing or unreadable file falls back to cold boot.
 * autoState (nullable): dedicated auto-resume slot written periodically on a background thread so SIGKILL preserves progress. */
JNIEXPORT jboolean JNICALL Java_com_xisrith_duoboy_Native_start(JNIEnv* env, jclass class, jstring rom,
                                                                jstring saveDirectory, jstring initialState,
                                                                jstring autoState) {
	(void) class;
	pthread_mutex_lock(&g_lock);
	if (g_alive) {
		pthread_mutex_unlock(&g_lock);
		return JNI_FALSE;
	}
	string_copy(env, rom, g_romPath, sizeof(g_romPath));
	string_copy(env, saveDirectory, g_saveDirectory, sizeof(g_saveDirectory));
	string_copy(env, initialState, g_initialStatePath, sizeof(g_initialStatePath));
	string_copy(env, autoState, g_autoStatePath, sizeof(g_autoStatePath));
	/* The core's own rule for the save's name (core/libretro/libretro.c save_path). */
	const char* name = strrchr(g_romPath, '/');
	name = name ? name + 1 : g_romPath;
	const char* dot = strrchr(name, '.');
	snprintf(g_savePath, sizeof(g_savePath), "%s/%.*s.sav", g_saveDirectory, dot ? (int) (dot - name) : (int) strlen(name),
	         name);
	g_quit = false;
	g_pause = 0;
	g_paused = false;
	g_loaded = 0;
	g_stateRequest.pending = false;
	atomic_store(&g_held, 0);
	atomic_store(&g_edges, 0);
	atomic_store(&g_fastHeld, false);
	atomic_store(&g_fastSpeed, 4);
	atomic_store(&g_fastLock, 0);
	for (int screen = 0; screen < SCREEN_COUNT; ++screen) {
		g_windowNew[screen] = g_window[screen] != NULL;
	}
	g_displays.changed = true;
	if (pthread_create(&g_thread, NULL, emu_thread, NULL) != 0) {
		pthread_mutex_unlock(&g_lock);
		return JNI_FALSE;
	}
	g_alive = true;
	while (g_loaded == 0) {
		pthread_cond_wait(&g_changed, &g_lock);
	}
	bool ok = g_loaded > 0;
	pthread_mutex_unlock(&g_lock);
	if (!ok) {
		pthread_join(g_thread, NULL);
		pthread_mutex_lock(&g_lock);
		g_alive = false;
		pthread_mutex_unlock(&g_lock);
	}
	return ok;
}

/* Unloads the game (the core closes the save) and ends the emulation thread. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_stop(JNIEnv* env, jclass class) {
	(void) env;
	(void) class;
	pthread_mutex_lock(&g_lock);
	bool alive = g_alive;
	g_quit = true;
	pthread_mutex_unlock(&g_lock);
	if (alive) {
		pthread_join(g_thread, NULL);
		pthread_mutex_lock(&g_lock);
		g_alive = false;
		pthread_mutex_unlock(&g_lock);
	}
}

/* A screen's surface (0 the top, 1 the bottom), or null when it is gone. Returns once the emulation thread draws on
 * the old one no more. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_setSurface(JNIEnv* env, jclass class, jint screen, jobject surface) {
	(void) class;
	ANativeWindow* window = surface ? ANativeWindow_fromSurface(env, surface) : NULL;
	pthread_mutex_lock(&g_lock);
	ANativeWindow* old = g_window[screen];
	g_window[screen] = window;
	g_windowNew[screen] = true;
	while (g_alive && g_windowNew[screen]) {
		pthread_cond_wait(&g_changed, &g_lock);
	}
	pthread_mutex_unlock(&g_lock);
	if (old) {
		ANativeWindow_release(old);
	}
}

/* The two displays in real pixels with the dots per inch Android reports; bottomWidth 0: no bottom screen. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_setScreens(JNIEnv* env, jclass class, jint topWidth, jint topHeight,
                                                                 jfloat topXdpi, jfloat topYdpi, jint bottomWidth,
                                                                 jint bottomHeight, jfloat bottomXdpi, jfloat bottomYdpi) {
	(void) env;
	(void) class;
	struct ScreenInfo top = { 0, topWidth, topHeight, topXdpi, topYdpi, 0.0f };
	struct ScreenInfo bottom = { 1, bottomWidth, bottomHeight, bottomXdpi, bottomYdpi, 0.0f };
	bool hasBottom = bottomWidth > 0 && bottomHeight > 0;
	pthread_mutex_lock(&g_lock);
	if (memcmp(&top, &g_displays.top, sizeof(top)) != 0 || hasBottom != g_displays.hasBottom ||
	    (hasBottom && memcmp(&bottom, &g_displays.bottom, sizeof(bottom)) != 0)) {
		g_displays.top = top;
		g_displays.bottom = bottom;
		g_displays.hasBottom = hasBottom;
		g_displays.changed = true;
	}
	pthread_mutex_unlock(&g_lock);
}

/* Stops or lets go the game for one reason (1 the menu, 2 the app is away). Returns once the game stands still, the
 * speaker is quiet and the in-game save is on the disk, or once it runs again. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_setPaused(JNIEnv* env, jclass class, jint reason, jboolean paused) {
	(void) env;
	(void) class;
	pthread_mutex_lock(&g_lock);
	g_pause = paused ? g_pause | (unsigned) reason : g_pause & ~(unsigned) reason;
	while (g_alive && g_paused != (g_pause != 0)) {
		pthread_cond_wait(&g_changed, &g_lock);
	}
	pthread_mutex_unlock(&g_lock);
}

/* A gamepad key: the old app's default mapping (controls/ControlScheme.kt DEFAULT), fixed. True when it is the game's. */
JNIEXPORT jboolean JNICALL Java_com_xisrith_duoboy_Native_key(JNIEnv* env, jclass class, jint keyCode, jboolean down) {
	(void) env;
	(void) class;
	static const struct {
		int32_t keyCode;
		unsigned id;
	} buttons[] = {
		{ AKEYCODE_BUTTON_A, RETRO_DEVICE_ID_JOYPAD_A },         { AKEYCODE_BUTTON_B, RETRO_DEVICE_ID_JOYPAD_B },
		{ AKEYCODE_BUTTON_L1, RETRO_DEVICE_ID_JOYPAD_L },        { AKEYCODE_BUTTON_R1, RETRO_DEVICE_ID_JOYPAD_R },
		{ AKEYCODE_BUTTON_START, RETRO_DEVICE_ID_JOYPAD_START }, { AKEYCODE_BUTTON_SELECT, RETRO_DEVICE_ID_JOYPAD_SELECT },
		{ AKEYCODE_DPAD_UP, RETRO_DEVICE_ID_JOYPAD_UP },         { AKEYCODE_DPAD_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN },
		{ AKEYCODE_DPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT },     { AKEYCODE_DPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT },
	};
	for (size_t i = 0; i < sizeof(buttons) / sizeof(*buttons); ++i) {
		if (buttons[i].keyCode == keyCode) {
			unsigned bit = 1u << buttons[i].id;
			if (down) {
				if (!(atomic_fetch_or(&g_held, bit) & bit)) {
					atomic_fetch_or(&g_edges, bit);
				}
			} else {
				atomic_fetch_and(&g_held, ~bit);
			}
			return JNI_TRUE;
		}
	}
	if (keyCode == AKEYCODE_BUTTON_R2) { /* fast-forward while held */
		atomic_store(&g_fastHeld, down);
		return JNI_TRUE;
	}
	return JNI_FALSE;
}

/* Lifts every held key: the window lost the focus or the menu opened, and the key-up may never arrive. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_releaseKeys(JNIEnv* env, jclass class) {
	(void) env;
	(void) class;
	atomic_store(&g_held, 0);
	atomic_store(&g_edges, 0);
	atomic_store(&g_fastHeld, false);
}

/* Writes (save) or loads a save state, between two frames; returns whether it worked. */
JNIEXPORT jboolean JNICALL Java_com_xisrith_duoboy_Native_state(JNIEnv* env, jclass class, jstring path, jboolean save) {
	(void) class;
	pthread_mutex_lock(&g_lock);
	bool ok = false;
	if (g_alive) {
		string_copy(env, path, g_stateRequest.path, sizeof(g_stateRequest.path));
		g_stateRequest.save = save;
		g_stateRequest.pending = true;
		while (g_stateRequest.pending) {
			pthread_cond_wait(&g_changed, &g_lock);
		}
		ok = g_stateRequest.ok;
	}
	pthread_mutex_unlock(&g_lock);
	return ok;
}

/* The menu's fast-forward speed: frames run in the time of one while the fast-forward button is held. */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_Native_setFastForward(JNIEnv* env, jclass class, jint speed) {
	(void) env;
	(void) class;
	atomic_store(&g_fastSpeed, speed < 2 ? 2 : speed);
}

#if DUOBOY_DEBUG_EXTRAS
/* The debug build's extras (DebugExtras.java), for the running game or the one about to start: load a state file
 * (NULL: none), then press the script's keys (NULL: none) at its frames, counted from here, and freeze after `frames`
 * frames (0: run on); fast: fast-forward locked on at that speed (0 or 1: off; negative: as it is); correction: the
 * colour correction, smooth: the top screen's smoothing, off (0) or on (1; negative: as it is). */
JNIEXPORT void JNICALL Java_com_xisrith_duoboy_DebugExtras_debug(JNIEnv* env, jclass class, jstring state, jstring keys,
                                                                 jint frames, jint fast, jint correction, jint smooth) {
	(void) class;
	pthread_mutex_lock(&g_lock);
	string_copy(env, state, g_debug.state, sizeof(g_debug.state));
	string_copy(env, keys, g_debug.keys, sizeof(g_debug.keys));
	g_debug.frames = frames;
	g_debug.fast = fast;
	g_debug.correction = correction;
	g_debug.smooth = smooth;
	g_debug.pending = true;
	pthread_mutex_unlock(&g_lock);
}
#endif
