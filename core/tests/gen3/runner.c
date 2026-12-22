/* runner.c: runs the Gen III tests (t.h; tests/README.md). One program holds every test: it runs those its
 * arguments name, compares their pictures with the Kotlin reference under GEN3_REFERENCE, and afterwards can say
 * which reference pictures no test compared. Run it with --help for its options. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "t.h"

#include "png.h"

#include <errno.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_directory(path) _mkdir(path)
#else
#include <sys/stat.h>
#define make_directory(path) mkdir(path, 0777)
#endif

#ifdef __MINGW32__
/* No expansion of * in the arguments by the C runtime: "BagScreenRomTest.*" is a pattern for test names, not for
 * the files of the folder the runner happens to be started in. */
int _dowildcard = 0;
#endif

#ifndef T_SCRATCH
#define T_SCRATCH "gen3-scratch"
#endif

#define EXIT_FAILED 1
#define EXIT_USAGE 2
#define EXIT_SKIPPED 77 /* CTest's SKIP_RETURN_CODE for these tests (tests/CMakeLists.txt) */

/* ---- small things ---- */

static _Noreturn void die(const char* format, ...) {
	va_list args;
	va_start(args, format);
	fprintf(stdout, "gen3-tests: ");
	vfprintf(stdout, format, args);
	fprintf(stdout, "\n");
	va_end(args);
	fflush(stdout);
	exit(EXIT_USAGE);
}

static void* must_alloc(size_t size) {
	void* memory = calloc(1, size ? size : 1);
	if (!memory) {
		die("out of memory");
	}
	return memory;
}

static char* copy_string(const char* text) {
	char* copy = must_alloc(strlen(text) + 1);
	strcpy(copy, text);
	return copy;
}

/* A file's bytes (a 0 byte follows them), or NULL when it cannot be read. */
static uint8_t* file_read(const char* path, size_t* size) {
	FILE* file = fopen(path, "rb");
	if (!file) {
		return NULL;
	}
	uint8_t* bytes = NULL;
	long length = -1;
	if (fseek(file, 0, SEEK_END) == 0 && (length = ftell(file)) >= 0 && fseek(file, 0, SEEK_SET) == 0) {
		bytes = must_alloc((size_t) length + 1);
		if (fread(bytes, 1, (size_t) length, file) != (size_t) length) {
			free(bytes);
			bytes = NULL;
		}
	}
	fclose(file);
	if (bytes) {
		*size = (size_t) length;
	}
	return bytes;
}

static bool file_exists(const char* path) {
	FILE* file = fopen(path, "rb");
	if (file) {
		fclose(file);
	}
	return file != NULL;
}

/* Makes the folders a file's path goes through. */
static void make_parents(const char* path) {
	char* copy = copy_string(path);
	for (char* at = copy + 1; *at; ++at) {
		if ((*at == '/' || *at == '\\') && at[-1] != ':') {
			char separator = *at;
			*at = 0;
			make_directory(copy);
			*at = separator;
		}
	}
	free(copy);
}

static const char* base_name(const char* path) {
	const char* name = path;
	for (const char* at = path; *at; ++at) {
		if (*at == '/' || *at == '\\') {
			name = at + 1;
		}
	}
	return name;
}

static const char* environment(const char* name) {
	const char* value = getenv(name);
	return value && value[0] ? value : NULL;
}

/* ---- the tests ---- */

struct Registered {
	const struct T_Test* test;
	char* fullName; /* "Class.test" */
};

static struct Registered* g_tests;
static size_t g_testCount;

void t_register(const struct T_Test* test) {
	g_tests = realloc(g_tests, (g_testCount + 1) * sizeof(*g_tests));
	if (!g_tests) {
		die("out of memory");
	}
	const char* file = base_name(test->file);
	const char* dot = strrchr(file, '.');
	size_t classLength = dot ? (size_t) (dot - file) : strlen(file);
	char* fullName = must_alloc(classLength + 1 + strlen(test->name) + 1);
	memcpy(fullName, file, classLength);
	fullName[classLength] = '.';
	strcpy(fullName + classLength + 1, test->name);
	g_tests[g_testCount].test = test;
	g_tests[g_testCount].fullName = fullName;
	++g_testCount;
}

/* By class, then in the order they stand in their file. */
static int registered_order(const void* a, const void* b) {
	const struct Registered* left = a;
	const struct Registered* right = b;
	int files = strcmp(base_name(left->test->file), base_name(right->test->file));
	return files ? files : left->test->line - right->test->line;
}

/* Whether name matches pattern, in which * stands for any run of characters. */
static bool matches(const char* pattern, const char* name) {
	if (*pattern == '*') {
		for (const char* rest = name;; ++rest) {
			if (matches(pattern + 1, rest)) {
				return true;
			}
			if (!*rest) {
				return false;
			}
		}
	}
	if (!*pattern || !*name) {
		return !*pattern && !*name;
	}
	return *pattern == *name && matches(pattern + 1, name + 1);
}

/* ---- the test that is running ---- */

static bool g_quiet;
static const char* g_scratch = T_SCRATCH;

static struct {
	const struct Registered* test;
	jmp_buf end;
	bool failed;
	bool skipped;
	char skipReason[512];
	unsigned notCompared; /* pictures and texts not compared for want of GEN3_REFERENCE */
	char context[512];
} g_now;

union Block {
	union Block* next;
	max_align_t align;
};

static union Block* g_blocks;

void* t_alloc(size_t size) {
	union Block* block = must_alloc(sizeof(*block) + size);
	block->next = g_blocks;
	g_blocks = block;
	return block + 1;
}

static void blocks_free(void) {
	while (g_blocks) {
		union Block* next = g_blocks->next;
		free(g_blocks);
		g_blocks = next;
	}
}

const char* t_format(const char* format, ...) {
	va_list args;
	va_start(args, format);
	va_list again;
	va_copy(again, args);
	int length = vsnprintf(NULL, 0, format, args);
	va_end(args);
	if (length < 0) {
		die("a format that cannot be printed: %s", format);
	}
	char* text = t_alloc((size_t) length + 1);
	vsnprintf(text, (size_t) length + 1, format, again);
	va_end(again);
	return text;
}

void t_context(const char* format, ...) {
	g_now.context[0] = 0;
	if (format) {
		va_list args;
		va_start(args, format);
		vsnprintf(g_now.context, sizeof(g_now.context), format, args);
		va_end(args);
	}
}

/* Reports a failure of the running test: "FAIL Class.test (File.c:12) [context]: message". */
static void failure(const char* file, int line, const char* format, va_list args) {
	g_now.failed = true;
	printf("  FAIL %s", g_now.test ? g_now.test->fullName : "(no test)");
	if (file) {
		printf(" (%s:%d)", base_name(file), line);
	}
	if (g_now.context[0]) {
		printf(" [%s]", g_now.context);
	}
	printf(": ");
	vprintf(format, args);
	printf("\n");
}

/* A failure the test goes on after. */
static void soft_fail(const char* format, ...) __attribute__((format(printf, 1, 2)));
static void soft_fail(const char* format, ...) {
	va_list args;
	va_start(args, format);
	failure(NULL, 0, format, args);
	va_end(args);
}

_Noreturn void t_fail(const char* file, int line, const char* format, ...) {
	va_list args;
	va_start(args, format);
	failure(file, line, format, args);
	va_end(args);
	longjmp(g_now.end, 1);
}

_Noreturn void t_skip(const char* file, int line, const char* format, ...) {
	(void) file;
	(void) line;
	va_list args;
	va_start(args, format);
	vsnprintf(g_now.skipReason, sizeof(g_now.skipReason), format, args);
	va_end(args);
	g_now.skipped = true;
	longjmp(g_now.end, 1);
}

void t_assert_true(bool ok, const char* what, const char* file, int line) {
	if (!ok) {
		t_fail(file, line, "not true: %s", what);
	}
}

void t_assert_eq_int(long long expected, long long actual, bool hex, const char* what, const char* file, int line) {
	if (expected != actual) {
		if (hex) {
			t_fail(file, line, "expected %llX, actual %llX: %s", (unsigned long long) expected, (unsigned long long) actual,
			       what);
		}
		t_fail(file, line, "expected %lld, actual %lld: %s", expected, actual, what);
	}
}

void t_assert_ne_int(long long unexpected, long long actual, const char* what, const char* file, int line) {
	if (unexpected == actual) {
		t_fail(file, line, "%lld, which it must not be: %s", actual, what);
	}
}

void t_assert_eq_str(const char* expected, const char* actual, const char* what, const char* file, int line) {
	if (expected == actual || (expected && actual && strcmp(expected, actual) == 0)) {
		return;
	}
	t_fail(file, line, "expected %s%s%s, actual %s%s%s: %s", expected ? "\"" : "", expected ? expected : "NULL",
	       expected ? "\"" : "", actual ? "\"" : "", actual ? actual : "NULL", actual ? "\"" : "", what);
}

void t_assert_eq_ints(const int* expected, size_t expectedCount, const int* actual, size_t actualCount, const char* what,
                      const char* file, int line) {
	if (expectedCount != actualCount) {
		t_fail(file, line, "expected %u values, actual %u: %s", (unsigned) expectedCount, (unsigned) actualCount, what);
	}
	for (size_t i = 0; i < expectedCount; ++i) {
		if (expected[i] != actual[i]) {
			t_fail(file, line, "at [%u] expected %d, actual %d: %s", (unsigned) i, expected[i], actual[i], what);
		}
	}
}

void t_assert_eq_bytes(const void* expected, const void* actual, size_t size, const char* what, const char* file, int line) {
	const uint8_t* left = expected;
	const uint8_t* right = actual;
	for (size_t i = 0; i < size; ++i) {
		if (left[i] != right[i]) {
			t_fail(file, line, "at byte %u of %u expected %02X, actual %02X: %s", (unsigned) i, (unsigned) size, left[i],
			       right[i], what);
		}
	}
}

/* ---- the ROMs ---- */

static struct {
	struct T_Rom rom;
	const char* file;
	bool tried;
} g_roms[] = {
	{ { "firered", "BPRE", 1, NULL, 0 }, "Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", false },
	{ { "leafgreen", "BPGE", 1, NULL, 0 }, "Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", false },
	{ { "emerald", "BPEE", 0, NULL, 0 }, "Pokemon - Emerald Version (USA, Europe).gba", false },
	{ { "ruby", "AXVE", 2, NULL, 0 }, "Pokemon - Ruby Version (USA, Europe) (Rev 2).gba", false },
	{ { "sapphire", "AXPE", 2, NULL, 0 }, "Pokemon - Sapphire Version (USA, Europe) (Rev 2).gba", false },
};

const struct T_Rom* t_rom(const char* release) {
	for (size_t i = 0; i < sizeof(g_roms) / sizeof(g_roms[0]); ++i) {
		if (strcmp(g_roms[i].rom.release, release) != 0) {
			continue;
		}
		const char* folder = environment("GEN3_ROMS");
		if (!g_roms[i].tried && folder) {
			g_roms[i].tried = true;
			char* path = must_alloc(strlen(folder) + 1 + strlen(g_roms[i].file) + 1);
			sprintf(path, "%s/%s", folder, g_roms[i].file);
			g_roms[i].rom.bytes = file_read(path, &g_roms[i].rom.size); /* kept until the program ends */
			free(path);
		}
		return g_roms[i].rom.bytes ? &g_roms[i].rom : NULL;
	}
	t_fail(NULL, 0, "t_rom(\"%s\"): the releases are firered, leafgreen, emerald, ruby and sapphire", release);
}

const struct T_Rom* t_need_rom(const char* release) {
	const struct T_Rom* rom = t_rom(release);
	if (!rom) {
		t_skip(NULL, 0, "the %s ROM is not here (GEN3_ROMS)", release);
	}
	return rom;
}

/* ---- the captures ---- */

static uint32_t read32le(const uint8_t* at) {
	return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) | ((uint32_t) at[3] << 24);
}

void t_capture_refresh(struct T_Capture* capture) {
	const uint8_t* bytes = capture->bytes;
	capture->mem.frame = (uint64_t) read32le(bytes + T_SNAPSHOT_OFF_FRAME) |
	                     ((uint64_t) read32le(bytes + T_SNAPSHOT_OFF_FRAME + 4) << 32);
	capture->mem.bandRows = read32le(bytes + T_SNAPSHOT_OFF_BAND_ROWS);
	capture->mem.flags = read32le(bytes + T_SNAPSHOT_OFF_FLAGS);
}

struct T_Capture* t_capture_blank(void) {
	struct T_Capture* capture = t_alloc(sizeof(*capture));
	capture->bytes = t_alloc(T_SNAPSHOT_BYTES);
	capture->mem.iwram = capture->bytes + T_SNAPSHOT_OFF_IWRAM;
	capture->mem.ewram = capture->bytes + T_SNAPSHOT_OFF_EWRAM;
	capture->mem.band = capture->bytes + T_SNAPSHOT_OFF_BAND;
	capture->mem.vram = capture->bytes + T_SNAPSHOT_OFF_VRAM;
	capture->mem.palette = capture->bytes + T_SNAPSHOT_OFF_PALETTE;
	capture->mem.oam = capture->bytes + T_SNAPSHOT_OFF_OAM;
	return capture;
}

/* "<GEN3_CAPTURES>/<name><extension>", or NULL without GEN3_CAPTURES. */
static const char* capture_path(const char* nameFormat, va_list args, const char* extension) {
	const char* folder = environment("GEN3_CAPTURES");
	if (!folder) {
		return NULL;
	}
	char name[512];
	vsnprintf(name, sizeof(name), nameFormat, args);
	return t_format("%s/%s%s", folder, name, extension);
}

/* The capture file at path placed at offset of a zeroed slot; whole: the file must fill the slot from there. */
static struct T_Capture* capture_load(const char* path, size_t offset, bool whole) {
	size_t size = 0;
	uint8_t* bytes = path ? file_read(path, &size) : NULL;
	if (!bytes) {
		return NULL;
	}
	if (size > T_SNAPSHOT_BYTES - offset || (whole && size != T_SNAPSHOT_BYTES - offset)) {
		free(bytes);
		t_fail(NULL, 0, "%s is %u bytes: %s %u", path, (unsigned) size, whole ? "a snapshot is" : "the room for a dump is",
		       (unsigned) (T_SNAPSHOT_BYTES - offset));
	}
	struct T_Capture* capture = t_capture_blank();
	memcpy(capture->bytes + offset, bytes, size);
	free(bytes);
	t_capture_refresh(capture);
	return capture;
}

struct T_Capture* t_capture_snap(const char* nameFormat, ...) {
	va_list args;
	va_start(args, nameFormat);
	const char* path = capture_path(nameFormat, args, ".snap");
	va_end(args);
	return capture_load(path, 0, true);
}

struct T_Capture* t_capture_ram(const char* nameFormat, ...) {
	va_list args;
	va_start(args, nameFormat);
	const char* path = capture_path(nameFormat, args, ".ram");
	va_end(args);
	return capture_load(path, T_SNAPSHOT_OFF_IWRAM, false);
}

bool t_capture_exists(const char* nameFormat, ...) {
	va_list args;
	va_start(args, nameFormat);
	const char* path = capture_path(nameFormat, args, "");
	va_end(args);
	return path && file_exists(path);
}

/* ---- the reference: the manifest ---- */

#define USED_COMPARED 1u
#define USED_READ 2u

struct Entry {
	char* name;      /* "<key>.pix" or "<key>.txt" */
	bool picture;
	unsigned width;  /* a picture's */
	unsigned height;
	unsigned bytes;  /* a text's */
	uint32_t crc;    /* of the pixel bytes, or of the text */
	unsigned used;   /* USED_* */
};

static const char* g_reference; /* the folder, or NULL */
static struct Entry* g_entries;
static size_t g_entryCount;
static bool g_manifestRead;

static bool ends_with(const char* text, const char* end) {
	size_t length = strlen(text);
	size_t endLength = strlen(end);
	return length >= endLength && strcmp(text + length - endLength, end) == 0;
}

/* Reads <GEN3_REFERENCE>/manifest.txt once. False without GEN3_REFERENCE. */
static bool reference_on(void) {
	if (g_manifestRead) {
		return g_reference != NULL;
	}
	g_manifestRead = true;
	g_reference = environment("GEN3_REFERENCE");
	if (!g_reference) {
		return false;
	}
	char* path = must_alloc(strlen(g_reference) + 32);
	sprintf(path, "%s/manifest.txt", g_reference);
	size_t size = 0;
	char* text = (char*) file_read(path, &size);
	if (!text) {
		die("GEN3_REFERENCE is set, but %s cannot be read (tests/README.md: the Kotlin reference run writes it)", path);
	}
	free(path);
	unsigned lineNumber = 0;
	for (char* line = text; *line;) {
		char* end = strchr(line, '\n');
		if (end) {
			*end = 0;
		}
		++lineNumber;
		if (*line) {
			struct Entry entry = { 0 };
			char* space = strchr(line, ' ');
			if (space) {
				*space = 0;
			}
			entry.name = copy_string(line);
			entry.picture = ends_with(line, ".pix");
			bool ok = space != NULL;
			if (ok && entry.picture) {
				ok = sscanf(space + 1, "%u %u %x", &entry.width, &entry.height, &entry.crc) == 3;
			} else if (ok && ends_with(line, ".txt")) {
				ok = sscanf(space + 1, "%u %x", &entry.bytes, &entry.crc) == 2;
			} else {
				ok = false;
			}
			if (!ok) {
				die("%s/manifest.txt line %u is not \"<key>.pix <width> <height> <crc32>\" or \"<key>.txt <bytes> <crc32>\"",
				    g_reference, lineNumber);
			}
			g_entries = realloc(g_entries, (g_entryCount + 1) * sizeof(*g_entries));
			if (!g_entries) {
				die("out of memory");
			}
			g_entries[g_entryCount++] = entry;
		}
		if (!end) {
			break;
		}
		line = end + 1;
	}
	free(text);
	return true;
}

static struct Entry* entry_find(const char* key, const char* extension) {
	size_t keyLength = strlen(key);
	for (size_t i = 0; i < g_entryCount; ++i) {
		const char* name = g_entries[i].name;
		if (strncmp(name, key, keyLength) == 0 && strcmp(name + keyLength, extension) == 0) {
			return &g_entries[i];
		}
	}
	return NULL;
}

/* An entry's file as the manifest describes it: a picture's pixels (malloc'd) or a text's bytes (malloc'd, a 0 byte
 * after them). NULL with the reason in error when the file is missing, cut short, or not what the manifest lists. */
static void* entry_load(const struct Entry* entry, char* error, size_t errorSize) {
	char* path = must_alloc(strlen(g_reference) + 1 + strlen(entry->name) + 1);
	sprintf(path, "%s/%s", g_reference, entry->name);
	size_t size = 0;
	uint8_t* bytes = file_read(path, &size);
	void* result = NULL;
	if (!bytes) {
		snprintf(error, errorSize, "%s is in the manifest but cannot be read", path);
	} else if (!entry->picture) {
		if (size != entry->bytes) {
			snprintf(error, errorSize, "%s is %u bytes, the manifest lists %u", path, (unsigned) size, entry->bytes);
		} else if (duo_crc32(0, bytes, size) != entry->crc) {
			snprintf(error, errorSize, "%s has CRC32 %08X, the manifest lists %08X", path,
			         (unsigned) duo_crc32(0, bytes, size), (unsigned) entry->crc);
		} else {
			result = bytes;
			bytes = NULL;
		}
	} else {
		size_t count = (size_t) entry->width * entry->height;
		if (size < 16 || memcmp(bytes, "DPIX", 4) != 0 || read32le(bytes + 4) != 1) {
			snprintf(error, errorSize, "%s is not a version 1 reference picture (\"DPIX\", 1)", path);
		} else if (read32le(bytes + 8) != entry->width || read32le(bytes + 12) != entry->height) {
			snprintf(error, errorSize, "%s is %ux%u, the manifest lists %ux%u", path, (unsigned) read32le(bytes + 8),
			         (unsigned) read32le(bytes + 12), entry->width, entry->height);
		} else if (size != 16 + count * 4) {
			snprintf(error, errorSize, "%s is %u bytes, a %ux%u picture is %u", path, (unsigned) size, entry->width,
			         entry->height, (unsigned) (16 + count * 4));
		} else if (duo_crc32(0, bytes + 16, count * 4) != entry->crc) {
			snprintf(error, errorSize, "%s: its pixels have CRC32 %08X, the manifest lists %08X", path,
			         (unsigned) duo_crc32(0, bytes + 16, count * 4), (unsigned) entry->crc);
		} else {
			uint32_t* pixels = must_alloc(count * sizeof(*pixels));
			for (size_t i = 0; i < count; ++i) {
				pixels[i] = read32le(bytes + 16 + i * 4);
			}
			result = pixels;
		}
	}
	free(bytes);
	free(path);
	return result;
}

/* ---- the reference: pictures ---- */

/* "<scratch>/failures/<key><suffix>", its folders made. */
static const char* failure_path(const char* key, const char* suffix) {
	const char* path = t_format("%s/failures/%s%s", g_scratch, key, suffix);
	make_parents(path);
	return path;
}

/* Writes a picture as a PNG to look at: small ones enlarged (each pixel a square), so an 8x8 tile can be seen. */
static void png_for_eyes(const char* path, const uint32_t* pixels, unsigned width, unsigned height) {
	unsigned longer = width > height ? width : height;
	unsigned scale = longer >= 128 ? 1 : 256 / longer > 16 ? 16 : 256 / longer;
	uint32_t* big = must_alloc((size_t) width * scale * height * scale * sizeof(*big));
	for (unsigned y = 0; y < height * scale; ++y) {
		for (unsigned x = 0; x < width * scale; ++x) {
			big[(size_t) y * width * scale + x] = pixels[(size_t) (y / scale) * width + x / scale];
		}
	}
	if (!duo_png_write(path, big, width * scale, height * scale)) {
		printf("       (cannot write %s)\n", path);
	}
	free(big);
}

/* ---- recording new pictures (GEN3_REFERENCE_RECORD) ---- */

/*
 * The Kotlin oracle wrote every picture of FireRed, LeafGreen and Emerald; it never had Ruby or Sapphire. Their pictures
 * are recorded by the C code itself, once they have been looked at: with GEN3_REFERENCE_RECORD set, a picture whose key
 * the manifest does not have is written to the reference (a "DPIX" file) and added to manifest.txt (read again and
 * merged when the run ends, so a picture recorded by another run is kept). A key the manifest has is compared as
 * always: nothing already recorded is ever written again.
 */
static bool g_recorded;

static bool record_on(void) {
	return environment("GEN3_REFERENCE_RECORD") != NULL;
}

static bool record_picture(const char* key, const uint32_t* pixels, unsigned width, unsigned height) {
	size_t count = (size_t) width * height;
	uint8_t* bytes = must_alloc(16 + count * 4);
	memcpy(bytes, "DPIX", 4);
	const uint32_t header[3] = { 1, width, height };
	for (int k = 0; k < 3; ++k) {
		for (int b = 0; b < 4; ++b) {
			bytes[4 + k * 4 + b] = (uint8_t) (header[k] >> (8 * b));
		}
	}
	for (size_t i = 0; i < count; ++i) {
		for (int b = 0; b < 4; ++b) {
			bytes[16 + i * 4 + b] = (uint8_t) (pixels[i] >> (8 * b));
		}
	}
	char* path = must_alloc(strlen(g_reference) + 1 + strlen(key) + 8);
	sprintf(path, "%s/%s.pix", g_reference, key);
	make_parents(path);
	FILE* file = fopen(path, "wb");
	bool ok = file && fwrite(bytes, 1, 16 + count * 4, file) == 16 + count * 4;
	if (file) {
		ok = fclose(file) == 0 && ok;
	}
	if (ok) {
		struct Entry entry = { 0 };
		entry.name = must_alloc(strlen(key) + 8);
		sprintf(entry.name, "%s.pix", key);
		entry.picture = true;
		entry.width = width;
		entry.height = height;
		entry.crc = duo_crc32(0, bytes + 16, count * 4);
		entry.used = USED_COMPARED;
		g_entries = realloc(g_entries, (g_entryCount + 1) * sizeof(*g_entries));
		if (!g_entries) {
			die("out of memory");
		}
		g_entries[g_entryCount++] = entry;
		g_recorded = true;
		printf("       recorded %s (%ux%u)\n", path, width, height);
	}
	free(path);
	free(bytes);
	return ok;
}

static int entry_name_order(const void* a, const void* b) {
	return strcmp(((const struct Entry*) a)->name, ((const struct Entry*) b)->name);
}

/* manifest.txt again: the file as it is now (another run may have recorded too), the pictures this run recorded added,
 * sorted by name. */
static void record_manifest(void) {
	if (!g_recorded) {
		return;
	}
	char* path = must_alloc(strlen(g_reference) + 32);
	sprintf(path, "%s/manifest.txt", g_reference);
	size_t size = 0;
	char* old = (char*) file_read(path, &size);
	size_t lines = 1;
	for (size_t i = 0; old && i < size; ++i) {
		lines += old[i] == '\n';
	}
	const char** text = must_alloc((lines + g_entryCount) * sizeof(*text));
	size_t n = 0;
	for (char* line = old; line && *line;) {
		char* end = strchr(line, '\n');
		if (end) {
			*end = 0;
		}
		if (*line) {
			text[n++] = line;
		}
		if (!end) {
			break;
		}
		line = end + 1;
	}
	for (size_t i = 0; i < g_entryCount; ++i) {
		const struct Entry* e = &g_entries[i];
		size_t nameLength = strlen(e->name);
		bool listed = false;
		for (size_t k = 0; k < n && !listed; ++k) {
			listed = strncmp(text[k], e->name, nameLength) == 0 && text[k][nameLength] == ' ';
		}
		if (!listed && e->picture) {
			char* line = must_alloc(nameLength + 48);
			sprintf(line, "%s %u %u %08X", e->name, e->width, e->height, (unsigned) e->crc);
			text[n++] = line;
		}
	}
	struct Entry* sorted = must_alloc(n * sizeof(*sorted));
	for (size_t k = 0; k < n; ++k) {
		sorted[k].name = (char*) text[k];
	}
	qsort(sorted, n, sizeof(*sorted), entry_name_order);
	FILE* file = fopen(path, "wb");
	if (!file) {
		die("cannot write %s", path);
	}
	for (size_t k = 0; k < n; ++k) {
		fprintf(file, "%s\n", sorted[k].name);
	}
	if (fclose(file) != 0) {
		die("cannot write %s", path);
	}
	printf("recorded: %s now lists %u files\n", path, (unsigned) n);
}

bool expect_picture(const char* key, const uint32_t* pixels, unsigned width, unsigned height) {
	if (!reference_on()) {
		++g_now.notCompared;
		return true;
	}
	struct Entry* entry = entry_find(key, ".pix");
	if (!entry && record_on()) {
		if (record_picture(key, pixels, width, height)) {
			return true;
		}
		soft_fail("picture %s: GEN3_REFERENCE_RECORD is set, but it cannot be written to %s", key, g_reference);
		return false;
	}
	if (!entry) {
		const char* actualPath = failure_path(key, ".actual.png");
		png_for_eyes(actualPath, pixels, width, height);
		soft_fail("picture %s: no reference: %s/manifest.txt has no %s.pix (actual, %ux%u: %s)", key, g_reference, key, width,
		          height, actualPath);
		return false;
	}
	entry->used |= USED_COMPARED;
	char error[1024];
	uint32_t* expected = entry_load(entry, error, sizeof(error));
	if (!expected) {
		soft_fail("picture %s: %s", key, error);
		return false;
	}
	const char* actualPath = failure_path(key, ".actual.png");
	const char* expectedPath = failure_path(key, ".expected.png");
	const char* diffPath = failure_path(key, ".diff.png");
	bool same = false;
	if (entry->width != width || entry->height != height) {
		png_for_eyes(actualPath, pixels, width, height);
		png_for_eyes(expectedPath, expected, entry->width, entry->height);
		remove(diffPath);
		soft_fail("picture %s: size: expected %ux%u, actual %ux%u\n       expected: %s\n       actual:   %s", key, entry->width,
		          entry->height, width, height, expectedPath, actualPath);
	} else {
		size_t count = (size_t) width * height;
		size_t differing = 0, alphaOnly = 0;
		unsigned firstX = 0, firstY = 0, left = width, top = height, right = 0, bottom = 0;
		for (size_t i = 0; i < count; ++i) {
			if (pixels[i] == expected[i]) {
				continue;
			}
			unsigned x = (unsigned) (i % width), y = (unsigned) (i / width);
			if (!differing++) {
				firstX = x;
				firstY = y;
			}
			if (((pixels[i] ^ expected[i]) & 0x00FFFFFF) == 0) {
				++alphaOnly;
			}
			left = x < left ? x : left;
			top = y < top ? y : top;
			right = x > right ? x : right;
			bottom = y > bottom ? y : bottom;
		}
		same = differing == 0;
		if (same) {
			/* pictures left by an earlier, failing run would mislead */
			remove(actualPath);
			remove(expectedPath);
			remove(diffPath);
		} else {
			/* The difference: the expected picture dimmed; magenta where the colours differ, yellow where only the
			 * top byte (alpha, which a PNG here does not show) does. */
			uint32_t* diff = must_alloc(count * sizeof(*diff));
			for (size_t i = 0; i < count; ++i) {
				diff[i] = pixels[i] == expected[i] ? (expected[i] >> 2) & 0x003F3F3F
				          : ((pixels[i] ^ expected[i]) & 0x00FFFFFF) ? 0x00FF00FF : 0x00FFFF00;
			}
			png_for_eyes(actualPath, pixels, width, height);
			png_for_eyes(expectedPath, expected, width, height);
			png_for_eyes(diffPath, diff, width, height);
			free(diff);
			size_t first = (size_t) firstY * width + firstX;
			soft_fail("picture %s: %ux%u, %u of %u pixels differ (%u only in the top byte); first at (%u, %u): expected "
			          "%08X, actual %08X; all inside (%u, %u)..(%u, %u)\n       expected: %s\n       actual:   %s\n"
			          "       diff:     %s",
			          key, width, height, (unsigned) differing, (unsigned) count, (unsigned) alphaOnly, firstX, firstY,
			          (unsigned) expected[first], (unsigned) pixels[first], left, top, right, bottom, expectedPath, actualPath,
			          diffPath);
		}
	}
	free(expected);
	return same;
}

const uint32_t* t_reference_picture(const char* key, unsigned* width, unsigned* height) {
	if (!reference_on()) {
		t_skip(NULL, 0, "GEN3_REFERENCE is not set: no input picture %s", key);
	}
	struct Entry* entry = entry_find(key, ".pix");
	if (!entry) {
		t_fail(NULL, 0, "input picture %s: %s/manifest.txt has no %s.pix", key, g_reference, key);
	}
	entry->used |= USED_READ;
	char error[1024];
	uint32_t* loaded = entry_load(entry, error, sizeof(error));
	if (!loaded) {
		t_fail(NULL, 0, "input picture %s: %s", key, error);
	}
	size_t size = (size_t) entry->width * entry->height * sizeof(*loaded);
	uint32_t* pixels = t_alloc(size);
	memcpy(pixels, loaded, size);
	free(loaded);
	*width = entry->width;
	*height = entry->height;
	return pixels;
}

/* ---- the reference: texts ---- */

/* The line of text that holds the byte at, as a string of its own (cut after 200 characters). */
static const char* line_at(const char* text, size_t size, size_t at, unsigned* number) {
	size_t start = 0;
	*number = 1;
	for (size_t i = 0; i < at && i < size; ++i) {
		if (text[i] == '\n') {
			start = i + 1;
			++*number;
		}
	}
	size_t end = start;
	while (end < size && text[end] != '\n' && end - start < 200) {
		++end;
	}
	char* line = t_alloc(end - start + 1);
	memcpy(line, text + start, end - start);
	return line;
}

static void text_write(const char* path, const char* text, size_t size) {
	FILE* file = fopen(path, "wb");
	if (!file || fwrite(text, 1, size, file) != size) {
		printf("       (cannot write %s)\n", path);
	}
	if (file) {
		fclose(file);
	}
}

bool expect_text(const char* key, const char* text) {
	if (!reference_on()) {
		++g_now.notCompared;
		return true;
	}
	size_t size = strlen(text);
	const char* actualPath = failure_path(key, ".actual.txt");
	const char* expectedPath = failure_path(key, ".expected.txt");
	struct Entry* entry = entry_find(key, ".txt");
	if (!entry) {
		text_write(actualPath, text, size);
		soft_fail("text %s: no reference: %s/manifest.txt has no %s.txt (actual: %s)", key, g_reference, key, actualPath);
		return false;
	}
	entry->used |= USED_COMPARED;
	char error[1024];
	char* expected = entry_load(entry, error, sizeof(error));
	if (!expected) {
		soft_fail("text %s: %s", key, error);
		return false;
	}
	bool same = size == entry->bytes && memcmp(text, expected, size) == 0;
	if (same) {
		remove(actualPath);
		remove(expectedPath);
	} else {
		size_t at = 0;
		while (at < size && at < entry->bytes && text[at] == expected[at]) {
			++at;
		}
		unsigned number = 0;
		const char* expectedLine = line_at(expected, entry->bytes, at, &number);
		const char* actualLine = line_at(text, size, at, &number);
		text_write(actualPath, text, size);
		text_write(expectedPath, expected, entry->bytes);
		soft_fail("text %s: %u bytes, expected %u; first difference in line %u:\n       expected: %s\n       actual:   %s\n"
		          "       expected: %s\n       actual:   %s",
		          key, (unsigned) size, entry->bytes, number, expectedLine, actualLine, expectedPath, actualPath);
	}
	free(expected);
	return same;
}

const char* t_reference_text(const char* key, size_t* size) {
	if (!reference_on()) {
		t_skip(NULL, 0, "GEN3_REFERENCE is not set: no input text %s", key);
	}
	struct Entry* entry = entry_find(key, ".txt");
	if (!entry) {
		t_fail(NULL, 0, "input text %s: %s/manifest.txt has no %s.txt", key, g_reference, key);
	}
	entry->used |= USED_READ;
	char error[1024];
	char* loaded = entry_load(entry, error, sizeof(error));
	if (!loaded) {
		t_fail(NULL, 0, "input text %s: %s", key, error);
	}
	char* text = t_alloc((size_t) entry->bytes + 1);
	memcpy(text, loaded, entry->bytes);
	free(loaded);
	if (size) {
		*size = entry->bytes;
	}
	return text;
}

/* ---- after the run: which references no test used ---- */

/* Prints how many reference files each test class used, and with listUnused every file no test used. */
static void usage_report(bool listUnused) {
	size_t compared = 0, read = 0, unused = 0;
	for (size_t i = 0; i < g_entryCount; ++i) {
		compared += (g_entries[i].used & USED_COMPARED) != 0;
		read += g_entries[i].used == USED_READ;
		unused += g_entries[i].used == 0;
	}
	printf("reference %s: %u files, %u compared, %u read as input only, %u not used\n", g_reference, (unsigned) g_entryCount,
	       (unsigned) compared, (unsigned) read, (unsigned) unused);
	/* the manifest is sorted, so a class's files follow each other */
	for (size_t i = 0; i < g_entryCount;) {
		const char* name = g_entries[i].name;
		size_t classLength = strcspn(name, "/");
		size_t total = 0, used = 0;
		size_t j = i;
		for (; j < g_entryCount && strncmp(g_entries[j].name, name, classLength) == 0 && g_entries[j].name[classLength] == '/';
		     ++j) {
			++total;
			used += g_entries[j].used != 0;
		}
		if (j == i) {
			j = i + 1; /* a file at the top of the folder */
			total = 1;
			used = g_entries[i].used != 0;
		}
		printf("  %-28.*s %4u of %4u used\n", (int) classLength, name, (unsigned) used, (unsigned) total);
		i = j;
	}
	if (listUnused) {
		for (size_t i = 0; i < g_entryCount; ++i) {
			if (!g_entries[i].used) {
				printf("  not used: %s\n", g_entries[i].name);
			}
		}
	}
}

/* The coverage check: every reference file whose name starts with a prefix listed in the file at path (a prefix a
 * line; # starts a comment; the line * means every file) must have been compared or read by a test of this run.
 * True when so. */
static bool coverage_check(const char* path) {
	size_t size = 0;
	char* text = (char*) file_read(path, &size);
	if (!text) {
		die("cannot read the coverage list %s", path);
	}
	bool ok = true;
	unsigned prefixes = 0;
	for (char* line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
		while (*line == ' ' || *line == '\t') {
			++line;
		}
		char* end = line + strcspn(line, "# \t");
		*end = 0;
		if (!*line) {
			continue;
		}
		++prefixes;
		const char* prefix = strcmp(line, "*") == 0 ? "" : line;
		size_t total = 0, unused = 0;
		for (size_t i = 0; i < g_entryCount; ++i) {
			if (strncmp(g_entries[i].name, prefix, strlen(prefix)) != 0) {
				continue;
			}
			++total;
			if (!g_entries[i].used) {
				if (unused++ < 40) {
					printf("  NOT COMPARED: %s\n", g_entries[i].name);
				}
			}
		}
		if (unused > 40) {
			printf("  ... and %u more (--unused lists every one)\n", (unsigned) (unused - 40));
		}
		if (!total) {
			printf("COVERAGE FAILED for \"%s\": no reference file starts with it (a misspelt prefix in %s?)\n", line, path);
			ok = false;
		} else if (unused) {
			printf("COVERAGE FAILED for \"%s\": %u of its %u reference files were not compared by any test\n", line,
			       (unsigned) unused, (unsigned) total);
			ok = false;
		} else {
			printf("coverage of \"%s\": all %u reference files used\n", line, (unsigned) total);
		}
	}
	if (!prefixes) {
		printf("coverage: %s lists no prefix yet, nothing is required\n", path);
	}
	free(text);
	return ok;
}

/* --verify-reference: every file of the manifest is there and is what the manifest lists. */
static int reference_verify(void) {
	if (!reference_on()) {
		printf("skipped: GEN3_REFERENCE is not set\n");
		return EXIT_SKIPPED;
	}
	size_t bad = 0, pictures = 0, texts = 0;
	unsigned long long bytes = 0;
	for (size_t i = 0; i < g_entryCount; ++i) {
		char error[1024];
		void* loaded = entry_load(&g_entries[i], error, sizeof(error));
		if (!loaded) {
			printf("  FAIL %s\n", error);
			++bad;
		}
		free(loaded);
		if (g_entries[i].picture) {
			++pictures;
			bytes += 16 + (unsigned long long) g_entries[i].width * g_entries[i].height * 4;
		} else {
			++texts;
			bytes += g_entries[i].bytes;
		}
		for (size_t j = i + 1; j < g_entryCount && j < i + 2; ++j) {
			if (strcmp(g_entries[i].name, g_entries[j].name) >= 0) {
				printf("  FAIL the manifest is not sorted, or lists a file twice, at %s\n", g_entries[j].name);
				++bad;
			}
		}
	}
	printf("reference %s: %u pictures and %u texts, %llu bytes; %u bad\n", g_reference, (unsigned) pictures, (unsigned) texts,
	       bytes, (unsigned) bad);
	if (!g_entryCount) {
		printf("  FAIL the manifest lists nothing\n");
		return EXIT_FAILED;
	}
	return bad ? EXIT_FAILED : 0;
}

/* --png KEY FILE */
static int reference_png(const char* key, const char* path) {
	if (!reference_on()) {
		die("GEN3_REFERENCE is not set");
	}
	struct Entry* entry = entry_find(key, ".pix");
	if (!entry) {
		die("%s/manifest.txt has no %s.pix", g_reference, key);
	}
	char error[1024];
	uint32_t* pixels = entry_load(entry, error, sizeof(error));
	if (!pixels) {
		die("%s", error);
	}
	make_parents(path);
	png_for_eyes(path, pixels, entry->width, entry->height);
	printf("%s: %ux%u -> %s\n", key, entry->width, entry->height, path);
	free(pixels);
	return 0;
}

/* ---- main ---- */

/* Runs one test to its end, or to its first failed assertion or its skip; what happened is in g_now. */
static void test_run(const struct Registered* test) {
	memset(&g_now, 0, sizeof(g_now));
	g_now.test = test;
	if (setjmp(g_now.end) == 0) {
		test->test->run();
	}
	blocks_free();
}

static void help(void) {
	printf("gen3-tests [options] [PATTERN...]\n"
	       "\n"
	       "Runs the Gen III tests whose name (\"Class.test\") matches a PATTERN (* stands for any run of characters;\n"
	       "\"BagScreenRomTest.*\" is one class), or all of them. Reads GEN3_ROMS, GEN3_CAPTURES and GEN3_REFERENCE.\n"
	       "\n"
	       "  --list              print the tests' names and exit\n"
	       "  --quiet             print only failures and the summary\n"
	       "  --scratch DIR       where the pictures of failed comparisons go, under DIR/failures\n"
	       "                      (default: %s)\n"
	       "  --unused            after the run, list every reference file no test compared or read\n"
	       "  --coverage FILE     after the run, check that every reference file whose name starts with a prefix\n"
	       "                      listed in FILE was compared or read by a test. The exit code is then this check's\n"
	       "                      alone: failing tests are printed but do not count\n"
	       "  --verify-reference  check every file of the reference's manifest (there, its size, its CRC32) and exit\n"
	       "  --png KEY FILE      write the reference picture KEY as a PNG to look at, and exit\n"
	       "\n"
	       "Exit code: 0 all passed; 1 a test failed (or the coverage check); 77 every test that ran was skipped\n"
	       "(files or folders not here); 2 wrong arguments, or no test matches.\n",
	       T_SCRATCH);
}

int main(int argc, char** argv) {
	bool list = false, unusedList = false;
	const char* coverage = NULL;
	const char** patterns = must_alloc((size_t) argc * sizeof(*patterns));
	int patternCount = 0;
	for (int i = 1; i < argc; ++i) {
		const char* argument = argv[i];
		if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0) {
			help();
			return 0;
		} else if (strcmp(argument, "--list") == 0) {
			list = true;
		} else if (strcmp(argument, "--quiet") == 0) {
			g_quiet = true;
		} else if (strcmp(argument, "--unused") == 0) {
			unusedList = true;
		} else if (strcmp(argument, "--verify-reference") == 0) {
			return reference_verify();
		} else if (strcmp(argument, "--scratch") == 0 && i + 1 < argc) {
			g_scratch = argv[++i];
		} else if (strcmp(argument, "--coverage") == 0 && i + 1 < argc) {
			coverage = argv[++i];
		} else if (strcmp(argument, "--png") == 0 && i + 2 < argc) {
			return reference_png(argv[i + 1], argv[i + 2]);
		} else if (argument[0] == '-') {
			die("unknown or incomplete option %s (--help lists them)", argument);
		} else {
			patterns[patternCount++] = argument;
		}
	}
	qsort(g_tests, g_testCount, sizeof(*g_tests), registered_order);
	for (size_t i = 1; i < g_testCount; ++i) {
		if (strcmp(g_tests[i - 1].fullName, g_tests[i].fullName) == 0) {
			die("two tests are named %s", g_tests[i].fullName);
		}
	}

	unsigned ran = 0, passed = 0, failed = 0, skipped = 0;
	for (size_t i = 0; i < g_testCount; ++i) {
		bool chosen = patternCount == 0;
		for (int p = 0; p < patternCount; ++p) {
			chosen = chosen || matches(patterns[p], g_tests[i].fullName);
		}
		if (!chosen) {
			continue;
		}
		++ran;
		if (list) {
			printf("%s\n", g_tests[i].fullName);
			continue;
		}
		test_run(&g_tests[i]);
		if (g_now.failed) {
			++failed;
			printf("FAILED %s\n", g_tests[i].fullName);
		} else if (g_now.skipped || g_now.notCompared) {
			++skipped;
			if (!g_quiet) {
				if (g_now.skipped) {
					printf("skip   %s: %s\n", g_tests[i].fullName, g_now.skipReason);
				} else {
					printf("skip   %s: GEN3_REFERENCE is not set, %u pictures or texts not compared\n", g_tests[i].fullName,
					       g_now.notCompared);
				}
			}
		} else {
			++passed;
			if (!g_quiet) {
				printf("ok     %s\n", g_tests[i].fullName);
			}
		}
		fflush(stdout);
	}
	g_now.test = NULL;
	if (patternCount && !ran) {
		die("no test matches (of %u; --list prints them)", (unsigned) g_testCount);
	}
	if (list) {
		return 0;
	}
	printf("%u tests: %u passed, %u failed, %u skipped\n", ran, passed, failed, skipped);
	if (failed) {
		printf("pictures of failed comparisons: %s/failures\n", g_scratch);
	}
	record_manifest();

	int result = failed ? EXIT_FAILED : (ran && skipped == ran) ? EXIT_SKIPPED : 0;
	if (coverage || unusedList) {
		if (!reference_on()) {
			printf("skipped: GEN3_REFERENCE is not set, so which reference files were compared is not known\n");
			result = coverage ? EXIT_SKIPPED : result;
		} else {
			usage_report(unusedList);
			if (coverage) {
				result = coverage_check(coverage) ? 0 : EXIT_FAILED;
			}
		}
	}
	fflush(stdout);
	return result;
}
