/* Gen3Bottom.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Bottom.kt.
 *
 * C (decisions D18, D24): the Android drawing (Bitmap, Canvas, Paint, PorterDuff, Color, Rect) is gfx/Canvas.h's calls
 * in game pixels on the bottom canvas: a Bitmap is an array of the painter's, drawColor(color, PorterDuff.Mode.SRC)
 * and drawColor(opaque color) are Canvas_drawColor, drawBitmap is Canvas_drawBitmap, copied unscaled (the core never
 * scales: the frontend does, handoff rule 5), and MenuFade.paint blends the fade's overlay (Canvas_drawColorOver). The
 * snapshot is the running game's memory (Gen3Native.h); a slot's ByteBuffer is the struct Gen3Mem. What the Kotlin
 * makes on the render thread as it goes (the band builder, the band's Bitmap, the menu's copy) is made or has room here
 * at once, so a frame allocates nothing (Gen3Bottom_prepare). android.util.Log lines are left out where they stood. */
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
#include "bag/BagPanel.h"
#include "gen3_mem.h"
#include "menu/CaseScreen.h"
#include "menu/HelpScreen.h"
#include "menu/SummaryScreen.h"
#include "party/PartyScreen.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * The Gen III games' bottom screen, drawn on the bottom screen's render thread from the snapshot channel: the app's
 * main thread (which also delivers the controller's buttons to the game) does nothing per frame.
 *
 * It shows the game's own art: the battle's windows rebuilt from the ROM's frames, fonts and colours ([BattleScreen]),
 * one GBA pixel as the screen profile's bottom scale ([resize]), the top screen's own pixel size; the Bag and the
 * party; the idle party outside them. The player's normal buttons drive the real game.
 *
 * Black where it has nothing of the game to show (before the player has a Pokémon, a release whose art is not mapped).
 *
 * C: a BottomPainter (painter, its self the Gen3Bottom). Made by Gen3Bottom_init (allocated: Gen3Bottom_new), its
 * arrays inside it, the Bag's and the party's made there; Gen3Bottom_prepare makes what the first frames would make.
 * Freed by Gen3Bottom_free.
 */
struct Gen3Bottom {
	struct BottomPainter painter;
	const struct Gen3Battle* battle;

	int32_t surfaceWidth;
	int32_t surfaceHeight;
	bool redraw;
	const struct BottomTarget* target; /* lateinit */

	/* slots: the ByteBuffers of the three slots, cached: not needed (C: a slot is the struct Gen3Mem). */
	/* band: Bitmap? of Snapshot.BAND_WIDTH x bandRows (hasBand false for null). C: room for BAND_MAX_ROWS rows. */
	uint32_t band[Snapshot_BAND_WIDTH * Snapshot_BAND_MAX_ROWS];
	bool hasBand;
	int32_t bandRows;
	enum BattleMode mode; /* hasMode false for null */
	bool hasMode;
	bool clear;
	/* pixels (a Paint without filtering), src and dst (Rects): not needed (Canvas_drawBitmap copies pixel for pixel and
	 * takes the rectangles as numbers). */

	/** Bottom pixels per GBA pixel ([com.khumam.gbaduo.screens.ScreenProfile.bottomScale]).
	 * C: 1 (the core never scales). */
	int32_t scale;

	// ---- Full-screen menus rebuilt as native 213x160 bottom screens --------------------------------------------

	bool mirroring;
	/** The top holds its picture (a menu opening or closing): the bottom is never cleared meanwhile. */
	bool holding;
	bool mirrorShown;
	bool helpShown;
	bool afterMirror;
	struct PartyScreen party; // PARTY v1
	struct BagPanel bagPanel; // BAG v1
	struct HelpScreen helpScreen;
	struct CaseScreen caseScreen;
	struct SummaryScreen summaryScreen;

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
	/** The whole battle picture in GBA pixels, drawn at the bottom scale. */
	uint32_t screenBitmap[Gen3BattleLayout_WIDTH * Gen3BattleLayout_HEIGHT];
	uint32_t stateBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	/** The command screen's band as the game last showed it: the dimmed commands, the level-up stats' frame. */
	uint32_t commandsBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];

	/** The game's fade the bottom screen was last drawn with (MENU FADE). */
	struct MenuFade fadeShown;
	int32_t darkGap;
	/** Overworld-to-battle transition fade and themed procedural wipe state. */
	struct BattleTransition battleTransition;

	// ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

	uint32_t liveBand[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	/** The band as it last showed the command menu this battle: the dimmed menu while the battle talks.
	 * C: room for it (hasMenuCopy false for null). */
	uint32_t menuCopy[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	bool hasMenuCopy;

	/* C: the storage of what the Kotlin makes as it goes: the BattleScreen screenFor makes, and the builder Gen3Bottom_prepare
	 * makes for renderFromAssets to take (the Kotlin's battle.newBandBuilder() there). */
	struct BattleScreen screenStorage;
	struct BattleBandBuilder* preparedBuilder;
};

/* The constructor, Gen3Bottom(battle), on storage the caller allocated (Gen3Bottom_new): the Kotlin's initial values,
 * the PartyScreen and the BagPanel made (they allocate). rom: the loaded game's memory, whose ROM the Bag's and the
 * party's art are read from (the Kotlin's Gen3Native.romBytes), the caller's while the painter is used. False when
 * memory runs out (nothing to free then). */
bool Gen3Bottom_init(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* rom);

/* C: a Gen3Bottom allocated and made (Gen3Bottom_init); NULL when memory runs out. */
struct Gen3Bottom* Gen3Bottom_new(const struct Gen3Battle* battle, const struct Gen3Mem* rom);

/* C: frees what init and prepare made, and p (from Gen3Bottom_new). NULL: nothing. */
void Gen3Bottom_free(struct Gen3Bottom* p);

/* C only: makes at once what the Kotlin makes on the first frames on the render thread (they allocate): the band
 * builder (renderFromAssets' battle.newBandBuilder()), the Bag's art (frame's bagPanel.prepare) and the party's
 * (PartyScreen.readerFor). The core calls it while the game loads; a frame then allocates nothing. */
void Gen3Bottom_prepare(struct Gen3Bottom* p);

/* C only: a new Gen3Bottom(battle) in the place of this one, on the same storage: every field at the Kotlin's initial
 * value, a new PartyScreen and a new BagPanel the same way (PartyScreen_restart, BagPanel_restart), keeping what
 * Gen3Bottom_prepare made for the same battle (a new painter makes the same again). What LateBottom makes for each
 * bottom screen opened. */
void Gen3Bottom_restart(struct Gen3Bottom* p);

void Gen3Bottom_resize(struct Gen3Bottom* p, int32_t widthPx, int32_t heightPx, int32_t scale);

/** Once a vsync: the newest snapshot, drawn when what it shows changed. */
void Gen3Bottom_frame(struct Gen3Bottom* p, const struct BottomTarget* target);

/* The private companion object (TAG, gbaColor, SCREEN_CHANGE_SNAPSHOTS, DARK_GAP_SNAPSHOTS) is in Gen3Bottom.c. */

#endif
