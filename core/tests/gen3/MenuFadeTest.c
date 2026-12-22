/* MenuFadeTest.c: app/src/test/java/com/khumam/gbaduo/gen3/MenuFadeTest.kt translated (step E, which brought
 * MenuFade.of for PartyScreen). */
#include "t.h"

#include "MenuFade.h"
#include "Snapshot.h"

#include <stdio.h>
#include <string.h>

/**
 * The game's fade (gPaletteFade, or palette RAM left black), against harness snapshots of the party menu's way
 * in and out (gba-duo-research partyui/snap.py; GEN3_CAPTURES).
 */

/* level(name, fade): Int?: -1 for null */
static int32_t level(const char* name, int64_t fade) {
	struct T_Capture* c = t_capture_snap("%s", name);
	if (!c) {
		return -1;
	}
	return MenuFade_of(&c->mem, fade, false).level;
}

static void putInt(uint8_t* b, int32_t at, uint32_t v) {
	b[at] = (uint8_t) v;
	b[at + 1] = (uint8_t) (v >> 8);
	b[at + 2] = (uint8_t) (v >> 16);
	b[at + 3] = (uint8_t) (v >> 24);
}

/** gPaletteFade's three words in a snapshot; palette RAM all [color].
 * C: color and all have no default (the Kotlin's: 0x1234, false). */
static struct MenuFade snap(int32_t selected, int64_t word4, int32_t word8, int32_t color, bool all) {
	struct T_Capture* c = t_capture_blank();
	int32_t at = Snapshot_ramOffset(0x02037AB8LL);
	putInt(c->bytes, at, (uint32_t) selected);
	putInt(c->bytes, at + 4, (uint32_t) word4); /* word4.toInt() */
	putInt(c->bytes, at + 8, (uint32_t) word8);
	for (int32_t i = 0; i < Snapshot_PALETTE_SIZE / 2; ++i) {
		c->bytes[Snapshot_OFF_PALETTE + i * 2] = (uint8_t) color;
		c->bytes[Snapshot_OFF_PALETTE + i * 2 + 1] = (uint8_t) (color >> 8);
	}
	return MenuFade_of(&c->mem, 0x02037AB8LL, all);
}

#define ASSERT_FADE(level_, white_, actual) \
	do { \
		struct MenuFade expected_ = { (level_), (white_) }; \
		struct MenuFade actual_ = (actual); \
		t_context("expected MenuFade(%d, %d), was MenuFade(%d, %d)", (int) expected_.level, expected_.white, \
		          (int) actual_.level, actual_.white); \
		ASSERT_TRUE(MenuFade_equals(&expected_, &actual_)); \
		t_context(NULL); \
	} while (0)

TEST(fadesAsTheGameRunsThem) {
	ASSERT_FADE(8, false, snap(-1, 0x80000000LL | (8LL << 6), 0, 0x1234, false)); // a normal fade of every palette
	ASSERT_FADE(0, false, snap(0xFF00, 0x80000000LL | (8LL << 6), 0, 0x1234, true)); // some palettes: not in a battle
	ASSERT_FADE(16, false, snap(0, 0x80000000LL | (16LL << 6), 0, 0x1234, false)); // its last frames, field cleared
	ASSERT_FADE(0, false, snap(0, 0xFFFF0000LL | (16LL << 6), 0, 0x1234, true)); // in a battle: a move's white BG
	ASSERT_FADE(0, false, snap(0, 0x7FFF0000LL | (16LL << 6), 0, 0x1234, false)); // finished, a white y left behind
	ASSERT_FADE(16, false, snap(0, 0, 0, 0, false)); // reset, palette RAM black
	// FR's battle end: a fast fade out to black (kind 3), y 29 of 31 left, the colour field stale white.
	ASSERT_FADE(1, false, snap(0, 0xFFFF0000LL | (29LL << 6), 0x143, 0x1234, false));
	ASSERT_FADE(15, false, snap(0, 0xFFFF0000LL | (1LL << 6), 0x143, 0x1234, false));
	ASSERT_FADE(15, true, snap(0, 0x80000000LL | (29LL << 6), 0x100, 0x1234, false)); // in from white
}

TEST(rubyAndSapphiresHardwareFade) {
	// BeginHardwarePaletteFade(0xFF, 0, 16, 0, 1) (the summary screen fading in, the battle's way back from a menu):
	// mode 2 in the u32 at +8, BLDCNT 0xFF (darken) at +0, y the BLDY level counting down; palette RAM as it is.
	ASSERT_FADE(16, false, snap(0xFF, 0x80000000LL | (16LL << 6), 0x200, 0x1234, true));
	ASSERT_FADE(9, false, snap(0xFF, 0x80000000LL | (9LL << 6), 0x200, 0x1234, true));
	ASSERT_FADE(0, false, snap(0xFF, 0x80000000LL, 0x200, 0x1234, true)); // done: clear
	ASSERT_FADE(5, true, snap(0xBF, 0x80000000LL | (5LL << 6), 0x200, 0x1234, true)); // BLDCNT brighten: white
	ASSERT_FADE(0, false, snap(0xFF, 9LL << 6, 0x200, 0x1234, true)); // no longer active: the fields left as they were
}

static int32_t ones(void* context, int32_t i) {
	(void) context;
	(void) i;
	return 1;
}

static int32_t seventh(void* context, int32_t i) {
	(void) context;
	return i == 7 ? 0x1234 : 0;
}

static int32_t zeros(void* context, int32_t i) {
	(void) context;
	(void) i;
	return 0;
}

TEST(fromTheFadeAndPalette) {
	ASSERT_FADE(8, false, MenuFade_ofFade(0x80008200LL, ones, NULL)); // y 8 toward black, fading
	ASSERT_FADE(16, false, MenuFade_ofFade(0x00008400LL, ones, NULL)); // left black
	ASSERT_FADE(4, true, MenuFade_ofFade(0xFFFF0100LL, ones, NULL));
	ASSERT_FADE(0, false, MenuFade_ofFade(0LL, seventh, NULL));
	ASSERT_FADE(16, false, MenuFade_ofFade(0LL, zeros, NULL)); // reset, palette RAM black: a setup
}

TEST(partyMenuSnapshots) {
	const int64_t fr = 0x02037AB8LL;
	const int64_t em = 0x02037FD4LL;
	ASSUME(level("party_firered_b_slot0", fr) != -1, "captures not here");
	const char* const names[] = { "b_slot0", "b_slot3", "b_cancel", "o_slot1" };
	for (int k = 0; k < 4; ++k) {
		const char* n = names[k];
		t_context("firered %s", n);
		ASSERT_EQ_INT(0, level(t_format("party_firered_%s", n), fr));
		t_context("emerald %s", n);
		ASSERT_EQ_INT(0, level(t_format("party_emerald_%s", n), em));
	}
	t_context(NULL);
	// The setup: palette RAM black while the game's fade is reset.
	ASSERT_EQ_INT(16, level("party_firered_b_open02", fr));
	ASSERT_EQ_INT(16, level("party_emerald_b_open02", em));
	// Each step of the way in from the battle and out with B, as the game's own frame shows it.
	const char* const seqs[] = { "fin", "fout" };
	for (int k = 0; k < 2; ++k) {
		printf("%s [", seqs[k]);
		bool first = true;
		for (int32_t f = 0; f < 80; f += 2) {
			int32_t l = level(t_format("party_firered_%s%02d", seqs[k], (int) f), fr);
			if (l < 0) {
				continue;
			}
			printf("%s%d:%d", first ? "" : ", ", (int) f, (int) l);
			first = false;
		}
		printf("]\n");
	}
}
