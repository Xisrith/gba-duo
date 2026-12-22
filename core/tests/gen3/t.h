/* t.h: what a Gen III test file includes (tests/README.md). The tests here are the Kotlin tests of
 * app/src/test/java/com/khumam/gbaduo translated, one .c file per Kotlin test class with the class's name, linked
 * straight to core/gen3 and core/gfx (no emulator, no core DLL). The Kotlin code is the oracle: every picture the C
 * code builds must equal the Kotlin one, kept under GEN3_REFERENCE, pixel for pixel (expect_picture).
 *
 *     #include "t.h"
 *
 *     TEST(aBandIsTakenAfterTwoLoopsInARow) {       // "SplitGateTest.aBandIsTakenAfterTwoLoopsInARow" in SplitGateTest.c
 *         ...
 *         ASSERT_EQ_INT(battle, gate.band);
 *     }
 *
 * A failed ASSERT_* ends its test, as a JUnit assertion does; the tests after it still run. expect_picture and
 * expect_text report a difference and let the test go on, so one run shows every picture that is off. */
#ifndef GEN3_T_H
#define GEN3_T_H

#include "gen3_mem.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- registration ---- */

struct T_Test {
	const char* file; /* __FILE__: its name without ".c" is the class */
	const char* name;
	int line;
	void (*run)(void);
};

void t_register(const struct T_Test* test);

#define TEST(test_name) \
	static void t_run_##test_name(void); \
	static const struct T_Test t_test_##test_name = { __FILE__, #test_name, __LINE__, t_run_##test_name }; \
	__attribute__((constructor)) static void t_register_##test_name(void) { t_register(&t_test_##test_name); } \
	static void t_run_##test_name(void)

/* ---- assertions: a failure ends the test ---- */

#define ASSERT_TRUE(condition) t_assert_true((condition) != 0, #condition, __FILE__, __LINE__)
#define ASSERT_FALSE(condition) t_assert_true((condition) == 0, "!(" #condition ")", __FILE__, __LINE__)
/* Whole numbers of any type up to 64 bits (compared as long long), printed in decimal; _HEX prints them in hex. */
#define ASSERT_EQ_INT(expected, actual) t_assert_eq_int((long long) (expected), (long long) (actual), false, #actual, __FILE__, __LINE__)
#define ASSERT_EQ_HEX(expected, actual) t_assert_eq_int((long long) (expected), (long long) (actual), true, #actual, __FILE__, __LINE__)
#define ASSERT_NE_INT(unexpected, actual) t_assert_ne_int((long long) (unexpected), (long long) (actual), #actual, __FILE__, __LINE__)
/* C strings; NULL equals only NULL. */
#define ASSERT_EQ_STR(expected, actual) t_assert_eq_str((expected), (actual), #actual, __FILE__, __LINE__)
/* Arrays of int: the counts, then each element. T_INTS(2, 1, 0) is an expected array and its count:
 *     ASSERT_EQ_INTS(T_INTS(2, 1, 0, 2, 2, 1), stats, statCount); */
#define ASSERT_EQ_INTS(...) T_ASSERT_EQ_INTS(__VA_ARGS__) /* (expected, expected count, actual, actual count) */
#define T_ASSERT_EQ_INTS(expected, expected_count, actual, actual_count) \
	t_assert_eq_ints((expected), (size_t) (expected_count), (actual), (size_t) (actual_count), #actual, __FILE__, __LINE__)
#define T_INTS(...) ((const int[]) { __VA_ARGS__ }), (sizeof((const int[]) { __VA_ARGS__ }) / sizeof(int))
/* size bytes of memory (also arrays of uint32_t pixels: pass the size in bytes). */
#define ASSERT_EQ_BYTES(expected, actual, size) t_assert_eq_bytes((expected), (actual), (size_t) (size), #actual, __FILE__, __LINE__)
#define ASSERT_NULL(pointer) t_assert_true((pointer) == NULL, #pointer " == NULL", __FILE__, __LINE__)
#define ASSERT_NOT_NULL(pointer) t_assert_true((pointer) != NULL, #pointer " != NULL", __FILE__, __LINE__)
/* Fails the test with a printf message. */
#define FAIL(...) t_fail(__FILE__, __LINE__, __VA_ARGS__)

/* JUnit's assumeTrue: ends the test as skipped, with a printf reason, unless the condition holds. */
#define ASSUME(condition, ...) \
	do { \
		if (!(condition)) { \
			t_skip(__FILE__, __LINE__, __VA_ARGS__); \
		} \
	} while (0)
#define SKIP(...) t_skip(__FILE__, __LINE__, __VA_ARGS__)

/* The message the Kotlin assertion carried ("firered: move 2"): printed with every failure of this test from now
 * on, until set again. t_context(NULL) clears it. */
void t_context(const char* format, ...) __attribute__((format(printf, 1, 2)));

void t_assert_true(bool ok, const char* what, const char* file, int line);
void t_assert_eq_int(long long expected, long long actual, bool hex, const char* what, const char* file, int line);
void t_assert_ne_int(long long unexpected, long long actual, const char* what, const char* file, int line);
void t_assert_eq_str(const char* expected, const char* actual, const char* what, const char* file, int line);
void t_assert_eq_ints(const int* expected, size_t expectedCount, const int* actual, size_t actualCount, const char* what,
                      const char* file, int line);
void t_assert_eq_bytes(const void* expected, const void* actual, size_t size, const char* what, const char* file, int line);
_Noreturn void t_fail(const char* file, int line, const char* format, ...) __attribute__((format(printf, 3, 4)));
_Noreturn void t_skip(const char* file, int line, const char* format, ...) __attribute__((format(printf, 3, 4)));

/* ---- memory and strings that last until the test ends (freed by the runner, also after a failed assertion) ---- */

void* t_alloc(size_t size); /* zeroed; never NULL */
const char* t_format(const char* format, ...) __attribute__((format(printf, 1, 2)));

/* ---- the ROMs (GEN3_ROMS) ---- */

struct T_Rom {
	const char* release; /* "firered", "leafgreen", "emerald" (the Kotlin tests' tag), "ruby" or "sapphire" */
	const char* code;    /* "BPRE", "BPGE", "BPEE": for Gen3Game.detect */
	int revision;        /* 1, 1, 0 */
	const uint8_t* bytes; /* the whole file: byte i is GBA address 0x08000000 + i */
	size_t size;
};

/* The ROM of a release, read once and kept for the whole run. NULL when GEN3_ROMS is not set or the file is not in
 * it: the Kotlin tests then leave the release out ("?: continue") or skip (assumeTrue). */
const struct T_Rom* t_rom(const char* release);

/* The same, but skips the test when the ROM is not there. */
const struct T_Rom* t_need_rom(const char* release);

/* ---- the captures (GEN3_CAPTURES) ---- */

/* The old app's snapshot slot (gen3/Snapshot.kt, app/src/main/cpp/snapshot.h): what every Kotlin reader was given. */
#define T_SNAPSHOT_OFF_FRAME 0u     /* u64 */
#define T_SNAPSHOT_OFF_BAND_ROWS 8u /* u32 */
#define T_SNAPSHOT_OFF_FLAGS 12u    /* u32 */
#define T_SNAPSHOT_OFF_IWRAM 16u
#define T_SNAPSHOT_OFF_EWRAM (T_SNAPSHOT_OFF_IWRAM + GEN3_IWRAM_SIZE)
#define T_SNAPSHOT_OFF_BAND (T_SNAPSHOT_OFF_EWRAM + GEN3_EWRAM_SIZE)
#define T_SNAPSHOT_OFF_VRAM (T_SNAPSHOT_OFF_BAND + GEN3_BAND_WIDTH * GEN3_BAND_MAX_ROWS * 4u)
#define T_SNAPSHOT_OFF_PALETTE (T_SNAPSHOT_OFF_VRAM + GEN3_VRAM_SIZE)
#define T_SNAPSHOT_OFF_OAM (T_SNAPSHOT_OFF_PALETTE + GEN3_PALETTE_SIZE)
#define T_SNAPSHOT_BYTES (T_SNAPSHOT_OFF_OAM + GEN3_OAM_SIZE) /* 548880 */

/* A capture in memory. bytes is the test's own copy of the slot, laid out as above and T_SNAPSHOT_BYTES long: a test
 * may change it (the Kotlin tests patch a word now and then); that is not game memory. mem points into bytes (its
 * rom is NULL: set mem.rom and mem.romSize from a T_Rom). After changing the header's band rows, flags or frame in
 * bytes, call t_capture_refresh. */
struct T_Capture {
	uint8_t* bytes;
	struct Gen3Mem mem;
};

/* "<GEN3_CAPTURES>/<name>.snap", a whole slot (the Kotlin tests' ByteBuffer.wrap(file.readBytes())). The name is
 * a printf format and may hold a folder ("popups/party_%s_%s"). NULL when GEN3_CAPTURES is not set or the file is not
 * there (the Kotlin tests' "?: continue"); a file of another length than a slot fails the test. */
struct T_Capture* t_capture_snap(const char* nameFormat, ...) __attribute__((format(printf, 1, 2)));

/* "<GEN3_CAPTURES>/<name>.ram", a harness dump (IWRAM then EWRAM), placed at T_SNAPSHOT_OFF_IWRAM of a zeroed slot,
 * as the Kotlin tests' snapshot() does. NULL when it is not there. */
struct T_Capture* t_capture_ram(const char* nameFormat, ...) __attribute__((format(printf, 1, 2)));

/* A zeroed slot, for the tests that build memory by hand (Gen3BattleTest, MenuFadeTest). */
struct T_Capture* t_capture_blank(void);

/* Reads the header of capture->bytes again into capture->mem (band rows, flags, frame). */
void t_capture_refresh(struct T_Capture* capture);

/* Whether "<GEN3_CAPTURES>/<name>" is a file (the name with its extension, a printf format). */
bool t_capture_exists(const char* nameFormat, ...) __attribute__((format(printf, 1, 2)));

/* ---- the Kotlin reference (GEN3_REFERENCE; written by the Kotlin tests, see tests/README.md) ---- */

/* Compares pixels (width to a row; each the Kotlin IntArray's value, 0xAARRGGBB) with the reference picture <key>
 * ("Gen3AssetsRomTest/fireRedCommandsAndMovesMatchTheGame/firered/commands"), all 32 bits of every pixel. True when
 * they are the same. A difference (also in size, or a key with no reference) fails the test, says where, and writes
 * <key>.actual.png, <key>.expected.png and <key>.diff.png under the scratch folder; the test goes on.
 * Without GEN3_REFERENCE nothing is compared and the test counts as skipped (unless something else fails it). */
bool expect_picture(const char* key, const uint32_t* pixels, unsigned width, unsigned height);

/* Compares text (lines ending in "\n") with the reference text <key> (<key>.txt), byte for byte; as expect_picture. */
bool expect_text(const char* key, const char* text);

/* An input the Kotlin test generated and wrote beside its pictures: the reference picture <key>, or the reference
 * text <key> (size, if not NULL: its length; a 0 byte follows it). Skips the test without GEN3_REFERENCE; a key with
 * no reference fails it. */
const uint32_t* t_reference_picture(const char* key, unsigned* width, unsigned* height);
const char* t_reference_text(const char* key, size_t* size);

#endif
