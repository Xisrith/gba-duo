/* PartyScreenRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/party/PartyScreenRomTest.kt translated.
 *
 * Not translated (tests/README.md): the comparisons with the game's own frames (frame(), Png.read of the .png captures:
 * check's mismatches / writeDiff and its assertTrue(bad == 0) on the steady frames) and the mockup pictures (writeMock,
 * writeMockTo, PARTY_MOCKS and PLACEHOLDER_MOCKS, the class Png). Every Reference line is compared always. promptsFit
 * reads the builder's private art by reflection in the Kotlin; here the field directly. */
#include "t.h"

#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "party/PartyArt.h"
#include "party/PartyRelease.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * The party menu rebuilt from the game's ROM and RAM against the game's own frames, from snapshots taken in a headless
 * mGBA with the 6-member research states (gba-duo-research partyui/snap.py: party_<game>_<name>.snap in the snapshot
 * slot layout, party_<game>_<name>.png the game's frame). Needs the ROMs and the captures (GEN3_ROMS, GEN3_CAPTURES);
 * with PARTY_MOCKS set, writes each rebuilt screen there as the bottom screen shows it (1280x960, scale 6).
 */

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT

/* private class Setup(val reader, val builder, val art) */
struct Setup {
	struct PartyReader reader;
	struct PartyScreenBuilder builder;
	struct PartyArt* art;
};

/* setup(file, code, revision): C: by the ROM's release (t_rom's tag, the Kotlin's file); NULL for null. Made once a
 * release for the whole run (the Kotlin makes one a test: a build draws every pixel it shows, the background cache
 * aside, which holds the same pixels whatever was built before). */
static struct Setup* setup(const char* release, const char* code, int32_t revision) {
	static const char* const tags[] = { "firered", "leafgreen", "emerald" };
	static struct Setup setups[3];
	static bool made[3];
	static struct Gen3Mem roms[3]; /* the ROM the art keeps reading (the Kotlin's rom lambda) */
	int i = 0;
	while (i < 3 && strcmp(tags[i], release) != 0) {
		++i;
	}
	if (i == 3) {
		return NULL;
	}
	if (made[i]) {
		return &setups[i];
	}
	const struct T_Rom* bytes = t_rom(release);
	if (!bytes) {
		return NULL;
	}
	const struct Gen3Game* game = Gen3Game_detect(code, revision);
	if (!game) {
		return NULL;
	}
	/* The Kotlin's read8 reads the ROM, 0 elsewhere: RAM that stays zero (gen3_read8 reads it). */
	static uint8_t zeroIwram[GEN3_IWRAM_SIZE];
	static uint8_t zeroEwram[GEN3_EWRAM_SIZE];
	memset(&roms[i], 0, sizeof(roms[i]));
	roms[i].iwram = zeroIwram;
	roms[i].ewram = zeroEwram;
	roms[i].rom = bytes->bytes;
	roms[i].romSize = bytes->size;
	struct Gen3Battle* battle = Gen3Battle_load(game, &roms[i], &roms[i]); /* kept for the run: the art draws its assets */
	ASSERT_NOT_NULL(battle);
	const struct PartyRelease* r = PartyRelease_of(game->name);
	if (!r) {
		return NULL;
	}
	const struct Gen3UiAddresses* ui = game->ui;
	if (!ui) {
		return NULL;
	}
	if (!battle->assets) {
		return NULL;
	}
	struct PartyArt* art = PartyArt_load(r, ui, battle->assets, &roms[i]);
	t_context("%s: party art", game->name);
	ASSERT_NOT_NULL(art);
	t_context(NULL);
	struct Setup* s = &setups[i];
	PartyReader_init(&s->reader, r, art, game, ui->saveBlock2Ptr);
	ASSERT_TRUE(PartyScreenBuilder_init(&s->builder, art));
	s->art = art;
	made[i] = true;
	return s;
}

static struct T_Capture* snapshot(const char* name) {
	struct T_Capture* c = t_capture_snap("%s", name);
	return c;
}

/* frame(name), writeMock, writeMockTo, mismatches, writeDiff, diff: the comparisons with the game's frames and the
 * mockups, not translated. */

/** What a snapshot should read as: its mode, the cursor, and whether it is a steady frame to compare pixels on.
 * C: cursor -1 for null; inMenu's default was true. */
struct Expect {
	enum PartyMode mode;
	int32_t cursor;
	bool compare;
	bool inMenu;
};

/* private val expected = linkedMapOf(..): in its order */
static const struct {
	const char* name;
	struct Expect e;
} expected[] = {
	// From the battle's POKéMON command: the setup (black), the menu, the cursor on every slot and CANCEL, closing.
	{ "b_open02", { PartyMode_SHOW, 0, false, true } },
	{ "b_open22", { PartyMode_SHOW, 0, false, true } },
	{ "b_slot0", { PartyMode_SHOW, 0, true, true } },
	{ "b_slot1", { PartyMode_SHOW, 1, true, true } },
	{ "b_slot2", { PartyMode_SHOW, 2, true, true } },
	{ "b_slot3", { PartyMode_SHOW, 3, true, true } },
	{ "b_slot4", { PartyMode_SHOW, 4, true, true } },
	{ "b_slot5", { PartyMode_SHOW, 5, true, true } },
	{ "b_cancel", { PartyMode_SHOW, 7, true, true } },
	{ "b_select", { PartyMode_POPUP, -1, false, true } }, // the action list: the game's popup over the menu
	{ "b_close1", { PartyMode_KEEP, -1, false, true } },
	{ "b_close6", { PartyMode_KEEP, -1, false, true } },
	// From the start menu: choosing, the action list, SWITCH's "Move to where?", back.
	{ "o_slot0", { PartyMode_SHOW, 0, true, true } },
	{ "o_slot1", { PartyMode_SHOW, 1, true, true } },
	{ "o_select", { PartyMode_POPUP, -1, false, true } },
	{ "o_switch1", { PartyMode_SHOW, 1, true, true } },
	{ "o_switch2", { PartyMode_SHOW, 2, true, true } },
	{ "o_back", { PartyMode_SHOW, -1, false, true } },
	{ "o_slot0b", { PartyMode_SHOW, 1, true, true } }, // B kept the cursor on slot 2; Up
	// One Pokémon (the research state as it is): "Choose a POKéMON or CANCEL." (wider in FR), five empty slots.
	{ "one_slot0", { PartyMode_SHOW, 0, true, true } },
	{ "one_cancel", { PartyMode_SHOW, 7, true, true } },
};
#define EXPECTED (sizeof(expected) / sizeof(expected[0]))

/* check(prefix, s, atLeast = 10): C: atLeast given by every caller; prefix is "party_<release>". */
static void check(const char* prefix, struct Setup* s, int atLeast) {
	int checked = 0;
	const char* release = prefix + strlen("party_"); /* prefix.removePrefix("party_") */
	for (size_t k = 0; k < EXPECTED; ++k) {
		const char* name = expected[k].name;
		const struct Expect* e = &expected[k].e;
		struct T_Capture* snap = snapshot(t_format("%s_%s", prefix, name));
		if (!snap) {
			continue;
		}
		checked++;
		t_context("%s %s", prefix, name);
		ASSERT_EQ_STR(PartyMode_name(e->mode), PartyMode_name(PartyReader_mode(&s->reader, &snap->mem)));
		t_context("%s %s in the menu", prefix, name);
		ASSERT_EQ_INT(e->inMenu, PartyReader_inMenu(&s->reader, &snap->mem));
		t_context(NULL);
		if (e->mode != PartyMode_SHOW) {
			continue;
		}
		struct PartyView* view = t_alloc(sizeof(*view));
		ASSERT_TRUE(PartyReader_read(&s->reader, &snap->mem, false, false, view)); /* read(snap)!! */
		if (e->cursor >= 0) {
			t_context("%s %s cursor", prefix, name);
			ASSERT_EQ_INT(e->cursor, view->cursor);
			t_context(NULL);
		}
		uint32_t* px = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t)); /* .copyOf() */
		memcpy(px, PartyScreenBuilder_build(&s->builder, view), WIDTH * HEIGHT * sizeof(uint32_t));
		expect_picture(t_format("PartyScreenRomTest/check/%s/%s", release, name), px, WIDTH, HEIGHT);
		/* writeMock; and on the steady frames (e.compare) the pixels against the game's frame: not translated */
	}
	t_context("%s: snapshots", prefix);
	ASSERT_TRUE(checked >= atLeast);
	t_context(NULL);
}

TEST(fireRed) {
	struct Setup* s = setup("firered", "BPRE", 1);
	ASSUME(s != NULL && snapshot("party_firered_b_slot0") != NULL, "ROMs or captures not here");
	check("party_firered", s, 10);
}

// LeafGreen: harness only (the device holds the player's own LeafGreen save and is never used for it).
TEST(leafGreen) {
	struct Setup* s = setup("leafgreen", "BPGE", 1);
	ASSUME(s != NULL && snapshot("party_leafgreen_b_slot0") != NULL, "ROMs or captures not here");
	check("party_leafgreen", s, 7);
}

TEST(emerald) {
	struct Setup* s = setup("emerald", "BPEE", 0);
	ASSUME(s != NULL && snapshot("party_emerald_b_slot0") != NULL, "ROMs or captures not here");
	check("party_emerald", s, 10);
}

/** The messages the menu shows while choosing one Pokémon (PARTY_MSG_CHOOSE_MON, _OR_CANCEL, MOVE_TO_WHERE .. GIVE_TO_WHICH_MON, CHOOSE_MON_2) fit the narrower box. */
static void promptsFit(struct Setup* s, const char* name) {
	if (!s) {
		return; /* s?.builder?.let { .. } ?: return */
	}
	const struct PartyArt* art = s->builder.art; /* the builder's private art (by reflection in the Kotlin) */
	const int32_t ids[] = { 0, 1, 3, 4, 5, 6, 15 };
	for (int k = 0; k < 7; ++k) {
		int32_t id = ids[k];
		struct ByteArray text = art->actionStrings[id];
		int32_t w = 0; /* text.sumOf { art.normalFont.width(it) + art.normalSpacing } */
		for (int32_t i = 0; i < text.size; ++i) {
			w += Gen3Font_width(art->normalFont, text.data[i]) + art->normalSpacing;
		}
		printf("%s message %d: %d px\n", name, (int) id, (int) w);
		t_context("%s message %d is %d px", name, (int) id, (int) w);
		ASSERT_TRUE(w <= PartyScreenBuilder_MESSAGE_MAX_WIDTH);
		t_context(NULL);
	}
}

TEST(promptsFitFireRed) {
	promptsFit(setup("firered", "BPRE", 1), "FireRed");
}

TEST(promptsFitEmerald) {
	promptsFit(setup("emerald", "BPEE", 0), "Emerald");
}

/** OVERWORLD PARTY: the idle party from overworld snapshots with 1, 3 and 6 members; mocks in PARTY_MOCKS/overworld. */
static void idle(const char* prefix, struct Setup* s) {
	int n = 0;
	const char* release = prefix + strlen("party_");
	const int32_t ks[] = { 1, 3, 6 };
	for (int j = 0; j < 3; ++j) {
		int32_t k = ks[j];
		struct T_Capture* snap = snapshot(t_format("%s_ow%d", prefix, (int) k));
		if (!snap) {
			continue;
		}
		n++;
		t_context("%s ow%d idle", prefix, (int) k);
		ASSERT_TRUE(PartyReader_idle(&s->reader, &snap->mem));
		struct PartyView* view = t_alloc(sizeof(*view));
		t_context(NULL);
		ASSERT_TRUE(PartyReader_readIdle(&s->reader, &snap->mem, false, view)); /* readIdle(snap)!! */
		int32_t members = 0; /* view.slots.count { !it.empty } */
		bool noSelection = true; /* none { palFlags and PAL_SELECTED != 0 } && all { (ball?.frame ?: 0) == 0 } */
		bool ballsClosed = true;
		for (int32_t i = 0; i < 6; ++i) {
			const struct SlotView* it = &view->slots[i];
			if (!it->empty) {
				members++;
			}
			if ((it->palFlags & PartyReader_PAL_SELECTED) != 0) {
				noSelection = false;
			}
			if ((it->hasBall ? it->ball.frame : 0) != 0) {
				ballsClosed = false;
			}
		}
		t_context("%s ow%d members", prefix, (int) k);
		ASSERT_EQ_INT(k, members);
		t_context("%s ow%d: no selection", prefix, (int) k);
		ASSERT_TRUE(noSelection && ballsClosed);
		t_context("%s ow%d: no message", prefix, (int) k);
		ASSERT_TRUE(view->idle && view->promptSize == 0);
		t_context(NULL);
		uint32_t* px = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t)); /* .copyOf() */
		memcpy(px, PartyScreenBuilder_build(&s->builder, view), WIDTH * HEIGHT * sizeof(uint32_t));
		// The empty CANCEL pill is erased with the panel stripes from 64 pixels left of it.
		for (int32_t y = 136; y < 160; ++y) {
			for (int32_t x = 149; x < WIDTH; ++x) {
				if (px[y * WIDTH + x] != px[y * WIDTH + x - 64]) {
					t_context("%s ow%d cancel pill stripe at (%d, %d)", prefix, (int) k, (int) x, (int) y);
					ASSERT_EQ_HEX(px[y * WIDTH + x - 64], px[y * WIDTH + x]);
				}
			}
		}
		expect_picture(t_format("PartyScreenRomTest/idle/%s/ow%d", release, (int) k), px, WIDTH, HEIGHT);
		/* writeMock("overworld/..", ..): not translated */
	}
	t_context("%s: overworld snapshots", prefix);
	ASSERT_TRUE(n == 3);
	t_context(NULL);
}

/**
 * Boot, intro, title, CONTINUE, the field, a soft reset (gba-duo-research partyui/bootsnap.py): the game counts as
 * loaded from the field until the copyright screen of the reset, though FR / LG hold the save's party from boot.
 */
static void stages(const char* prefix, struct Setup* s) {
	struct GameLoaded loaded;
	GameLoaded_init(&loaded);
	static const struct {
		const char* first;
		bool second;
	} expect[] = { { "boot_copyright", false }, { "boot_intro", false }, { "boot_title", false }, { "boot_menu", false },
		           { "boot_field", true }, { "reset_copyright", false }, { "reset_intro", false } };
	const int size = (int) (sizeof(expect) / sizeof(expect[0]));
	int n = 0;
	for (int k = 0; k < size; ++k) {
		struct T_Capture* snap = snapshot(t_format("%s_%s", prefix, expect[k].first));
		if (!snap) {
			continue;
		}
		n++;
		GameLoaded_step(&loaded, PartyReader_stage(&s->reader, &snap->mem));
		t_context("%s %s loaded", prefix, expect[k].first);
		ASSERT_EQ_INT(expect[k].second, loaded.loaded);
		t_context(NULL);
	}
	t_context("%s boot snapshots", prefix);
	ASSERT_EQ_INT(size, n);
	t_context(NULL);
}

static int32_t absInt(int32_t v) {
	return v < 0 ? -v : v;
}

/** The placeholder options for the user (PLACEHOLDER_MOCKS): A the background, B with the Poké Ball, C one colour.
 * C: art is not needed (only the mockups, not translated, take it). */
static void placeholders(const char* prefix, struct Setup* s) {
	const int32_t w = WIDTH;
	const int32_t h = HEIGHT;
	uint32_t* plain = t_alloc((size_t) (w * h) * sizeof(uint32_t)); /* .copyOf() */
	memcpy(plain, PartyScreenBuilder_placeholder(&s->builder, false), (size_t) (w * h) * sizeof(uint32_t));
	uint32_t* withBall = t_alloc((size_t) (w * h) * sizeof(uint32_t));
	memcpy(withBall, PartyScreenBuilder_placeholder(&s->builder, true), (size_t) (w * h) * sizeof(uint32_t));
	expect_picture(t_format("PartyScreenRomTest/placeholders/%s/plain", prefix), plain, w, h);
	expect_picture(t_format("PartyScreenRomTest/placeholders/%s/with_ball", prefix), withBall, w, h);
	// The framed panel: every row the same read left to right as right to left (the left edge mirrored, the
	// stripes even).
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w / 2; ++x) {
			if (plain[y * w + x] != plain[y * w + w - 1 - x]) {
				t_context("%s placeholder mirrored at (%d, %d)", prefix, (int) x, (int) y);
				ASSERT_EQ_HEX(plain[y * w + x], plain[y * w + w - 1 - x]);
			}
		}
	}
	// The ball's pixels centred in the panel (the part that differs from the plain background) to a pixel.
	uint32_t surround = plain[(h / 2) * w];
	int32_t left = -1; /* (0 until w).first { .. }: throws when none */
	for (int32_t it = 0; it < w && left < 0; ++it) {
		if (plain[(h / 2) * w + it] != surround) {
			left = it;
		}
	}
	int32_t top = -1;
	for (int32_t it = 0; it < h && top < 0; ++it) {
		if (plain[it * w + w / 2] != surround) {
			top = it;
		}
	}
	int32_t bottom = -1;
	for (int32_t it = h - 1; it >= 0 && bottom < 0; --it) {
		if (plain[it * w + w / 2] != surround) {
			bottom = it;
		}
	}
	ASSERT_TRUE(left >= 0 && top >= 0 && bottom >= 0);
	/* val ball = (0 until w * h).filter { plain[it] != withBall[it] }: its bounds (minOf / maxOf throw on none) */
	int32_t bx0 = w, bx1 = -1, by0 = h, by1 = -1;
	for (int32_t it = 0; it < w * h; ++it) {
		if (plain[it] != withBall[it]) {
			bx0 = it % w < bx0 ? it % w : bx0;
			bx1 = it % w > bx1 ? it % w : bx1;
			by0 = it / w < by0 ? it / w : by0;
			by1 = it / w > by1 ? it / w : by1;
		}
	}
	ASSERT_TRUE(bx1 >= 0);
	t_context("%s ball centred across: %d vs %d", prefix, (int) (bx0 - left), (int) (w - 1 - left - bx1));
	ASSERT_TRUE(absInt((bx0 - left) - (w - 1 - left - bx1)) <= 1);
	t_context("%s ball centred down: %d vs %d", prefix, (int) (by0 - top), (int) (bottom - by1));
	ASSERT_TRUE(absInt((by0 - top) - (bottom - by1)) <= 1);
	t_context(NULL);
	/* PLACEHOLDER_MOCKS (A, B and C written as mockups): not translated */
}

TEST(stagesAndPlaceholderFireRed) {
	struct Setup* s = setup("firered", "BPRE", 1);
	ASSUME(s != NULL && snapshot("party_firered_boot_field") != NULL, "ROMs or captures not here");
	stages("party_firered", s);
	placeholders("firered", s);
}

TEST(stagesAndPlaceholderEmerald) {
	struct Setup* s = setup("emerald", "BPEE", 0);
	ASSUME(s != NULL && snapshot("party_emerald_boot_field") != NULL, "ROMs or captures not here");
	stages("party_emerald", s);
	placeholders("emerald", s);
}

TEST(stagesLeafGreen) {
	struct Setup* s = setup("leafgreen", "BPGE", 1);
	ASSUME(s != NULL && snapshot("party_leafgreen_boot_field") != NULL, "ROMs or captures not here");
	stages("party_leafgreen", s);
}

TEST(idleFireRed) {
	struct Setup* s = setup("firered", "BPRE", 1);
	ASSUME(s != NULL && snapshot("party_firered_ow1") != NULL, "ROMs or captures not here");
	idle("party_firered", s);
}

TEST(idleEmerald) {
	struct Setup* s = setup("emerald", "BPEE", 0);
	ASSUME(s != NULL && snapshot("party_emerald_ow1") != NULL, "ROMs or captures not here");
	idle("party_emerald", s);
}

TEST(idleLeafGreen) {
	struct Setup* s = setup("leafgreen", "BPGE", 1);
	ASSUME(s != NULL && snapshot("party_leafgreen_ow1") != NULL, "ROMs or captures not here");
	idle("party_leafgreen", s);
}

TEST(hpBarMatchesTheGame) {
	ASSERT_EQ_INT(4, PartyScreenBuilder_hpBarLevel(20, 20));
	ASSERT_EQ_INT(2, PartyScreenBuilder_hpBarLevel(15, 33));
	ASSERT_EQ_INT(1, PartyScreenBuilder_hpBarLevel(4, 41));
	ASSERT_EQ_INT(0, PartyScreenBuilder_hpBarLevel(0, 96));
	ASSERT_EQ_INT(1, PartyScreenBuilder_scaledFraction(1, 300, 24));
	ASSERT_EQ_INT(24, PartyScreenBuilder_scaledFraction(297, 297, 24));
}

static void checkIdleAnimation(const char* prefix, struct Setup* s, bool expectEgg) {
	struct T_Capture* snap = snapshot(t_format("%s_ow6", prefix));
	ASSUME(snap != NULL, "captures not here");
	static const uint64_t frames[] = { 0, 7, 8, 15, 16, 23, 24, 31, 32, 47, 48, 63, 64 };
	const size_t nFrames = sizeof(frames) / sizeof(frames[0]);
	uint64_t savedFrame = snap->mem.frame;
	bool sawGreen = false, sawYellow = false, sawRed = false, sawFainted = false, sawEgg = false;
	struct PartyView* view = t_alloc(sizeof(*view));
	for (size_t f = 0; f < nFrames; ++f) {
		snap->mem.frame = frames[f];
		ASSERT_TRUE(PartyReader_readIdle(&s->reader, &snap->mem, false, view));
		for (int32_t i = 0; i < 6; ++i) {
			const struct SlotView* slot = &view->slots[i];
			if (slot->empty) {
				continue;
			}
			int32_t want = 0;
			if (slot->egg) {
				sawEgg = true;
				want = 0;
			} else if (slot->hp == 0) {
				sawFainted = true;
				want = 0;
			} else {
				int32_t level = PartyScreenBuilder_hpBarLevel(slot->hp, slot->maxHp);
				if (level >= 3) {
					sawGreen = true;
					want = (int32_t) ((frames[f] >> 3) & 1u);
				} else if (level == 2) {
					sawYellow = true;
					want = (int32_t) ((frames[f] >> 4) & 1u);
				} else {
					sawRed = true;
					want = (int32_t) ((frames[f] >> 5) & 1u);
				}
			}
			t_context("%s slot %d frame %llu", prefix, (int) i, (unsigned long long) frames[f]);
			ASSERT_EQ_INT(want, slot->icon.frame);
		}
	}
	snap->mem.frame = savedFrame;
	t_context("%s animation coverage", prefix);
	ASSERT_TRUE(sawGreen && sawYellow && sawRed && sawFainted);
	if (expectEgg) {
		ASSERT_TRUE(sawEgg);
	}
	t_context(NULL);
}

TEST(idleIconAnimationFireRed) {
	struct Setup* s = setup("firered", "BPRE", 1);
	ASSUME(s != NULL, "ROMs not here");
	checkIdleAnimation("party_firered", s, false);
}

TEST(idleIconAnimationEmerald) {
	struct Setup* s = setup("emerald", "BPEE", 0);
	ASSUME(s != NULL, "ROMs not here");
	checkIdleAnimation("party_emerald", s, true);
}

TEST(idleIconAnimationLeafGreen) {
	struct Setup* s = setup("leafgreen", "BPGE", 1);
	ASSUME(s != NULL, "ROMs not here");
	checkIdleAnimation("party_leafgreen", s, false);
}

static void checkWide240x180(const char* prefix, struct Setup* s) {
	const int32_t w = PartyScreenBuilder_WIDE_WIDTH;
	const int32_t h = PartyScreenBuilder_WIDE_HEIGHT;
	struct PartyScreenBuilder wb;
	ASSERT_TRUE(PartyScreenBuilder_initSize(&wb, s->art, w, h));
	uint32_t* plain = t_alloc((size_t) (w * h) * sizeof(uint32_t));
	uint32_t* withBall = t_alloc((size_t) (w * h) * sizeof(uint32_t));
	memcpy(plain, PartyScreenBuilder_placeholder(&wb, false), (size_t) (w * h) * sizeof(uint32_t));
	memcpy(withBall, PartyScreenBuilder_placeholder(&wb, true), (size_t) (w * h) * sizeof(uint32_t));
	/* Placeholder is symmetric left-to-right on every row. */
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w / 2; ++x) {
			if (plain[y * w + x] != plain[y * w + w - 1 - x]) {
				t_context("%s 240x180 placeholder mirrored at (%d, %d)", prefix, (int) x, (int) y);
				ASSERT_EQ_HEX(plain[y * w + x], plain[y * w + w - 1 - x]);
			}
		}
	}
	/* Ball is centred in the 240x180 framed panel within 1px on both axes. */
	uint32_t surround = plain[(h / 2) * w];
	int32_t left = -1, top = -1, bottom = -1;
	for (int32_t x = 0; x < w && left < 0; ++x) {
		if (plain[(h / 2) * w + x] != surround) left = x;
	}
	for (int32_t y = 0; y < h && top < 0; ++y) {
		if (plain[y * w + w / 2] != surround) top = y;
	}
	for (int32_t y = h - 1; y >= 0 && bottom < 0; --y) {
		if (plain[y * w + w / 2] != surround) bottom = y;
	}
	int32_t bx0 = w, bx1 = -1, by0 = h, by1 = -1;
	for (int32_t i = 0; i < w * h; ++i) {
		if (plain[i] != withBall[i]) {
			int32_t x = i % w, y = i / w;
			if (x < bx0) bx0 = x;
			if (x > bx1) bx1 = x;
			if (y < by0) by0 = y;
			if (y > by1) by1 = y;
		}
	}
	ASSERT_TRUE(bx1 >= 0);
	ASSERT_TRUE(absInt((bx0 - left) - (w - 1 - left - bx1)) <= 1);
	ASSERT_TRUE(absInt((by0 - top) - (bottom - by1)) <= 1);

	/* Idle party HUD at 240x180: 6 slots centred vertically (y = 30..149) with clean backdrop above and below. */
	struct T_Capture* snap = snapshot(t_format("party_%s_ow6", prefix));
	ASSERT_NOT_NULL(snap);
	struct PartyView* view = t_alloc(sizeof(*view));
	ASSERT_TRUE(PartyReader_readIdle(&s->reader, &snap->mem, false, view));
	const uint32_t* idlePx = PartyScreenBuilder_build(&wb, view);
	/* Top rows (0..15) and bottom rows (164..179) show the striped backdrop, not slot boxes or cancel pill. */
	for (int32_t y = 164; y < h; ++y) {
		for (int32_t x = 176; x < w; ++x) {
			ASSERT_EQ_HEX(idlePx[y * w + x - 64], idlePx[y * w + x]);
		}
	}
	/* Full 240px width: slot 1's right edge extends past x = 220 (uncut 18-tile slot box). */
	ASSERT_NE_INT(plain[42 * w + 230], idlePx[42 * w + 230]);
	PartyScreenBuilder_free(&wb);
}

TEST(wide240x180FireRedAndEmerald) {
	struct Setup* fr = setup("firered", "BPRE", 1);
	struct Setup* em = setup("emerald", "BPEE", 0);
	ASSUME(fr != NULL && em != NULL && snapshot("party_firered_ow6") != NULL && snapshot("party_emerald_ow6") != NULL,
	       "ROMs or captures not here");
	checkWide240x180("firered", fr);
	checkWide240x180("emerald", em);
}
