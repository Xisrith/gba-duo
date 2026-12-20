/* Gen3LevelUpRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3LevelUpRomTest.kt translated.
 *
 * Not translated (tests/README.md): in theLevelUpWindowMatchesTheGame, the comparison of the window with the game's
 * own frame (frame(name), "pixels off the game's own window") and the GEN3_MOCKUPS picture; the window is compared
 * with the Kotlin's instead (expect_picture). */
#include "t.h"

#include "BattleBand.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "Snapshot.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * The level-up window against the games themselves: RAM dumps and frames captured in a headless mGBA while a Pokémon
 * levelled up from the research battle states (gba-duo-research/tools/trace.py; "_banner": the Pokémon holding the
 * Exp. Share was not in battle, so its banner slid in too). Needs the player's ROMs and the captures (environment:
 * GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't.
 */

struct Release {
	const char* code;
	int32_t revision;
	const char* tag; /* also the ROM's release for t_rom */
};

static const struct Release releases[] = {
	{ "BPRE", 1, "firered" },
	{ "BPGE", 1, "leafgreen" },
	{ "BPEE", 0, "emerald" },
};

/* The battle the last call made (freed by the next: a test may end at a failed assertion). */
static struct Gen3Battle* loaded;

static struct Gen3Battle* battle(const struct Release* r) {
	Gen3Battle_free(loaded);
	loaded = NULL;
	const struct T_Rom* bytes = t_rom(r->tag);
	if (!bytes) {
		return NULL;
	}
	const struct Gen3Game* game = Gen3Game_detect(r->code, r->revision);
	ASSERT_NOT_NULL(game);
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	loaded = Gen3Battle_load(game, &read->mem, &read->mem);
	return loaded;
}

/** A harness RAM dump (IWRAM then EWRAM) as a snapshot slot. */
static struct T_Capture* snapshot(const char* name) {
	return t_capture_ram("%s", name);
}

/* read32(s): C: the snapshot's struct Gen3Mem (no ROM goes with it: 0 outside RAM, as the Kotlin's ramOffset). */

/** The game's numbers for each capture: page 1 the gains, page 2 the new stats (window order). */
static const struct {
	const char* key;
	int32_t stats[6];
} expected[] = {
	{ "firered_pg1", { 2, 1, 0, 2, 2, 1 } }, { "firered_pg2", { 22, 12, 9, 14, 14, 10 } },
	{ "leafgreen_pg1", { 2, 1, 2, 2, 1, 2 } }, { "leafgreen_pg2", { 23, 12, 13, 14, 14, 13 } },
	{ "emerald_pg1", { 2, 1, 1, 1, 1, 1 } }, { "emerald_pg2", { 21, 12, 10, 14, 11, 10 } },
};

static const int32_t* expectedGet(const char* key) {
	for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
		if (strcmp(expected[i].key, key) == 0) {
			return expected[i].stats;
		}
	}
	return NULL;
}

TEST(theLevelUpWindowMatchesTheGame) {
	int checked = 0;
	for (size_t k = 0; k < sizeof(releases) / sizeof(releases[0]); ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
		ASSERT_NOT_NULL(builder);
		static const char* const banners[] = { "", "_banner" };
		for (int banner = 0; banner < 2; ++banner) {
			for (int page = 1; page <= 2; ++page) {
				const char* name = t_format("lvup_%s%s_pg%d", r->tag, banners[banner], page);
				struct T_Capture* snap = snapshot(name);
				if (!snap) {
					continue;
				}
				struct BandState state;
				ASSERT_TRUE(Gen3Battle_bandState(b, &snap->mem, &state));
				t_context("%s", name);
				ASSERT_EQ_STR(BattleMode_name(BattleMode_LEVEL_UP), BattleMode_name(state.mode));
				ASSERT_EQ_INT(page, state.levelUpPage);
				const int32_t* stats = expectedGet(t_format("%s_pg%d", r->tag, page));
				if (stats) {
					ASSERT_EQ_INTS(stats, 6, state.levelUpStats, state.levelUpStatsSize);
				}
				t_context(NULL);
				// B_WIN_LEVEL_UP_BOX sits at tiles (19, 8) on the game's screen.
				uint32_t* pixels =
					t_alloc(BattleBandBuilder_LEVEL_UP_WIDTH * BattleBandBuilder_LEVEL_UP_HEIGHT * sizeof(*pixels));
				struct BattleBandBuilder_TextBlock window = BattleBandBuilder_levelUpWindow(builder, &state, pixels);
				expect_picture(t_format("Gen3LevelUpRomTest/theLevelUpWindowMatchesTheGame/%s/%s", r->tag, name),
				               window.pixels, (unsigned) window.width, (unsigned) window.height);
				ASSERT_TRUE(Gen3Battle_levelUpPopup(b, &snap->mem));
				checked++;
			}
		}
		BattleBandBuilder_free(builder);
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(theTopHoldsFromTheLevelUpMessage) {
	int checked = 0;
	for (size_t k = 0; k < sizeof(releases) / sizeof(releases[0]); ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		static const char* const banners[] = { "", "_banner" };
		for (int banner = 0; banner < 2; ++banner) {
			struct T_Capture* snap = snapshot(t_format("lvup_%s%s_message", r->tag, banners[banner]));
			if (!snap) {
				continue;
			}
			// "X grew to LV. n!" waiting for A: the top already holds, the bottom still shows the message.
			ASSERT_TRUE(Gen3Battle_levelUpPopup(b, &snap->mem));
			enum BattleMode mode;
			ASSERT_TRUE(Gen3Battle_mode(b, &snap->mem, &mode));
			ASSERT_EQ_STR(BattleMode_name(BattleMode_MESSAGE), BattleMode_name(mode));
			checked++;
		}
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(noHoldInAnOrdinaryBattle) {
	struct Gen3Battle* b = battle(&releases[0]);
	ASSUME(b != NULL && t_capture_exists("lvup_firered_pg1.ram"), "ROM or captures not here");
	struct T_Capture* snap = snapshot("lvup_firered_pg1");
	ASSERT_NOT_NULL(snap);
	const struct Gen3Game* game = b->game;
	/* snap.putInt(Snapshot.ramOffset(scriptInstr), (drawBox + 1).toInt()) */
	uint32_t value = (uint32_t) (Gen3LevelUp_drawBox(game->levelUp) + 1);
	uint8_t* at = snap->bytes + Snapshot_ramOffset(game->levelUp->scriptInstr);
	for (int k = 0; k < 4; ++k) {
		at[k] = (uint8_t) (value >> (8 * k));
	}
	ASSERT_FALSE(Gen3Battle_levelUpPopup(b, &snap->mem));
	enum BattleMode mode;
	ASSERT_TRUE(Gen3Battle_mode(b, &snap->mem, &mode));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_MESSAGE), BattleMode_name(mode));
}
