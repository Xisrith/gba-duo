/* Gen3Bottom.h: the Gen III games' bottom screen (Battle UI, live overworld Party HUD, and placeholder).
 *
 * Slim v1: full-screen menus (Party, Bag, Summary, Help, etc.) run natively on the top screen; the bottom screen
 * keeps whatever it was already showing (live Party HUD, Battle menu, or placeholder) dimmed by
 * [Gen3Bottom_MENU_DIM_LEVEL] / MenuFade_FULL while a native menu is open on top. */
#ifndef GEN3_BOTTOM_H
#define GEN3_BOTTOM_H

#include "BattleBand.h"
#include "BattleScreen.h"
#include "BattleTransition.h"
#include "Frontend.h"
#include "Gen3Battle.h"
#include "Gen3BattleLayout.h"
#include "MenuFade.h"
#include "Snapshot.h"
#include "gen3_mem.h"
#include "party/PartyScreen.h"

#include <stdbool.h>
#include <stdint.h>

/** Dim level (out of MenuFade_FULL = 16) laid over the bottom screen while a native menu is open on top (~44%). */
#define Gen3Bottom_MENU_DIM_LEVEL 7

struct Gen3Bottom {
	struct BottomPainter painter;
	const struct Gen3Battle* battle;

	int32_t surfaceWidth;
	int32_t surfaceHeight;
	bool redraw;
	const struct BottomTarget* target; /* lateinit */

	uint32_t band[Snapshot_BAND_WIDTH * Snapshot_BAND_MAX_ROWS];
	bool hasBand;
	int32_t bandRows;
	enum BattleMode mode; /* hasMode false for null */
	bool hasMode;
	bool clear;

	/** Bottom pixels per GBA pixel (1 in the core: it never scales). */
	int32_t scale;

	/** The top holds its picture (battle level-up / Yes-No popup). */
	bool holding;
	/** Live overworld party HUD and placeholder screen. */
	struct PartyScreen party;

	// ---- From the game's own art, preloaded (FR / LG / Emerald) ------------------------------------------------

	struct BattleBandBuilder* builder; /* NULL for null */
	const struct Gen3Battle* builderFor; /* NULL for null */
	struct BandState shown; /* hasShown false for null */
	bool hasShown;
	struct BandState candidate; /* hasCandidate false for null */
	bool hasCandidate;
	int32_t candidateCount;
	struct BandState lastCommands; /* hasLastCommands false for null */
	bool hasLastCommands;
	struct BattleScreen* screen; /* NULL for null; screenStorage */
	const struct BattleWindows* screenFor; /* NULL for null */
	/** The whole battle picture in GBA pixels, drawn at the bottom scale (213x160 or 240x180). */
	uint32_t screenBitmap[Gen3BattleLayout_MAX_WIDTH * Gen3BattleLayout_MAX_HEIGHT];
	int32_t screenWidth;
	int32_t screenHeight;
	uint32_t stateBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	/** The command screen's band as the game last showed it: the dimmed commands, the level-up stats' frame. */
	uint32_t commandsBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];

	/** The game's fade (plus any menu dim floor) the bottom screen was last drawn with. */
	struct MenuFade fadeShown;
	int32_t darkGap;
	/** Overworld-to-battle transition fade and themed procedural wipe state. */
	struct BattleTransition battleTransition;

	// ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

	uint32_t liveBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	uint32_t menuCopy[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	bool hasMenuCopy;

	struct BattleScreen screenStorage;
	struct BattleBandBuilder* preparedBuilder;
};

bool Gen3Bottom_init(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* rom);
struct Gen3Bottom* Gen3Bottom_new(const struct Gen3Battle* battle, const struct Gen3Mem* rom);
void Gen3Bottom_free(struct Gen3Bottom* p);
void Gen3Bottom_prepare(struct Gen3Bottom* p);
void Gen3Bottom_restart(struct Gen3Bottom* p);
void Gen3Bottom_resize(struct Gen3Bottom* p, int32_t widthPx, int32_t heightPx, int32_t scale);
void Gen3Bottom_frame(struct Gen3Bottom* p, const struct BottomTarget* target);

#endif
