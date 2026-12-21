/* duo-run: a headless libretro frontend for the duoboy core's tests and captures. Loads the built core, loads a
 * ROM (and a state), presses scripted keys, runs frames, writes the top and bottom pictures, prints CRCs, timings and
 * memory. It takes both outputs of the core: the two frames of duo.h (whose rules it checks on every frame) and the
 * one stacked frame, and with --screens shows either as the same two canvases. Run it without arguments for the
 * options. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <libretro.h>

#include "duo.h"
#include "duo_screens.h"
#include "png.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define PSAPI_VERSION 2 /* GetProcessMemoryInfo from kernel32, no psapi.dll */
#include <windows.h>
#include <psapi.h>
#else
#include <dlfcn.h>
#include <time.h>
#endif

/* ---- the platform: load a library, read a clock, read the process's memory ---- */

typedef void (*symbol_t)(void);

#ifdef _WIN32
static HMODULE g_library;

static bool library_open(const char* path) {
	g_library = LoadLibraryA(path);
	return g_library != NULL;
}

static symbol_t library_symbol(const char* name) {
	return (symbol_t) GetProcAddress(g_library, name);
}

static double now_ms(void) {
	LARGE_INTEGER count, frequency;
	QueryPerformanceCounter(&count);
	QueryPerformanceFrequency(&frequency);
	return (double) count.QuadPart * 1000.0 / (double) frequency.QuadPart;
}

/* Resident memory in bytes: now, and the most it has been. privateBytes: memory only this process holds
 * (a mapped ROM file is resident but not private). */
static bool memory_read(size_t* resident, size_t* peak, size_t* privateBytes) {
	PROCESS_MEMORY_COUNTERS_EX counters;
	counters.cb = sizeof(counters);
	if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof(counters))) {
		return false;
	}
	*resident = counters.WorkingSetSize;
	*peak = counters.PeakWorkingSetSize;
	*privateBytes = counters.PrivateUsage;
	return true;
}

#define MEMORY_SOURCE "GetProcessMemoryInfo: WorkingSetSize, PeakWorkingSetSize, PrivateUsage"
#else
static void* g_library;

static bool library_open(const char* path) {
	g_library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	return g_library != NULL;
}

static symbol_t library_symbol(const char* name) {
	symbol_t symbol = NULL;
	void* address = dlsym(g_library, name);
	memcpy(&symbol, &address, sizeof(symbol));
	return symbol;
}

static double now_ms(void) {
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (double) time.tv_sec * 1000.0 + (double) time.tv_nsec / 1000000.0;
}

static bool memory_read(size_t* resident, size_t* peak, size_t* privateBytes) {
	FILE* status = fopen("/proc/self/status", "r");
	if (!status) {
		return false;
	}
	char line[256];
	unsigned long rss = 0, hwm = 0, anonymous = 0;
	while (fgets(line, sizeof(line), status)) {
		sscanf(line, "VmRSS: %lu", &rss);
		sscanf(line, "VmHWM: %lu", &hwm);
		sscanf(line, "RssAnon: %lu", &anonymous);
	}
	fclose(status);
	*resident = (size_t) rss * 1024;
	*peak = (size_t) hwm * 1024;
	*privateBytes = (size_t) anonymous * 1024;
	return true;
}

#define MEMORY_SOURCE "/proc/self/status: VmRSS, VmHWM, RssAnon"
#endif

/* ---- the core ---- */

static struct {
	void (*set_environment)(retro_environment_t);
	void (*set_video_refresh)(retro_video_refresh_t);
	void (*set_audio_sample)(retro_audio_sample_t);
	void (*set_audio_sample_batch)(retro_audio_sample_batch_t);
	void (*set_input_poll)(retro_input_poll_t);
	void (*set_input_state)(retro_input_state_t);
	void (*init)(void);
	void (*deinit)(void);
	unsigned (*api_version)(void);
	void (*get_system_info)(struct retro_system_info*);
	void (*get_system_av_info)(struct retro_system_av_info*);
	bool (*load_game)(const struct retro_game_info*);
	void (*unload_game)(void);
	void (*run)(void);
	size_t (*serialize_size)(void);
	bool (*serialize)(void*, size_t);
	bool (*unserialize)(const void*, size_t);
	void* (*get_memory_data)(unsigned);
	size_t (*get_memory_size)(unsigned);
} g_core;

static _Noreturn void fail(const char* format, ...) {
	va_list args;
	va_start(args, format);
	fprintf(stderr, "duo-run: ");
	vfprintf(stderr, format, args);
	fprintf(stderr, "\n");
	va_end(args);
	exit(1);
}

static symbol_t core_symbol(const char* name) {
	symbol_t symbol = library_symbol(name);
	if (!symbol) {
		fail("the core has no %s", name);
	}
	return symbol;
}

#define CORE_SYMBOL(member) memcpy(&g_core.member, &(symbol_t) { core_symbol("retro_" #member) }, sizeof(symbol_t))

static void core_open(const char* path) {
	if (!library_open(path)) {
		fail("cannot load the core %s", path);
	}
	CORE_SYMBOL(set_environment);
	CORE_SYMBOL(set_video_refresh);
	CORE_SYMBOL(set_audio_sample);
	CORE_SYMBOL(set_audio_sample_batch);
	CORE_SYMBOL(set_input_poll);
	CORE_SYMBOL(set_input_state);
	CORE_SYMBOL(init);
	CORE_SYMBOL(deinit);
	CORE_SYMBOL(api_version);
	CORE_SYMBOL(get_system_info);
	CORE_SYMBOL(get_system_av_info);
	CORE_SYMBOL(load_game);
	CORE_SYMBOL(unload_game);
	CORE_SYMBOL(run);
	CORE_SYMBOL(serialize_size);
	CORE_SYMBOL(serialize);
	CORE_SYMBOL(unserialize);
	CORE_SYMBOL(get_memory_data);
	CORE_SYMBOL(get_memory_size);
}

/* ---- what the core is given and what it gives back ---- */

static const char* g_saveDirectory; /* NULL: the frontend has none */
static bool g_verbose;
static bool g_libretroInfo;
static unsigned g_optionCalls;      /* times the core asked about core options: must stay 0 (spec 6.2) */
static unsigned g_geometryChanges;
static unsigned g_geomW, g_geomH;
static unsigned g_memoryMapCount;
static bool g_memoryMapValid;
static bool g_supportAchievements;

static int16_t g_keys;              /* held this frame: one bit per RETRO_DEVICE_ID_JOYPAD_* */

static unsigned long long g_audioPairs;

/* A picture: XRGB8888, w pixels to a row. */
struct Picture {
	uint32_t* pixels;
	unsigned w;
	unsigned h;
	bool have; /* it holds a picture */
};

/* What the core gives: the standard video frame, and from a two-frame core the bottom frame (the last one that was
 * not NULL). */
static struct Picture g_frame;
static struct Picture g_bottomFrame;

/* --screens: the two canvases in game pixels (bottom 0x0: no bottom screen), and the pictures made of what the core
 * gives: the top canvas, the bottom canvas, and both as a stacked frame lays them out. */
static bool g_screens;
static unsigned g_topW, g_topH, g_bottomW, g_bottomH;
static struct Picture g_top;
static struct Picture g_bottom;
static struct Picture g_stacked;
static unsigned g_canvasesRun; /* the retro_run call they were made after (0: never) */

/* A two-frame core (it exports retro_duo_set_bottom_refresh), and its frames checked against duo.h's rules. */
static bool g_twoFrame;
static bool g_inRun;
static unsigned g_videoCalls;  /* in this retro_run */
static unsigned g_bottomCalls; /* in this retro_run */
static unsigned g_bottomNew;   /* bottom frames with a picture */
static unsigned g_bottomSame;  /* of those, pictures that were the one before, pixel for pixel */
static unsigned g_bottomNull;  /* bottom frames that were NULL */
static unsigned g_bottomNone;  /* retro_run calls without a bottom frame */
static const char* g_bottomKind; /* this retro_run's bottom frame: "new", "null", or "none" */
static unsigned g_bottomKindW, g_bottomKindH; /* and the size it was given at */

/* --frames-log: one line a frame. --screens-at: new canvases for a core that takes them at run time, between frames. */
static bool g_framesLog;
static void (*g_setScreens)(unsigned, unsigned, unsigned, unsigned);

static double g_runMs;
static double g_runMsMax;
static unsigned g_runs;

static void picture_size(struct Picture* picture, unsigned w, unsigned h) {
	if (!picture->pixels || w != picture->w || h != picture->h) {
		free(picture->pixels);
		picture->pixels = malloc(((size_t) w * h + 1) * sizeof(*picture->pixels));
		if (!picture->pixels) {
			fail("out of memory");
		}
		picture->w = w;
		picture->h = h;
	}
	picture->have = true;
}

static void picture_black(struct Picture* picture, unsigned w, unsigned h) {
	picture_size(picture, w, h);
	memset(picture->pixels, 0, (size_t) w * h * sizeof(*picture->pixels));
}

/* The w x h pixels at data (pitch bytes to a row) into the picture, which gets that size. */
static void picture_take(struct Picture* picture, const void* data, unsigned w, unsigned h, size_t pitch) {
	picture_size(picture, w, h);
	for (unsigned y = 0; y < h; ++y) {
		memcpy(picture->pixels + (size_t) y * w, (const uint8_t*) data + y * pitch, (size_t) w * sizeof(*picture->pixels));
	}
}

/* from's rectangle (fromX, fromY, w, h) into to at (x, y); both must hold it. */
static void picture_paste(struct Picture* to, unsigned x, unsigned y, const struct Picture* from, unsigned fromX,
                          unsigned fromY, unsigned w, unsigned h) {
	if (x + w > to->w || y + h > to->h || fromX + w > from->w || fromY + h > from->h) {
		fail("a %ux%u rectangle does not fit: from %ux%u at %u,%u to %ux%u at %u,%u", w, h, from->w, from->h, fromX,
		     fromY, to->w, to->h, x, y);
	}
	for (unsigned row = 0; row < h; ++row) {
		memcpy(to->pixels + (size_t) (y + row) * to->w + x, from->pixels + (size_t) (fromY + row) * from->w + fromX,
		       (size_t) w * sizeof(*to->pixels));
	}
}

static void log_print(enum retro_log_level level, const char* format, ...) {
	static const char* const names[] = { "debug", "info", "warn", "error" };
	if (level < RETRO_LOG_WARN && !g_verbose) {
		return;
	}
	va_list args;
	va_start(args, format);
	fprintf(stderr, "core %s: ", names[level & 3]);
	vfprintf(stderr, format, args);
	va_end(args);
}

static bool environment(unsigned command, void* data) {
	switch (command) {
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
		return *(const enum retro_pixel_format*) data == RETRO_PIXEL_FORMAT_XRGB8888;
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
		*(const char**) data = g_saveDirectory;
		return g_saveDirectory != NULL;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
		((struct retro_log_callback*) data)->log = log_print;
		return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
	case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
		return true;
	case RETRO_ENVIRONMENT_SET_GEOMETRY: {
		const struct retro_game_geometry* geom = (const struct retro_game_geometry*) data;
		if (!geom || !geom->base_width || !geom->base_height || geom->aspect_ratio <= 0.0f) {
			fail("invalid RETRO_ENVIRONMENT_SET_GEOMETRY");
		}
		++g_geometryChanges;
		g_geomW = geom->base_width;
		g_geomH = geom->base_height;
		if (g_libretroInfo) {
			printf("geometry %u: %ux%u aspect=%.4f\n", g_runs + 1, geom->base_width, geom->base_height,
			       (double) geom->aspect_ratio);
		}
		return true;
	}
	case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: {
		const struct retro_memory_map* mmaps = (const struct retro_memory_map*) data;
		if (!mmaps || !mmaps->descriptors || !mmaps->num_descriptors) {
			fail("invalid RETRO_ENVIRONMENT_SET_MEMORY_MAPS");
		}
		g_memoryMapCount = mmaps->num_descriptors;
		bool hasIwram = false, hasEwram = false, hasVram = false, hasRom = false;
		for (unsigned i = 0; i < mmaps->num_descriptors; ++i) {
			const struct retro_memory_descriptor* d = &mmaps->descriptors[i];
			if (d->start == 0x03000000 && d->len == 0x8000 && d->ptr) {
				hasIwram = true;
			} else if (d->start == 0x02000000 && d->len == 0x40000 && d->ptr) {
				hasEwram = true;
			} else if (d->start == 0x06000000 && d->len == 0x18000 && d->ptr) {
				hasVram = true;
			} else if (d->start == 0x08000000 && d->len > 0 && d->ptr) {
				hasRom = true;
			}
		}
		g_memoryMapValid = hasIwram && hasEwram && hasVram && hasRom;
		return true;
	}
	case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
		g_supportAchievements = data && *(const bool*) data;
		return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE:
	case RETRO_ENVIRONMENT_SET_VARIABLES:
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
	case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
	case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_UPDATE_DISPLAY_CALLBACK:
		++g_optionCalls;
		return false;
	default:
		return false;
	}
}

static void video_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
	++g_videoCalls;
	if (!data) {
		return; /* the same picture as the last frame */
	}
	picture_take(&g_frame, data, width, height, pitch);
}

/* duo.h's bottom frame, checked against its rule 3: at most once per retro_run, before the standard video callback
 * of that run, always exactly the bottom canvas, or NULL for unchanged. */
static void bottom_refresh(const void* data, unsigned width, unsigned height, size_t pitch) {
	if (!g_inRun) {
		fail("a bottom frame outside retro_run");
	}
	if (g_videoCalls) {
		fail("a bottom frame after the video frame of the same retro_run");
	}
	if (g_bottomCalls++) {
		fail("two bottom frames in one retro_run");
	}
	/* The canvas, or the game's whole 240x160 frame (a mirrored menu) when the canvas is smaller than that. */
	bool canvas = width == g_bottomW && height == g_bottomH;
	bool frame = width == 240 && height == 160 && (g_bottomW < 240 || g_bottomH < 160);
	if (g_screens && !canvas && !frame) {
		fail("a %ux%u bottom frame; the bottom canvas is %ux%u (and a 240x160 one only while it is smaller)", width,
		     height, g_bottomW, g_bottomH);
	}
	g_bottomKindW = width;
	g_bottomKindH = height;
	bool sameSize = g_bottomFrame.have && width == g_bottomFrame.w && height == g_bottomFrame.h;
	if (!data) {
		if (!sameSize) {
			fail("a NULL bottom frame (%ux%u) with no picture of that size before it", width, height);
		}
		++g_bottomNull;
		g_bottomKind = "null";
		return;
	}
	g_bottomKind = "new";
	bool same = sameSize;
	for (unsigned y = 0; same && y < height; ++y) {
		same = memcmp(g_bottomFrame.pixels + (size_t) y * width, (const uint8_t*) data + y * pitch,
		              (size_t) width * sizeof(uint32_t)) == 0;
	}
	g_bottomSame += same;
	++g_bottomNew;
	picture_take(&g_bottomFrame, data, width, height, pitch);
}

static void audio_sample(int16_t left, int16_t right) {
	(void) left;
	(void) right;
	++g_audioPairs;
}

static size_t audio_sample_batch(const int16_t* data, size_t pairs) {
	(void) data;
	g_audioPairs += pairs;
	return pairs;
}

static void input_poll(void) {
}

static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
	if (port != 0 || device != RETRO_DEVICE_JOYPAD || index != 0) {
		return 0;
	}
	if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
		return g_keys;
	}
	return (int16_t) ((g_keys >> id) & 1);
}

/* ---- the key script ---- */

struct KeyEvent {
	unsigned first; /* the first frame the keys are held on (frames count from 1) */
	unsigned last;  /* the last frame a press may start on */
	unsigned every; /* frames between presses; 0: one press */
	unsigned hold;  /* frames each press is held */
	int16_t keys;
};

#define KEY_EVENTS_MAX 1024
static struct KeyEvent g_events[KEY_EVENTS_MAX];
static unsigned g_eventCount;

static int16_t key_named(const char* name, size_t length) {
	static const struct {
		const char* name;
		unsigned id;
	} keys[] = {
		{ "A", RETRO_DEVICE_ID_JOYPAD_A },         { "B", RETRO_DEVICE_ID_JOYPAD_B },
		{ "SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT }, { "START", RETRO_DEVICE_ID_JOYPAD_START },
		{ "RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT }, { "LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT },
		{ "UP", RETRO_DEVICE_ID_JOYPAD_UP },       { "DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN },
		{ "R", RETRO_DEVICE_ID_JOYPAD_R },         { "L", RETRO_DEVICE_ID_JOYPAD_L },
	};
	for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
		if (strlen(keys[i].name) == length && memcmp(keys[i].name, name, length) == 0) {
			return (int16_t) (1 << keys[i].id);
		}
	}
	fail("unknown key \"%.*s\" (A B SELECT START RIGHT LEFT UP DOWN R L)", (int) length, name);
}

/* One event: FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]. */
static void key_event_parse(const char* text, size_t length) {
	char event[128];
	if (length >= sizeof(event)) {
		fail("key event too long: %.*s", (int) length, text);
	}
	memcpy(event, text, length);
	event[length] = '\0';
	if (g_eventCount == KEY_EVENTS_MAX) {
		fail("more than %d key events", KEY_EVENTS_MAX);
	}
	struct KeyEvent* to = &g_events[g_eventCount++];
	memset(to, 0, sizeof(*to));
	to->hold = 4;

	char* at = event;
	to->first = (unsigned) strtoul(at, &at, 10);
	to->last = to->first;
	if (*at == '-') {
		to->last = (unsigned) strtoul(at + 1, &at, 10);
		if (*at != '/') {
			fail("key event \"%s\": a range needs /EVERY", event);
		}
		to->every = (unsigned) strtoul(at + 1, &at, 10);
	}
	if (*at != ':' || to->first == 0 || to->last < to->first || (to->last > to->first && to->every == 0)) {
		fail("key event \"%s\": want FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]", event);
	}
	++at;
	for (;;) {
		size_t nameLength = strcspn(at, "+*");
		to->keys |= key_named(at, nameLength);
		at += nameLength;
		if (*at != '+') {
			break;
		}
		++at;
	}
	if (*at == '*') {
		to->hold = (unsigned) strtoul(at + 1, &at, 10);
	}
	if (*at || to->hold == 0) {
		fail("key event \"%s\": want FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]", event);
	}
}

/* Events separated by commas or white space; "#" starts a comment that runs to the end of the line. */
static void key_script_parse(const char* script) {
	const char* at = script;
	while (*at) {
		if (*at == '#') {
			at += strcspn(at, "\n");
			continue;
		}
		size_t length = strcspn(at, ", \t\r\n#");
		if (length) {
			key_event_parse(at, length);
		}
		at += length;
		if (*at && *at != '#') {
			++at;
		}
	}
}

static void* file_read(const char* path, size_t* size) {
	FILE* file = fopen(path, "rb");
	if (!file) {
		fail("cannot read %s", path);
	}
	fseek(file, 0, SEEK_END);
	long length = ftell(file);
	fseek(file, 0, SEEK_SET);
	uint8_t* data = malloc((size_t) length + 1);
	if (!data || fread(data, 1, (size_t) length, file) != (size_t) length) {
		fail("cannot read %s", path);
	}
	fclose(file);
	data[length] = 0;
	*size = (size_t) length;
	return data;
}

static void file_write(const char* path, const void* data, size_t size) {
	FILE* file = fopen(path, "wb");
	if (!file || fwrite(data, 1, size, file) != size || fclose(file) != 0) {
		fail("cannot write %s", path);
	}
}

static int16_t keys_at(unsigned frame) {
	int16_t keys = 0;
	for (unsigned i = 0; i < g_eventCount; ++i) {
		const struct KeyEvent* event = &g_events[i];
		if (frame < event->first) {
			continue;
		}
		unsigned since = frame - event->first;
		if (event->every) {
			unsigned presses = (event->last - event->first) / event->every;
			if (since / event->every > presses) {
				continue; /* past the last press */
			}
			since %= event->every;
		}
		if (since < event->hold) {
			keys |= event->keys;
		}
	}
	return keys;
}

/* ---- CRC32 and pictures (the CRC32 and the PNG writer are tools/common/png.c) ---- */

/* A picture's CRC32: its pixels as 0x00RRGGBB values, low byte first, row by row from the top. */
static uint32_t picture_crc(uint32_t crc, const struct Picture* picture) {
	for (size_t i = 0; i < (size_t) picture->w * picture->h; ++i) {
		uint32_t pixel = picture->pixels[i] & 0x00FFFFFF;
		uint8_t bytes[4] = { (uint8_t) pixel, (uint8_t) (pixel >> 8), (uint8_t) (pixel >> 16), 0 };
		crc = duo_crc32(crc, bytes, sizeof(bytes));
	}
	return crc;
}

/* How many different colours a picture has. */
static unsigned picture_colors(const struct Picture* picture) {
	size_t count = (size_t) picture->w * picture->h;
	size_t slots = 1024;
	while (slots < count * 2) {
		slots *= 2;
	}
	uint32_t* seen = calloc(slots, sizeof(*seen)); /* a colour + 1 in each slot taken */
	if (!seen) {
		fail("out of memory");
	}
	unsigned colors = 0;
	for (size_t i = 0; i < count; ++i) {
		uint32_t color = (picture->pixels[i] & 0x00FFFFFF) + 1;
		size_t at = (color * 2654435761u) & (slots - 1);
		while (seen[at] && seen[at] != color) {
			at = (at + 1) & (slots - 1);
		}
		if (!seen[at]) {
			seen[at] = color;
			++colors;
		}
	}
	free(seen);
	return colors;
}

static void put32le(uint8_t* to, uint32_t value) {
	to[0] = (uint8_t) value;
	to[1] = (uint8_t) (value >> 8);
	to[2] = (uint8_t) (value >> 16);
	to[3] = (uint8_t) (value >> 24);
}

/* A 24-bit BMP, rows from the bottom up, each padded to 4 bytes. */
static void picture_write_bmp(const struct Picture* picture, const char* path) {
	size_t rowBytes = ((size_t) picture->w * 3 + 3) & ~(size_t) 3;
	size_t size = 54 + rowBytes * picture->h;
	uint8_t* file = calloc(1, size);
	if (!file) {
		fail("out of memory");
	}
	file[0] = 'B';
	file[1] = 'M';
	put32le(file + 2, (uint32_t) size);
	put32le(file + 10, 54);
	put32le(file + 14, 40);
	put32le(file + 18, picture->w);
	put32le(file + 22, picture->h);
	file[26] = 1;
	file[28] = 24;
	put32le(file + 34, (uint32_t) (rowBytes * picture->h));
	for (unsigned y = 0; y < picture->h; ++y) {
		uint8_t* row = file + 54 + rowBytes * (picture->h - 1 - y);
		for (unsigned x = 0; x < picture->w; ++x) {
			uint32_t pixel = picture->pixels[(size_t) y * picture->w + x];
			row[x * 3] = (uint8_t) pixel;
			row[x * 3 + 1] = (uint8_t) (pixel >> 8);
			row[x * 3 + 2] = (uint8_t) (pixel >> 16);
		}
	}
	file_write(path, file, size);
	free(file);
}

/* The Gen III tests' picture file (tests/README.md): "DPIX", version 1, width, height, then every pixel's 32 bits as
 * the core gave them, all little-endian. */
static void picture_write_pix(const struct Picture* picture, const char* path) {
	size_t count = (size_t) picture->w * picture->h;
	uint8_t* file = malloc(16 + count * 4);
	if (!file) {
		fail("out of memory");
	}
	memcpy(file, "DPIX", 4);
	put32le(file + 4, 1);
	put32le(file + 8, picture->w);
	put32le(file + 12, picture->h);
	for (size_t i = 0; i < count; ++i) {
		put32le(file + 16 + i * 4, picture->pixels[i]);
	}
	file_write(path, file, 16 + count * 4);
	free(file);
}

static void picture_write(const struct Picture* picture, const char* path) {
	const char* extension = strrchr(path, '.');
	if (extension && strcmp(extension, ".bmp") == 0) {
		picture_write_bmp(picture, path);
	} else if (extension && strcmp(extension, ".png") == 0) {
		if (!duo_png_write(path, picture->pixels, picture->w, picture->h)) {
			fail("cannot write %s", path);
		}
	} else if (extension && strcmp(extension, ".pix") == 0) {
		picture_write_pix(picture, path);
	} else {
		fail("%s: a picture is written as .bmp, .png or .pix", path);
	}
}

/* ---- the two canvases ---- */

/* --screens: the top canvas, the bottom canvas and the stacked frame, of what the core gave in the last retro_run.
 * A two-frame core: the top frame centred on the top canvas, as a frontend does, the bottom frame as it is, and both
 * laid out as a stacked core does (the top canvas above the bottom canvas, each centred in the wider of the two).
 * A stacked core: its frame, and the two canvases cut out of it. */
static void canvases_make(void) {
	if (!g_screens) {
		fail("the top and bottom pictures need --screens");
	}
	if (g_canvasesRun == g_runs) {
		return;
	}
	g_canvasesRun = g_runs;
	bool bottom = g_bottomW && g_bottomH;
	unsigned stackedW = g_topW > g_bottomW ? g_topW : g_bottomW;
	unsigned stackedH = g_topH + g_bottomH;
	unsigned topX = (stackedW - g_topW) / 2;
	unsigned bottomX = (stackedW - g_bottomW) / 2;
	g_bottom.have = false;
	if (g_twoFrame) {
		picture_black(&g_top, g_topW, g_topH);
		picture_paste(&g_top, (g_topW - g_frame.w) / 2, (g_topH - g_frame.h) / 2, &g_frame, 0, 0, g_frame.w, g_frame.h);
		picture_black(&g_stacked, stackedW, stackedH);
		picture_paste(&g_stacked, topX, 0, &g_top, 0, 0, g_topW, g_topH);
		if (bottom) {
			if (!g_bottomFrame.have) {
				fail("the core gave no bottom frame");
			}
			/* The bottom frame at its own size: the canvas, or the 240x160 frame of a mirrored menu. In the stacked
			 * layout it lies centred on the canvas, cut to it, as the stacked core cuts that frame (the one place the
			 * two builds differ: what is cut off shows only here, in "bottom"). */
			unsigned w = g_bottomFrame.w, h = g_bottomFrame.h;
			picture_size(&g_bottom, w, h);
			picture_paste(&g_bottom, 0, 0, &g_bottomFrame, 0, 0, w, h);
			unsigned cutX = w > g_bottomW ? (w - g_bottomW) / 2 : 0, cutY = h > g_bottomH ? (h - g_bottomH) / 2 : 0;
			unsigned atX = w < g_bottomW ? (g_bottomW - w) / 2 : 0, atY = h < g_bottomH ? (g_bottomH - h) / 2 : 0;
			unsigned pasteW = w - 2 * cutX < g_bottomW ? w - 2 * cutX : g_bottomW;
			unsigned pasteH = h - 2 * cutY < g_bottomH ? h - 2 * cutY : g_bottomH;
			picture_paste(&g_stacked, bottomX + atX, g_topH + atY, &g_bottom, cutX, cutY, pasteW, pasteH);
		}
	} else {
		if (g_frame.w != stackedW || g_frame.h != stackedH) {
			fail("a %ux%u frame; --screens makes a stacked frame %ux%u", g_frame.w, g_frame.h, stackedW, stackedH);
		}
		picture_size(&g_stacked, stackedW, stackedH);
		picture_paste(&g_stacked, 0, 0, &g_frame, 0, 0, stackedW, stackedH);
		picture_size(&g_top, g_topW, g_topH);
		picture_paste(&g_top, 0, 0, &g_frame, topX, 0, g_topW, g_topH);
		if (bottom) {
			picture_size(&g_bottom, g_bottomW, g_bottomH);
			picture_paste(&g_bottom, 0, 0, &g_frame, bottomX, g_topH, g_bottomW, g_bottomH);
		}
	}
}

/* The picture of this name after the last retro_run: "frame" (the standard video frame as the core gave it), or with
 * --screens "top", "bottom" (not there without a bottom screen: have is false) and "stacked". */
static const struct Picture* picture_named(const char* name) {
	if (strcmp(name, "frame") == 0) {
		return &g_frame;
	}
	const struct Picture* picture = strcmp(name, "top") == 0 ? &g_top : strcmp(name, "bottom") == 0 ? &g_bottom :
	                                strcmp(name, "stacked") == 0 ? &g_stacked : NULL;
	if (!picture) {
		fail("no picture named \"%s\" (frame, top, bottom, stacked)", name);
	}
	canvases_make();
	return picture;
}

/* ---- the run ---- */

/* Something to do after a given frame: "FRAME:TEXT" (a picture or a state to write, a rectangle to print) or "FRAME"
 * (CRCs to print). */
struct At {
	unsigned frame;
	const char* text;
};

#define AT_MAX 64
struct AtList {
	struct At at[AT_MAX];
	unsigned count;
};

static struct AtList g_shots;       /* the standard frame */
static struct AtList g_shotsTop;    /* the top canvas */
static struct AtList g_shotsBottom; /* the bottom canvas */
static struct AtList g_rects;
static struct AtList g_states;
static struct AtList g_snaps;
static struct AtList g_screensAt;

/* "TWxTH,BWxBH" into the canvases (bottom 0x0: no bottom screen). */
static void screens_parse(const char* value) {
	char end;
	if (sscanf(value, "%ux%u,%ux%u%c", &g_topW, &g_topH, &g_bottomW, &g_bottomH, &end) != 4 || !g_topW || !g_topH ||
	    !g_bottomW != !g_bottomH) {
		fail("--screens wants TWxTH,BWxBH (284x160,213x160; 0x0: no bottom screen)");
	}
	g_screens = true;
}
static struct AtList g_crcs;
static unsigned g_crcEvery;

static void at_add(struct AtList* list, const char* text, bool withText) {
	if (list->count == AT_MAX) {
		fail("more than %d of one option", AT_MAX);
	}
	char* end;
	list->at[list->count].frame = (unsigned) strtoul(text, &end, 10);
	if (end == text || (withText && (*end != ':' || !end[1])) || (!withText && *end)) {
		fail("\"%s\": want %s", text, withText ? "FRAME:..." : "FRAME");
	}
	list->at[list->count].text = withText ? end + 1 : NULL;
	++list->count;
}

static void* state_take(size_t* size) {
	*size = g_core.serialize_size();
	void* state = malloc(*size ? *size : 1);
	if (!state || !*size || !g_core.serialize(state, *size)) {
		fail("retro_serialize failed (size %zu)", *size);
	}
	return state;
}

/* The game's memory after this frame as the Gen III tests load it (a ".snap": the old app's snapshot slot, gen3/Snapshot.h
 * and tests/gen3/t.h), taken from retro_serialize's bytes, an mGBA state: its first 0x61000 bytes are mGBA's
 * GBASerializedState, whose layout engine/mgba/include/mgba/internal/gba/serialize.h fixes and documents (palette
 * 0x800, OAM 0xC00, VRAM 0x1000, IWRAM 0x19000, EWRAM 0x21000). The slot's header (frame, band rows, flags) and its
 * band are left zero: the screens checked from such a file (battle, Bag, party, idle party) do not read them. */
#define STATE_PALETTE 0x800
#define STATE_OAM 0xC00
#define STATE_VRAM 0x1000
#define STATE_IWRAM 0x19000
#define STATE_EWRAM 0x21000
#define STATE_GBA_SIZE 0x61000
#define SNAP_IWRAM 16
#define SNAP_EWRAM (SNAP_IWRAM + 0x8000)
#define SNAP_BAND (SNAP_EWRAM + 0x40000)
#define SNAP_VRAM (SNAP_BAND + 240 * 160 * 4)
#define SNAP_PALETTE (SNAP_VRAM + 0x18000)
#define SNAP_OAM (SNAP_PALETTE + 0x400)
#define SNAP_BYTES (SNAP_OAM + 0x400)

static void snap_write(const char* path) {
	size_t size;
	uint8_t* state = state_take(&size);
	if (size < STATE_GBA_SIZE) {
		fail("retro_serialize gave %zu bytes, less than an mGBA GBA state", size);
	}
	uint8_t* snap = calloc(1, SNAP_BYTES);
	if (!snap) {
		fail("out of memory");
	}
	memcpy(snap + SNAP_IWRAM, state + STATE_IWRAM, 0x8000);
	memcpy(snap + SNAP_EWRAM, state + STATE_EWRAM, 0x40000);
	memcpy(snap + SNAP_VRAM, state + STATE_VRAM, 0x18000);
	memcpy(snap + SNAP_PALETTE, state + STATE_PALETTE, 0x400);
	memcpy(snap + SNAP_OAM, state + STATE_OAM, 0x400);
	file_write(path, snap, SNAP_BYTES);
	free(snap);
	free(state);
}

static void picture_print(const char* name, unsigned frame) {
	const struct Picture* picture = picture_named(name);
	if (!picture->have) {
		printf("%s %u none\n", name, frame);
		return;
	}
	printf("%s %u %ux%u crc=%08X colors=%u\n", name, frame, picture->w, picture->h, (unsigned) picture_crc(0, picture),
	       picture_colors(picture));
}

/* The standard frame's size, CRC32 and colours; with --screens the same of the top canvas, the bottom canvas and
 * the stacked frame. */
static void frame_print(unsigned frame) {
	picture_print("frame", frame);
	if (g_screens) {
		picture_print("top", frame);
		picture_print("bottom", frame);
		picture_print("stacked", frame);
	}
}

/* "PICTURE:X,Y,W,H": that rectangle's CRC32, colours and whether it is all black. */
static void rect_print(unsigned frame, const char* text) {
	char name[16];
	unsigned x, y, w, h;
	if (sscanf(text, "%15[a-z]:%u,%u,%u,%u", name, &x, &y, &w, &h) != 5 || !w || !h) {
		fail("--rect \"%s\": want FRAME:PICTURE:X,Y,W,H", text);
	}
	const struct Picture* picture = picture_named(name);
	if (!picture->have) {
		fail("--rect %s: there is no %s picture", text, name);
	}
	struct Picture rect = { 0 };
	picture_size(&rect, w, h);
	picture_paste(&rect, 0, 0, picture, x, y, w, h);
	bool black = true;
	for (size_t i = 0; black && i < (size_t) w * h; ++i) {
		black = (rect.pixels[i] & 0x00FFFFFF) == 0;
	}
	printf("rect %u %s %u,%u %ux%u crc=%08X colors=%u black=%d\n", frame, name, x, y, w, h,
	       (unsigned) picture_crc(0, &rect), picture_colors(&rect), black);
	free(rect.pixels);
}

static void shots_write(const struct AtList* list, const char* name, unsigned frame) {
	for (unsigned i = 0; i < list->count; ++i) {
		if (list->at[i].frame != frame) {
			continue;
		}
		const struct Picture* picture = picture_named(name);
		if (!picture->have) {
			fail("no %s picture to write to %s", name, list->at[i].text);
		}
		picture_write(picture, list->at[i].text);
		printf("shot %u %s %ux%u %s\n", frame, name, picture->w, picture->h, list->at[i].text);
	}
}

/* Runs frame number `frame` (from 1): the script's keys, retro_run; then does what was asked for after it. */
static void frame_run(unsigned frame) {
	for (unsigned i = 0; i < g_screensAt.count; ++i) {
		if (g_screensAt.at[i].frame == frame) {
			screens_parse(g_screensAt.at[i].text);
			if (!g_setScreens) {
				fail("--screens-at needs a core that takes its canvases at run time");
			}
			g_setScreens(g_topW, g_topH, g_bottomW, g_bottomH);
			printf("screens %u: top %ux%u, bottom %ux%u\n", frame, g_topW, g_topH, g_bottomW, g_bottomH);
		}
	}
	g_keys = keys_at(frame);
	g_videoCalls = 0;
	g_bottomCalls = 0;
	g_bottomKind = "none";
	g_inRun = true;
	double from = now_ms();
	g_core.run();
	double took = now_ms() - from;
	g_inRun = false;
	g_runMs += took;
	if (took > g_runMsMax) {
		g_runMsMax = took;
	}
	++g_runs;
	if (g_videoCalls != 1 || !g_frame.have) {
		fail("the core gave %u video frames in one retro_run", g_videoCalls);
	}
	if (g_twoFrame && g_screens && (g_frame.w > g_topW || g_frame.h > g_topH)) {
		fail("a %ux%u top frame; the top canvas is %ux%u", g_frame.w, g_frame.h, g_topW, g_topH);
	}
	if (g_twoFrame && !g_bottomCalls) {
		++g_bottomNone;
		if (g_screens && g_bottomW && g_bottomH) {
			fail("the core gave no bottom frame in a retro_run");
		}
	}

	if (g_framesLog) {
		if (g_twoFrame && g_bottomCalls) {
			printf("run %u top %ux%u bottom %s %ux%u\n", frame, g_frame.w, g_frame.h, g_bottomKind, g_bottomKindW,
			       g_bottomKindH);
		} else {
			printf("run %u top %ux%u bottom %s\n", frame, g_frame.w, g_frame.h, g_twoFrame ? g_bottomKind : "-");
		}
	}

	bool print = g_crcEvery && frame % g_crcEvery == 0;
	for (unsigned i = 0; i < g_crcs.count; ++i) {
		print = print || g_crcs.at[i].frame == frame;
	}
	if (print) {
		frame_print(frame);
	}
	for (unsigned i = 0; i < g_rects.count; ++i) {
		if (g_rects.at[i].frame == frame) {
			rect_print(frame, g_rects.at[i].text);
		}
	}
	shots_write(&g_shots, "frame", frame);
	shots_write(&g_shotsTop, "top", frame);
	shots_write(&g_shotsBottom, "bottom", frame);
	for (unsigned i = 0; i < g_states.count; ++i) {
		if (g_states.at[i].frame == frame) {
			size_t size;
			void* state = state_take(&size);
			file_write(g_states.at[i].text, state, size);
			free(state);
			printf("state %u %s (%zu bytes)\n", frame, g_states.at[i].text, size);
		}
	}
	for (unsigned i = 0; i < g_snaps.count; ++i) {
		if (g_snaps.at[i].frame == frame) {
			snap_write(g_snaps.at[i].text);
			printf("snap %u %s\n", frame, g_snaps.at[i].text);
		}
	}
}

/* Runs frames first..last and returns one CRC32 over every one of their pictures: the standard frame, and a two-frame
 * core's bottom frame after it. */
static uint32_t frames_run(unsigned first, unsigned last) {
	uint32_t crc = 0;
	for (unsigned frame = first; frame <= last; ++frame) {
		frame_run(frame);
		crc = picture_crc(crc, &g_frame);
		if (g_bottomFrame.have) {
			crc = picture_crc(crc, &g_bottomFrame);
		}
	}
	return crc;
}

static void memory_print(const char* when) {
	size_t resident, peak, privateBytes;
	if (!memory_read(&resident, &peak, &privateBytes)) {
		fail("cannot read the process's memory");
	}
	printf("memory %s: resident %.1f MB, peak %.1f MB, private %.1f MB\n", when, (double) resident / 1048576.0,
	       (double) peak / 1048576.0, (double) privateBytes / 1048576.0);
}

static void save_path_make(const char* directory, const char* romPath, char* out, size_t outSize) {
	const char* name = romPath;
	for (const char* at = romPath; *at; ++at) {
		if (*at == '/' || *at == '\\') {
			name = at + 1;
		}
	}
	const char* dot = strrchr(name, '.');
	int nameLength = dot ? (int) (dot - name) : (int) strlen(name);
	int length = snprintf(out, outSize, "%s/%.*s.sav", directory, nameLength, name);
	if (length <= 0 || (size_t) length >= outSize) {
		fail("save path too long");
	}
}

static void usage(void) {
	fprintf(stderr,
	        "duo-run --core CORE --info\n"
	        "duo-run --core CORE --rom ROM [options]\n"
	        "  --save-dir DIR       load/save DIR/<ROM name>.sav via RETRO_MEMORY_SAVE_RAM\n"
	        "  --rom-memory         load the ROM into memory and pass data/size with path=NULL\n"
	        "  --libretro-info      print SET_MEMORY_MAPS, RETRO_MEMORY_SAVE_RAM and SET_GEOMETRY details\n"
	        "  --state FILE         retro_unserialize FILE before the first frame\n"
	        "  --frames N           run N frames (default 600)\n"
	        "  --keys SCRIPT        key presses, separated by commas or spaces: FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]\n"
	        "                       300:START      START held on frames 300..303 (HOLD is 4 unless given)\n"
	        "                       400-900/50:A*2 A held 2 frames, starting at 400, 450, ... up to 900\n"
	        "                       keys: A B SELECT START RIGHT LEFT UP DOWN R L\n"
	        "  --keys-file FILE     the same, read from FILE (\"#\" starts a comment)\n"
	        "  --screens TWxTH,BWxBH  the top and the bottom canvas in game pixels (284x160,213x160); bottom 0x0: no\n"
	        "                       bottom screen. A core that takes sizes at run time is given them; any other must\n"
	        "                       have been built with them. Makes the pictures \"top\", \"bottom\" and \"stacked\":\n"
	        "                       the two canvases, the same from a two-frame and from a stacked core, and both as\n"
	        "                       a stacked core lays them out\n"
	        "  --screens-at FRAME:TWxTH,BWxBH  a two-frame core that takes sizes at run time: new canvases before FRAME\n"
	        "                       is run (a second display coming or going); may repeat\n"
	        "  --frames-log         print a line a frame: the top frame's size, and a two-frame core's bottom frame\n"
	        "                       (new, null, none) and the size it came at (the bottom canvas, or 240x160 while a\n"
	        "                       mirrored menu goes out whole on a smaller canvas)\n"
	        "  --no-bottom-frames   a two-frame core: do not take its bottom frames, as a frontend that knows nothing of\n"
	        "                       duo.h; the game must then stay whole on the top\n"
	        "  --shot FRAME:FILE    write the standard video frame after FRAME frames, as .bmp, .png or .pix (the Gen III\n"
	        "                       tests' format, every pixel's 32 bits as the core gave them) (may repeat)\n"
	        "  --shot-top FRAME:FILE     the same of the top canvas (needs --screens)\n"
	        "  --shot-bottom FRAME:FILE  the same of the bottom canvas (needs --screens)\n"
	        "  --crc FRAME          print the pictures' CRC32s after FRAME frames (may repeat)\n"
	        "  --crc-every N        print them every N frames\n"
	        "  --rect FRAME:PICTURE:X,Y,W,H  print the CRC32 of a rectangle of the picture \"frame\" (the standard\n"
	        "                       video frame), \"top\", \"bottom\" or \"stacked\" after FRAME frames (may repeat)\n"
	        "  --save-state FRAME:FILE  write retro_serialize's bytes after FRAME frames (may repeat)\n"
	        "  --snap FRAME:FILE    write the game's memory after FRAME frames as a Gen III test capture (.snap: IWRAM,\n"
	        "                       EWRAM, VRAM, palette RAM, OAM, from retro_serialize) (may repeat)\n"
	        "  --roundtrip N:M      run N frames, retro_serialize, run M frames, retro_unserialize, run the same M\n"
	        "                       frames again: fails unless both runs drew the same pictures (replaces --frames)\n"
	        "  --mem                print the process's resident memory after loading and at the end\n"
	        "  --verbose            print the core's info messages too\n"
	        "The last frame's size, CRC32 and number of colours are always printed, and a two-frame core's bottom\n"
	        "frames are counted and checked against duo.h's rules. Exit code 0: all went well.\n");
	exit(2);
}

int main(int argc, char** argv) {
	const char* corePath = NULL;
	const char* romPath = NULL;
	const char* statePath = NULL;
	bool info = false;
	bool memory = false;
	bool deaf = false; /* --no-bottom-frames */
	bool romMemory = false;
	unsigned frames = 600;
	unsigned roundtripAt = 0;
	unsigned roundtripFrames = 0;

	for (int i = 1; i < argc; ++i) {
		const char* option = argv[i];
		bool flag = strcmp(option, "--info") == 0 || strcmp(option, "--mem") == 0 || strcmp(option, "--verbose") == 0 ||
		            strcmp(option, "--no-bottom-frames") == 0 || strcmp(option, "--frames-log") == 0 ||
		            strcmp(option, "--rom-memory") == 0 || strcmp(option, "--libretro-info") == 0;
		const char* value = NULL;
		if (!flag) {
			if (i + 1 >= argc) {
				usage();
			}
			value = argv[++i];
		}
		if (strcmp(option, "--info") == 0) {
			info = true;
		} else if (strcmp(option, "--mem") == 0) {
			memory = true;
		} else if (strcmp(option, "--verbose") == 0) {
			g_verbose = true;
		} else if (strcmp(option, "--no-bottom-frames") == 0) {
			deaf = true;
		} else if (strcmp(option, "--rom-memory") == 0) {
			romMemory = true;
		} else if (strcmp(option, "--libretro-info") == 0) {
			g_libretroInfo = true;
		} else if (strcmp(option, "--core") == 0) {
			corePath = value;
		} else if (strcmp(option, "--rom") == 0) {
			romPath = value;
		} else if (strcmp(option, "--save-dir") == 0) {
			g_saveDirectory = value;
		} else if (strcmp(option, "--state") == 0) {
			statePath = value;
		} else if (strcmp(option, "--frames") == 0) {
			frames = (unsigned) strtoul(value, NULL, 10);
		} else if (strcmp(option, "--keys") == 0) {
			key_script_parse(value);
		} else if (strcmp(option, "--keys-file") == 0) {
			size_t size;
			char* script = file_read(value, &size);
			key_script_parse(script);
			free(script);
		} else if (strcmp(option, "--screens") == 0) {
			screens_parse(value);
		} else if (strcmp(option, "--screens-at") == 0) {
			at_add(&g_screensAt, value, true);
		} else if (strcmp(option, "--frames-log") == 0) {
			g_framesLog = true;
		} else if (strcmp(option, "--shot") == 0) {
			at_add(&g_shots, value, true);
		} else if (strcmp(option, "--shot-top") == 0) {
			at_add(&g_shotsTop, value, true);
		} else if (strcmp(option, "--shot-bottom") == 0) {
			at_add(&g_shotsBottom, value, true);
		} else if (strcmp(option, "--crc") == 0) {
			at_add(&g_crcs, value, false);
		} else if (strcmp(option, "--crc-every") == 0) {
			g_crcEvery = (unsigned) strtoul(value, NULL, 10);
		} else if (strcmp(option, "--rect") == 0) {
			at_add(&g_rects, value, true);
		} else if (strcmp(option, "--save-state") == 0) {
			at_add(&g_states, value, true);
		} else if (strcmp(option, "--snap") == 0) {
			at_add(&g_snaps, value, true);
		} else if (strcmp(option, "--roundtrip") == 0) {
			if (sscanf(value, "%u:%u", &roundtripAt, &roundtripFrames) != 2 || !roundtripAt || !roundtripFrames) {
				fail("--roundtrip wants N:M, both above 0");
			}
		} else {
			usage();
		}
	}
	if (!corePath || (!info && !romPath)) {
		usage();
	}
	if (memory) {
		memory_print("at start");
	}

	core_open(corePath);
	g_core.set_environment(environment);
	g_core.set_video_refresh(video_refresh);
	g_core.set_audio_sample(audio_sample);
	g_core.set_audio_sample_batch(audio_sample_batch);
	g_core.set_input_poll(input_poll);
	g_core.set_input_state(input_state);
	g_core.init();

	/* The duo exports: what the core has of them says how it was built. */
	void (*set_bottom_refresh)(retro_duo_refresh_t) = NULL;
	void (*set_screens)(unsigned, unsigned, unsigned, unsigned) = NULL;
	memcpy(&set_bottom_refresh, &(symbol_t) { library_symbol("retro_duo_set_bottom_refresh") }, sizeof(symbol_t));
	memcpy(&set_screens, &(symbol_t) { library_symbol("retro_duo_set_screens") }, sizeof(symbol_t));
	g_twoFrame = set_bottom_refresh != NULL;
	g_setScreens = set_screens;
	if (g_screensAt.count && (!g_screens || !g_twoFrame)) {
		fail("--screens-at needs --screens and a two-frame core");
	}

	struct retro_system_info system = { 0 };
	g_core.get_system_info(&system);
	printf("core: %s %s, api %u, extensions %s, need_fullpath %d\n", system.library_name, system.library_version,
	       g_core.api_version(), system.valid_extensions, system.need_fullpath);
	printf("duo: retro_duo_set_bottom_refresh %s, retro_duo_set_screens %s\n", set_bottom_refresh ? "yes" : "no",
	       set_screens ? "yes" : "no");

	bool ok = true;
	if (romPath) {
		/* As duo.h and duo_screens.h ask: after retro_init, before retro_load_game. */
		if (set_bottom_refresh && !deaf) {
			set_bottom_refresh(bottom_refresh);
		}
		if (g_screens && set_screens) {
			set_screens(g_topW, g_topH, g_bottomW, g_bottomH);
		}
		if (g_screens) {
			printf("screens: top %ux%u, bottom %ux%u, %s\n", g_topW, g_topH, g_bottomW, g_bottomH,
			       set_screens ? "given to the core" : "taken as the core's own");
		}
		if (deaf && g_twoFrame) {
			/* A frontend that knows nothing of duo.h: for the core, and so for the pictures made here, there is no
			 * bottom screen. */
			printf("bottom frames: not taken\n");
			g_bottomW = 0;
			g_bottomH = 0;
		}

		struct retro_game_info game = { 0 };
		void* romBuf = NULL;
		if (romMemory) {
			size_t romSize = 0;
			romBuf = file_read(romPath, &romSize);
			game.path = NULL;
			game.data = romBuf;
			game.size = romSize;
		} else {
			game.path = romPath;
		}
		bool loaded = g_core.load_game(&game);
		free(romBuf);
		if (!loaded) {
			fail("the core refused %s", romPath);
		}

		/* Load existing .sav into RETRO_MEMORY_SAVE_RAM if --save-dir was given. */
		char savePath[1024] = { 0 };
		uint8_t* saveShadow = NULL;
		size_t saveShadowSize = 0;
		bool saveExisted = false;
		if (g_saveDirectory) {
			save_path_make(g_saveDirectory, romPath, savePath, sizeof(savePath));
			void* saveMem = g_core.get_memory_data(RETRO_MEMORY_SAVE_RAM);
			size_t saveSize = g_core.get_memory_size(RETRO_MEMORY_SAVE_RAM);
			if (saveMem && saveSize) {
				FILE* f = fopen(savePath, "rb");
				if (f) {
					size_t got = fread(saveMem, 1, saveSize, f);
					(void) got;
					fclose(f);
					saveExisted = true;
				}
				saveShadow = malloc(saveSize);
				if (!saveShadow) {
					fail("out of memory");
				}
				memcpy(saveShadow, saveMem, saveSize);
				saveShadowSize = saveSize;
			}
		}
		if (g_libretroInfo) {
			printf("memory_maps: %u descriptors, valid=%d, achievements=%d, save_ram=%zu\n", g_memoryMapCount,
			       g_memoryMapValid ? 1 : 0, g_supportAchievements ? 1 : 0,
			       g_core.get_memory_size(RETRO_MEMORY_SAVE_RAM));
		}
		/* A core built with DUO_COUNT_ALLOCATIONS (tools/alloc-count) counts its own code's allocations. */
		void (*alloc_counts)(unsigned long long*, unsigned long long*) = NULL;
		memcpy(&alloc_counts, &(symbol_t) { library_symbol("duo_alloc_counts") }, sizeof(symbol_t));
		unsigned long long loadCalls = 0, loadBytes = 0;
		if (alloc_counts) {
			alloc_counts(&loadCalls, &loadBytes);
			printf("allocations by the core's code while loading: %llu calls, %llu bytes\n", loadCalls, loadBytes);
		}
		struct retro_system_av_info av = { 0 };
		g_core.get_system_av_info(&av);
		printf("video: %ux%u, at most %ux%u, %.4f frames a second; audio: %.0f Hz\n", av.geometry.base_width,
		       av.geometry.base_height, av.geometry.max_width, av.geometry.max_height, av.timing.fps,
		       av.timing.sample_rate);
		if (memory) {
			memory_print("after loading");
		}

		if (statePath) {
			size_t size;
			void* state = file_read(statePath, &size);
			if (!g_core.unserialize(state, size)) {
				fail("retro_unserialize refused %s (%zu bytes; retro_serialize_size is %zu)", statePath, size,
				     g_core.serialize_size());
			}
			printf("state: loaded %s (%zu bytes; retro_serialize_size is %zu)\n", statePath, size,
			       g_core.serialize_size());
			free(state);
		}

		unsigned last = frames;
		if (roundtripAt) {
			last = roundtripAt + roundtripFrames;
			frames_run(1, roundtripAt);
			size_t size;
			void* state = state_take(&size);
			uint32_t first = frames_run(roundtripAt + 1, last);
			if (!g_core.unserialize(state, size)) {
				fail("retro_unserialize refused the state retro_serialize just made");
			}
			uint32_t again = frames_run(roundtripAt + 1, last);
			free(state);
			ok = first == again;
			printf("roundtrip: state after frame %u (%zu bytes), then %u frames: first %08X, again %08X: %s\n",
			       roundtripAt, size, roundtripFrames, (unsigned) first, (unsigned) again, ok ? "same" : "DIFFERENT");
		} else {
			frames_run(1, frames);
		}

		if (last) {
			frame_print(last);
			printf("time: %u retro_run calls, average %.3f ms, longest %.3f ms\n", g_runs, g_runMs / g_runs, g_runMsMax);
			printf("audio: %llu sample pairs, %.1f a frame\n", g_audioPairs, (double) g_audioPairs / g_runs);
			if (g_twoFrame) {
				printf("bottom frames: %u new (%u the same as the one before), %u NULL, %u runs without one\n",
				       g_bottomNew, g_bottomSame, g_bottomNull, g_bottomNone);
			}
		}
		if (memory) {
			memory_print("after running");
			printf("memory source: %s\n", MEMORY_SOURCE);
		}
		if (alloc_counts) {
			unsigned long long calls, bytes;
			alloc_counts(&calls, &bytes);
			printf("allocations by the core's code between retro_load_game and retro_unload_game: %llu calls, %llu "
			       "bytes\n", calls - loadCalls, bytes - loadBytes);
		}
		if (g_libretroInfo) {
			printf("geometry_changes: %u (last %ux%u)\n", g_geometryChanges, g_geomW, g_geomH);
		}
		if (g_saveDirectory && savePath[0]) {
			const void* saveMem = g_core.get_memory_data(RETRO_MEMORY_SAVE_RAM);
			size_t saveSize = g_core.get_memory_size(RETRO_MEMORY_SAVE_RAM);
			if (saveMem && saveSize) {
				bool dirty = !saveExisted || !saveShadow || saveSize > saveShadowSize ||
				             memcmp(saveMem, saveShadow, saveSize) != 0;
				if (dirty) {
					file_write(savePath, saveMem, saveSize);
				}
			}
		}
		free(saveShadow);
		g_core.unload_game();
	}
	g_core.deinit();

	if (g_optionCalls) {
		fprintf(stderr, "duo-run: the core asked about core options %u times; it must never\n", g_optionCalls);
		ok = false;
	}
	return ok ? 0 : 1;
}
