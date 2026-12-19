/* duo-run: a headless libretro frontend for the duoboy core's tests and captures. Loads the built core, loads a
 * ROM (and a state), presses scripted keys, runs frames, writes pictures, prints CRCs, timings and memory.
 * Run it without arguments for the options. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <libretro.h>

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
}

/* ---- what the core is given and what it gives back ---- */

static const char* g_saveDirectory; /* NULL: the frontend has none */
static bool g_verbose;
static unsigned g_optionCalls;      /* times the core asked about core options: must stay 0 (spec 6.2) */

static int16_t g_keys;              /* held this frame: one bit per RETRO_DEVICE_ID_JOYPAD_* */

static uint32_t* g_frame;           /* a copy of the last video frame, XRGB8888, g_frameW to a row */
static unsigned g_frameW;
static unsigned g_frameH;
static unsigned long long g_audioPairs;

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
	if (!data) {
		return; /* the same picture as the last frame */
	}
	if (width != g_frameW || height != g_frameH) {
		free(g_frame);
		g_frame = malloc((size_t) width * height * sizeof(*g_frame));
		if (!g_frame) {
			fail("out of memory");
		}
		g_frameW = width;
		g_frameH = height;
	}
	for (unsigned y = 0; y < height; ++y) {
		memcpy(g_frame + (size_t) y * width, (const uint8_t*) data + y * pitch, (size_t) width * sizeof(*g_frame));
	}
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

/* ---- CRC32 and pictures ---- */

static uint32_t g_crcTable[256];

static uint32_t crc32_update(uint32_t crc, const void* data, size_t size) {
	if (!g_crcTable[1]) {
		for (uint32_t i = 0; i < 256; ++i) {
			uint32_t value = i;
			for (int bit = 0; bit < 8; ++bit) {
				value = (value >> 1) ^ (0xEDB88320u & (0u - (value & 1)));
			}
			g_crcTable[i] = value;
		}
	}
	const uint8_t* bytes = data;
	crc = ~crc;
	for (size_t i = 0; i < size; ++i) {
		crc = g_crcTable[(crc ^ bytes[i]) & 0xFF] ^ (crc >> 8);
	}
	return ~crc;
}

/* The frame's CRC32: its pixels as 0x00RRGGBB values, low byte first, row by row from the top. */
static uint32_t frame_crc(uint32_t crc) {
	for (size_t i = 0; i < (size_t) g_frameW * g_frameH; ++i) {
		uint32_t pixel = g_frame[i] & 0x00FFFFFF;
		uint8_t bytes[4] = { (uint8_t) pixel, (uint8_t) (pixel >> 8), (uint8_t) (pixel >> 16), 0 };
		crc = crc32_update(crc, bytes, sizeof(bytes));
	}
	return crc;
}

static int pixel_compare(const void* a, const void* b) {
	uint32_t left = *(const uint32_t*) a, right = *(const uint32_t*) b;
	return left < right ? -1 : left > right;
}

static unsigned frame_colors(void) {
	size_t count = (size_t) g_frameW * g_frameH;
	uint32_t* sorted = malloc(count * sizeof(*sorted));
	if (!sorted) {
		fail("out of memory");
	}
	for (size_t i = 0; i < count; ++i) {
		sorted[i] = g_frame[i] & 0x00FFFFFF;
	}
	qsort(sorted, count, sizeof(*sorted), pixel_compare);
	unsigned colors = count ? 1 : 0;
	for (size_t i = 1; i < count; ++i) {
		colors += sorted[i] != sorted[i - 1];
	}
	free(sorted);
	return colors;
}

static void put32le(uint8_t* to, uint32_t value) {
	to[0] = (uint8_t) value;
	to[1] = (uint8_t) (value >> 8);
	to[2] = (uint8_t) (value >> 16);
	to[3] = (uint8_t) (value >> 24);
}

static void put32be(uint8_t* to, uint32_t value) {
	to[0] = (uint8_t) (value >> 24);
	to[1] = (uint8_t) (value >> 16);
	to[2] = (uint8_t) (value >> 8);
	to[3] = (uint8_t) value;
}

/* A 24-bit BMP, rows from the bottom up, each padded to 4 bytes. */
static void frame_write_bmp(const char* path) {
	size_t rowBytes = ((size_t) g_frameW * 3 + 3) & ~(size_t) 3;
	size_t size = 54 + rowBytes * g_frameH;
	uint8_t* file = calloc(1, size);
	if (!file) {
		fail("out of memory");
	}
	file[0] = 'B';
	file[1] = 'M';
	put32le(file + 2, (uint32_t) size);
	put32le(file + 10, 54);
	put32le(file + 14, 40);
	put32le(file + 18, g_frameW);
	put32le(file + 22, g_frameH);
	file[26] = 1;
	file[28] = 24;
	put32le(file + 34, (uint32_t) (rowBytes * g_frameH));
	for (unsigned y = 0; y < g_frameH; ++y) {
		uint8_t* row = file + 54 + rowBytes * (g_frameH - 1 - y);
		for (unsigned x = 0; x < g_frameW; ++x) {
			uint32_t pixel = g_frame[(size_t) y * g_frameW + x];
			row[x * 3] = (uint8_t) pixel;
			row[x * 3 + 1] = (uint8_t) (pixel >> 8);
			row[x * 3 + 2] = (uint8_t) (pixel >> 16);
		}
	}
	file_write(path, file, size);
	free(file);
}

static uint8_t* png_chunk(uint8_t* to, const char* type, const uint8_t* data, size_t size) {
	put32be(to, (uint32_t) size);
	memcpy(to + 4, type, 4);
	if (size) {
		memcpy(to + 8, data, size);
	}
	put32be(to + 8 + size, crc32_update(0, to + 4, size + 4));
	return to + 12 + size;
}

/* An 8-bit RGB PNG whose pixel data is stored, not compressed: no zlib needed to write it. */
static void frame_write_png(const char* path) {
	size_t rowBytes = 1 + (size_t) g_frameW * 3;
	size_t rawSize = rowBytes * g_frameH;
	size_t blocks = (rawSize + 65534) / 65535;
	size_t streamSize = 2 + blocks * 5 + rawSize + 4;
	uint8_t* raw = malloc(rawSize);
	uint8_t* stream = malloc(streamSize);
	uint8_t* file = malloc(8 + (12 + 13) + (12 + streamSize) + 12);
	if (!raw || !stream || !file) {
		fail("out of memory");
	}
	uint32_t adlerA = 1, adlerB = 0;
	for (unsigned y = 0; y < g_frameH; ++y) {
		uint8_t* row = raw + rowBytes * y;
		row[0] = 0;
		for (unsigned x = 0; x < g_frameW; ++x) {
			uint32_t pixel = g_frame[(size_t) y * g_frameW + x];
			row[1 + x * 3] = (uint8_t) (pixel >> 16);
			row[2 + x * 3] = (uint8_t) (pixel >> 8);
			row[3 + x * 3] = (uint8_t) pixel;
		}
		for (size_t i = 0; i < rowBytes; ++i) {
			adlerA = (adlerA + row[i]) % 65521;
			adlerB = (adlerB + adlerA) % 65521;
		}
	}
	uint8_t* to = stream;
	*to++ = 0x78;
	*to++ = 0x01;
	for (size_t at = 0; at < rawSize; at += 65535) {
		size_t length = rawSize - at < 65535 ? rawSize - at : 65535;
		*to++ = at + length == rawSize;
		*to++ = (uint8_t) length;
		*to++ = (uint8_t) (length >> 8);
		*to++ = (uint8_t) ~length;
		*to++ = (uint8_t) (~length >> 8);
		memcpy(to, raw + at, length);
		to += length;
	}
	put32be(to, (adlerB << 16) | adlerA);

	uint8_t header[13] = { 0 };
	put32be(header, g_frameW);
	put32be(header + 4, g_frameH);
	header[8] = 8; /* bits a channel */
	header[9] = 2; /* RGB */
	memcpy(file, "\x89PNG\r\n\x1a\n", 8);
	uint8_t* end = png_chunk(file + 8, "IHDR", header, sizeof(header));
	end = png_chunk(end, "IDAT", stream, streamSize);
	end = png_chunk(end, "IEND", NULL, 0);
	file_write(path, file, (size_t) (end - file));
	free(raw);
	free(stream);
	free(file);
}

static void frame_write(const char* path) {
	const char* extension = strrchr(path, '.');
	if (!g_frame) {
		fail("no video frame to write to %s", path);
	}
	if (extension && strcmp(extension, ".bmp") == 0) {
		frame_write_bmp(path);
	} else if (extension && strcmp(extension, ".png") == 0) {
		frame_write_png(path);
	} else {
		fail("%s: a picture is written as .bmp or .png", path);
	}
}

/* ---- the run ---- */

/* Something to do after a given frame: "FRAME:FILE" (a picture or a state to write) or "FRAME" (a CRC to print). */
struct At {
	unsigned frame;
	const char* path;
};

#define AT_MAX 64
static struct At g_shots[AT_MAX];
static unsigned g_shotCount;
static struct At g_states[AT_MAX];
static unsigned g_stateCount;
static struct At g_crcs[AT_MAX];
static unsigned g_crcCount;
static unsigned g_crcEvery;

static double g_runMs;
static double g_runMsMax;
static unsigned g_runs;

static void at_add(struct At* list, unsigned* count, const char* text, bool withPath) {
	if (*count == AT_MAX) {
		fail("more than %d of one option", AT_MAX);
	}
	char* end;
	list[*count].frame = (unsigned) strtoul(text, &end, 10);
	if (end == text || (withPath && (*end != ':' || !end[1])) || (!withPath && *end)) {
		fail("\"%s\": want %s", text, withPath ? "FRAME:FILE" : "FRAME");
	}
	list[*count].path = withPath ? end + 1 : NULL;
	++*count;
}

static void* state_take(size_t* size) {
	*size = g_core.serialize_size();
	void* state = malloc(*size ? *size : 1);
	if (!state || !*size || !g_core.serialize(state, *size)) {
		fail("retro_serialize failed (size %zu)", *size);
	}
	return state;
}

static void frame_print(unsigned frame) {
	printf("frame %u %ux%u crc=%08X colors=%u\n", frame, g_frameW, g_frameH, (unsigned) frame_crc(0), frame_colors());
}

/* Runs frame number `frame` (from 1) with the script's keys, then does what was asked for after it. */
static void frame_run(unsigned frame) {
	g_keys = keys_at(frame);
	double from = now_ms();
	g_core.run();
	double took = now_ms() - from;
	g_runMs += took;
	if (took > g_runMsMax) {
		g_runMsMax = took;
	}
	++g_runs;
	if (!g_frame) {
		fail("the core gave no video frame");
	}

	bool print = g_crcEvery && frame % g_crcEvery == 0;
	for (unsigned i = 0; i < g_crcCount; ++i) {
		print = print || g_crcs[i].frame == frame;
	}
	if (print) {
		frame_print(frame);
	}
	for (unsigned i = 0; i < g_shotCount; ++i) {
		if (g_shots[i].frame == frame) {
			frame_write(g_shots[i].path);
			printf("shot %u %s\n", frame, g_shots[i].path);
		}
	}
	for (unsigned i = 0; i < g_stateCount; ++i) {
		if (g_states[i].frame == frame) {
			size_t size;
			void* state = state_take(&size);
			file_write(g_states[i].path, state, size);
			free(state);
			printf("state %u %s (%zu bytes)\n", frame, g_states[i].path, size);
		}
	}
}

/* Runs frames first..last and returns one CRC32 over every one of their pictures. */
static uint32_t frames_run(unsigned first, unsigned last) {
	uint32_t crc = 0;
	for (unsigned frame = first; frame <= last; ++frame) {
		frame_run(frame);
		crc = frame_crc(crc);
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

static void usage(void) {
	fprintf(stderr,
	        "duo-run --core CORE --info\n"
	        "duo-run --core CORE --rom ROM [options]\n"
	        "  --save-dir DIR       the save directory the core is given (the in-game save is DIR/<ROM name>.sav);\n"
	        "                       without it the core is told there is none\n"
	        "  --state FILE         retro_unserialize FILE before the first frame\n"
	        "  --frames N           run N frames (default 600)\n"
	        "  --keys SCRIPT        key presses, separated by commas or spaces: FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]\n"
	        "                       300:START      START held on frames 300..303 (HOLD is 4 unless given)\n"
	        "                       400-900/50:A*2 A held 2 frames, starting at 400, 450, ... up to 900\n"
	        "                       keys: A B SELECT START RIGHT LEFT UP DOWN R L\n"
	        "  --keys-file FILE     the same, read from FILE (\"#\" starts a comment)\n"
	        "  --shot FRAME:FILE    write the picture after FRAME frames, as .bmp or .png (may repeat)\n"
	        "  --crc FRAME          print the picture's CRC32 after FRAME frames (may repeat)\n"
	        "  --crc-every N        print it every N frames\n"
	        "  --save-state FRAME:FILE  write retro_serialize's bytes after FRAME frames (may repeat)\n"
	        "  --roundtrip N:M      run N frames, retro_serialize, run M frames, retro_unserialize, run the same M\n"
	        "                       frames again: fails unless both runs drew the same pictures (replaces --frames)\n"
	        "  --mem                print the process's resident memory after loading and at the end\n"
	        "  --verbose            print the core's info messages too\n"
	        "The last frame's size, CRC32 and number of colours are always printed. Exit code 0: all went well.\n");
	exit(2);
}

int main(int argc, char** argv) {
	const char* corePath = NULL;
	const char* romPath = NULL;
	const char* statePath = NULL;
	bool info = false;
	bool memory = false;
	unsigned frames = 600;
	unsigned roundtripAt = 0;
	unsigned roundtripFrames = 0;

	for (int i = 1; i < argc; ++i) {
		const char* option = argv[i];
		bool flag = strcmp(option, "--info") == 0 || strcmp(option, "--mem") == 0 || strcmp(option, "--verbose") == 0;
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
		} else if (strcmp(option, "--shot") == 0) {
			at_add(g_shots, &g_shotCount, value, true);
		} else if (strcmp(option, "--crc") == 0) {
			at_add(g_crcs, &g_crcCount, value, false);
		} else if (strcmp(option, "--crc-every") == 0) {
			g_crcEvery = (unsigned) strtoul(value, NULL, 10);
		} else if (strcmp(option, "--save-state") == 0) {
			at_add(g_states, &g_stateCount, value, true);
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

	struct retro_system_info system = { 0 };
	g_core.get_system_info(&system);
	printf("core: %s %s, api %u, extensions %s, need_fullpath %d\n", system.library_name, system.library_version,
	       g_core.api_version(), system.valid_extensions, system.need_fullpath);
	printf("duo: retro_duo_set_bottom_refresh %s, retro_duo_set_screens %s\n",
	       library_symbol("retro_duo_set_bottom_refresh") ? "yes" : "no",
	       library_symbol("retro_duo_set_screens") ? "yes" : "no");

	bool ok = true;
	if (romPath) {
		struct retro_game_info game = { .path = romPath };
		if (!g_core.load_game(&game)) {
			fail("the core refused %s", romPath);
		}
		struct retro_system_av_info av = { 0 };
		g_core.get_system_av_info(&av);
		printf("video: %ux%u, %.4f frames a second; audio: %.0f Hz\n", av.geometry.base_width, av.geometry.base_height,
		       av.timing.fps, av.timing.sample_rate);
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
		}
		if (memory) {
			memory_print("after running");
			printf("memory source: %s\n", MEMORY_SOURCE);
		}
		g_core.unload_game();
	}
	g_core.deinit();

	if (g_optionCalls) {
		fprintf(stderr, "duo-run: the core asked about core options %u times; it must never\n", g_optionCalls);
		ok = false;
	}
	free(g_frame);
	return ok ? 0 : 1;
}
