/* SelfTest.c: the runner tested on itself (selftest.cmake runs these one by one on the folders fixture.c writes).
 * Half of them must fail: selftest.cmake checks that they do, and what they say. No Gen III code is used. */
#include "fixture.h"
#include "t.h"

#include <stdio.h>
#include <string.h>

#define GRADIENT "SelfTest/gradient"

static uint32_t* gradient(void) {
	uint32_t* pixels = t_alloc(FIXTURE_W * FIXTURE_H * sizeof(*pixels));
	for (unsigned y = 0; y < FIXTURE_H; ++y) {
		for (unsigned x = 0; x < FIXTURE_W; ++x) {
			pixels[y * FIXTURE_W + x] = fixture_pixel(x, y);
		}
	}
	return pixels;
}

/* ---- must pass ---- */

TEST(aReferencePictureEqualsItselfLoadedBack) {
	unsigned width = 0, height = 0;
	const uint32_t* loaded = t_reference_picture(GRADIENT, &width, &height);
	ASSERT_EQ_INT(FIXTURE_W, width);
	ASSERT_EQ_INT(FIXTURE_H, height);
	ASSERT_EQ_HEX(0x801E3202, loaded[1 * FIXTURE_W + 1]); /* (1, 1): alpha 0x80, red 30, green 50, blue 2 */
	ASSERT_TRUE(expect_picture(GRADIENT, loaded, width, height));
	ASSERT_TRUE(expect_picture(GRADIENT, gradient(), FIXTURE_W, FIXTURE_H));
}

TEST(aReferenceTextEqualsItself) {
	size_t size = 0;
	const char* loaded = t_reference_text("SelfTest/words", &size);
	ASSERT_EQ_INT(strlen(FIXTURE_WORDS), size);
	ASSERT_EQ_STR(FIXTURE_WORDS, loaded);
	ASSERT_TRUE(expect_text("SelfTest/words", FIXTURE_WORDS));
}

TEST(everyAssertionPassesWhenItShould) {
	const int values[] = { 2, 1, 0 };
	t_context("release %s, case %d", "made up", 3);
	ASSERT_TRUE(1 + 1 == 2);
	ASSERT_FALSE(1 + 1 == 3);
	ASSERT_EQ_INT(-5, 2 - 7);
	ASSERT_EQ_HEX(0xFF7B7B7Bu, 0xFF000000u | 0x7B7B7Bu);
	ASSERT_NE_INT(4, 5);
	ASSERT_EQ_STR("FIGHT", t_format("FI%s", "GHT"));
	ASSERT_EQ_STR(NULL, NULL);
	ASSERT_EQ_INTS(T_INTS(2, 1, 0), values, 3);
	ASSERT_EQ_BYTES("abc", "abc", 3);
	ASSERT_NULL(NULL);
	ASSERT_NOT_NULL(values);
	ASSUME(values[0] == 2, "not skipped");
}

TEST(theFixtureRomLoadsByRelease) {
	const struct T_Rom* rom = t_need_rom("emerald");
	ASSERT_EQ_STR("emerald", rom->release);
	ASSERT_EQ_STR("BPEE", rom->code);
	ASSERT_EQ_INT(0, rom->revision);
	ASSERT_EQ_INT(FIXTURE_ROM_BYTES, rom->size);
	for (size_t i = 0; i < rom->size; ++i) {
		ASSERT_EQ_INT(fixture_byte(i, FIXTURE_ROM_SEED), rom->bytes[i]);
	}
	ASSERT_TRUE(t_rom("emerald") == rom); /* read once */
	ASSERT_NULL(t_rom("firered"));        /* not in the fixture's folder: a test leaves the release out */
}

TEST(aSnapCaptureIsTheWholeSlot) {
	struct T_Capture* capture = t_capture_snap("folder/%s_up", "made");
	ASSERT_NOT_NULL(capture);
	for (size_t i = 16; i < T_SNAPSHOT_BYTES; ++i) {
		if (capture->bytes[i] != fixture_byte(i, FIXTURE_SNAP_SEED)) {
			FAIL("byte %u of the snapshot", (unsigned) i);
		}
	}
	/* the areas are where Snapshot.kt has them */
	ASSERT_EQ_INT(548880, T_SNAPSHOT_BYTES);
	ASSERT_TRUE(capture->mem.iwram == capture->bytes + 16);
	ASSERT_TRUE(capture->mem.ewram == capture->bytes + 16 + 0x8000);
	ASSERT_TRUE(capture->mem.band == capture->bytes + 16 + 0x8000 + 0x40000);
	ASSERT_TRUE(capture->mem.vram == capture->mem.band + 240 * 160 * 4);
	ASSERT_TRUE(capture->mem.palette == capture->mem.vram + 0x18000);
	ASSERT_TRUE(capture->mem.oam == capture->mem.palette + 0x400);
	ASSERT_TRUE(capture->mem.oam + 0x400 == capture->bytes + T_SNAPSHOT_BYTES);
	ASSERT_NULL(capture->mem.rom);
	ASSERT_TRUE(capture->mem.frame == FIXTURE_SNAP_FRAME);
	ASSERT_EQ_INT(FIXTURE_SNAP_BAND_ROWS, capture->mem.bandRows);
	ASSERT_EQ_INT(FIXTURE_SNAP_FLAGS, capture->mem.flags);
	/* a test may change its copy; the header is read again on request */
	capture->bytes[T_SNAPSHOT_OFF_FLAGS] = 1;
	t_capture_refresh(capture);
	ASSERT_EQ_INT(1, capture->mem.flags);

	ASSERT_NULL(t_capture_snap("no_such_capture"));
	ASSERT_TRUE(t_capture_exists("folder/made_up.snap"));
	ASSERT_FALSE(t_capture_exists("folder/made_up.png"));
}

TEST(aRamCaptureGoesToIwramAndEwram) {
	struct T_Capture* capture = t_capture_ram("made_up");
	ASSERT_NOT_NULL(capture);
	for (size_t i = 0; i < GEN3_IWRAM_SIZE; ++i) {
		ASSERT_EQ_INT(fixture_byte(i, FIXTURE_RAM_SEED), capture->mem.iwram[i]);
	}
	for (size_t i = 0; i < GEN3_EWRAM_SIZE; ++i) {
		ASSERT_EQ_INT(fixture_byte(GEN3_IWRAM_SIZE + i, FIXTURE_RAM_SEED), capture->mem.ewram[i]);
	}
	/* the rest of the slot is zero, as the Kotlin tests' ByteBuffer.allocate leaves it */
	for (size_t i = 0; i < 16; ++i) {
		ASSERT_EQ_INT(0, capture->bytes[i]);
	}
	for (size_t i = T_SNAPSHOT_OFF_BAND; i < T_SNAPSHOT_BYTES; ++i) {
		ASSERT_EQ_INT(0, capture->bytes[i]);
	}
	ASSERT_NULL(t_capture_ram("folder/made_up")); /* there is only a .snap of that name */

	struct T_Capture* blank = t_capture_blank();
	for (size_t i = 0; i < T_SNAPSHOT_BYTES; ++i) {
		ASSERT_EQ_INT(0, blank->bytes[i]);
	}
}

/* ---- must fail ---- */

TEST(onePixelChangedMustFail) {
	uint32_t* pixels = gradient();
	pixels[2 * FIXTURE_W + 3] ^= 0x00000100; /* (3, 2): green 100 becomes 101 */
	bool same = expect_picture(GRADIENT, pixels, FIXTURE_W, FIXTURE_H);
	printf("the test went on: the comparison gave %d\n", same);
}

TEST(onlyTheAlphaChangedMustFail) {
	uint32_t* pixels = gradient();
	pixels[1 * FIXTURE_W + 1] |= 0xFF000000u;
	pixels[4 * FIXTURE_W + 6] &= 0x00FFFFFFu;
	expect_picture(GRADIENT, pixels, FIXTURE_W, FIXTURE_H);
}

TEST(aWrongSizeMustFail) {
	expect_picture(GRADIENT, gradient(), FIXTURE_H, FIXTURE_W);
}

TEST(aMissingKeyMustFail) {
	expect_picture("SelfTest/no_such_picture", gradient(), FIXTURE_W, FIXTURE_H);
}

TEST(threePicturesTheSecondOffMustFailOnce) {
	uint32_t* off = gradient();
	off[0] = 0;
	off[FIXTURE_W * FIXTURE_H - 1] = 0;
	bool first = expect_picture(GRADIENT, gradient(), FIXTURE_W, FIXTURE_H);
	bool second = expect_picture(GRADIENT, off, FIXTURE_W, FIXTURE_H);
	bool third = expect_picture(GRADIENT, gradient(), FIXTURE_W, FIXTURE_H);
	printf("the three comparisons gave %d %d %d\n", first, second, third);
}

TEST(aChangedTextMustFail) {
	expect_text("SelfTest/words", "one 1\ntwo 22\nthree 3\n");
}

TEST(aFailedAssertionMustEndTheTest) {
	t_context("case %d", 7);
	ASSERT_EQ_INT(4, 2 + 3);
	printf("NOT REACHED\n");
}

TEST(differingIntsMustFail) {
	const int values[] = { 2, 5, 0 };
	ASSERT_EQ_INTS(T_INTS(2, 1, 0), values, 3);
}

TEST(differingStringsMustFail) {
	ASSERT_EQ_STR("FIGHT", "BAG");
}

TEST(aSnapCutShortMustFail) {
	t_capture_snap("cut_short");
	printf("NOT REACHED\n");
}

/* On the folder reference-bad. */
TEST(aDamagedReferenceMustFail) {
	const uint32_t square[4] = { 0xFF000000u, 0xFFFFFFFFu, 0x00000000u, 0x12345678u };
	expect_picture("SelfTest/damaged", square, 2, 2);
	expect_picture("SelfTest/no_file", square, 2, 2);
}

/* ---- must be skipped ---- */

TEST(aSkipMustSkip) {
	ASSUME(1 + 1 == 3, "nothing to test %s", "here");
	printf("NOT REACHED\n");
}

/* Run without GEN3_REFERENCE, GEN3_ROMS and GEN3_CAPTURES. */
TEST(nothingToCompareWithMustSkip) {
	ASSERT_NULL(t_rom("emerald"));
	ASSERT_NULL(t_capture_snap("folder/made_up"));
	ASSERT_NULL(t_capture_ram("made_up"));
	ASSERT_TRUE(expect_picture(GRADIENT, gradient(), FIXTURE_W, FIXTURE_H));
	ASSERT_TRUE(expect_text("SelfTest/words", FIXTURE_WORDS));
	printf("the test went on to its end\n");
}

TEST(noRomMustSkip) {
	t_need_rom("leafgreen");
	printf("NOT REACHED\n");
}

/* ---- on this machine's real files, where they are (GEN3_ROMS, GEN3_CAPTURES); skipped where they are not ---- */

TEST(theRealRomsAreTheReleasesTheyAreNamedFor) {
	unsigned found = 0;
	static const char* const releases[] = { "firered", "leafgreen", "emerald" };
	for (unsigned i = 0; i < 3; ++i) {
		const struct T_Rom* rom = t_rom(releases[i]);
		if (!rom) {
			continue;
		}
		t_context("%s", releases[i]);
		ASSERT_EQ_INT(16 * 1024 * 1024, rom->size);
		ASSERT_EQ_BYTES(rom->code, rom->bytes + 0xAC, 4); /* the cartridge header's game code */
		ASSERT_EQ_INT(rom->revision, rom->bytes[0xBC]);   /* and its version */
		++found;
	}
	ASSUME(found > 0, "no ROM here (GEN3_ROMS)");
}

TEST(theRealCapturesLoad) {
	struct T_Capture* snap = t_capture_snap("party_firered_b_slot0");
	struct T_Capture* ram = t_capture_ram("lvup_firered_pg1");
	ASSUME(snap && ram, "captures not here (GEN3_CAPTURES)");
	/* a party menu: colours in palette RAM; a harness dump: none */
	unsigned colours = 0, none = 0;
	for (size_t i = 0; i < GEN3_PALETTE_SIZE; ++i) {
		colours += snap->mem.palette[i] != 0;
		none += ram->mem.palette[i] != 0;
	}
	ASSERT_TRUE(colours > 0);
	ASSERT_EQ_INT(0, none);
}
