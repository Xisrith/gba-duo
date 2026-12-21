/* Gen3Battle.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Battle.kt.
 *
 * C: a ByteBuffer snapshot is a const struct Gen3Mem* (the RAM reader RamView reads it at Snapshot.ramOffset, through
 * Snapshot_get); the emu thread's read8 / read32 are gen3_read8 / gen3_read32 on a const struct Gen3Mem*
 * (gen3_mem.h). */
#ifndef GEN3_BATTLE_H
#define GEN3_BATTLE_H

/**
 * What the battle needs from the player right now, as the bottom screen draws it. LEVEL_UP: the level-up stat window
 * is up (the message stays above it).
 *
 * C: before the includes, because Gen3BattleLayout.h (which Gen3Game.h includes) takes it.
 */
enum BattleMode { BattleMode_MESSAGE, BattleMode_ACTION, BattleMode_MOVES, BattleMode_LEVEL_UP, BattleMode_YES_NO };

#include "Gen3Assets.h"
#include "Gen3Game.h"
#include "Gen3Menus.h"
#include "Gen3Text.h"
#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

/* The entry's name (Kotlin's toString). */
const char* BattleMode_name(enum BattleMode mode);

/* C: Gen3Battle's MOVE_NAME_SIZE (a move name is at most 13 bytes of the game's text) and the room its decoded
 * String takes. */
#define Gen3Battle_MOVE_NAME_SIZE 13
#define BattleMove_NAME_BYTES Gen3Text_DECODE_BYTES(Gen3Battle_MOVE_NAME_SIZE, 1)

struct BattleMove {
	char name[BattleMove_NAME_BYTES];
	/** Type id (0 NORMAL .. 17 DARK). */
	int32_t type;
	int32_t pp;
	int32_t maxPp;
	int32_t power;
	/** Damage multiplier against the foe, times 4 (8 super effective, 2 not very, 0 no effect); -1 for a status move. */
	int32_t effect;
};

/* The data class's ==: every field. */
bool BattleMove_equals(const struct BattleMove* a, const struct BattleMove* b);

/* C: the room for BattleView's Strings: Gen3Battle's MESSAGE_MAX (300) and NAME_MAX (10) bytes decoded; the most
 * moves it lists (the battler's 4 slots). */
#define BattleView_MESSAGE_BYTES Gen3Text_DECODE_BYTES(300, 1)
#define BattleView_NAME_BYTES Gen3Text_DECODE_BYTES(10, 1)
#define BattleView_MOVES_MAX 4

/** One frame of the battle for the bottom screen; equal values draw the same picture. */
struct BattleView {
	enum BattleMode mode;
	char message[BattleView_MESSAGE_BYTES];
	char monName[BattleView_NAME_BYTES];
	/** 0 FIGHT, 1 BAG, 2 POKéMON, 3 RUN: the game's own 2x2 order. */
	int32_t actionCursor;
	struct BattleMove moves[BattleView_MOVES_MAX];
	int32_t movesSize;
	int32_t moveCursor;
	/** 0 YES, 1 NO: the game's battle Yes/No cursor. */
	int32_t yesNoCursor;
};

/* The data class's ==: every field (moves: the first movesSize). */
bool BattleView_equals(const struct BattleView* a, const struct BattleView* b);

struct BandState;
struct BattleBandBuilder;

/* Gen3Battle's companion constant MOVE_COUNT: the moves load reads. */
#define Gen3Battle_MOVE_COUNT 355

/**
 * Reads a battle from the game: [isBattleScene] from live memory on the emu thread (whether the top screen is cut),
 * [read] from a snapshot on the render thread (what the bottom screen draws). Move names and data are read from the
 * ROM once, in [load]. Singles only: the player's first battler and the foe across.
 *
 * C: allocated by Gen3Battle_load, freed with Gen3Battle_free (which frees assets too).
 */
struct Gen3Battle {
	const struct Gen3Game* game;
	char moveNames[Gen3Battle_MOVE_COUNT][BattleMove_NAME_BYTES];
	/** The move names as the game encodes them (for drawing them in its own font). C: the bytes, and their count. */
	uint8_t moveNameBytes[Gen3Battle_MOVE_COUNT][Gen3Battle_MOVE_NAME_SIZE];
	int32_t moveNameBytesSize[Gen3Battle_MOVE_COUNT];
	/** Per move id: power | type << 8 | base PP << 16. */
	int32_t moveData[Gen3Battle_MOVE_COUNT];
	/** The battle UI's art from the ROM; null for a release whose art isn't mapped (the live pixels then). */
	struct Gen3Assets* assets;
	/** The ROM image passed to Gen3Battle_load, for reading battle script opcodes when a snapshot omits rom. */
	const uint8_t* rom;
	size_t romSize;
};

/** A builder for the game's battle strip from [assets] (one per render thread: it reuses its buffers).
 * C: allocated (BattleBandBuilder_free), NULL for null; it keeps pointers to battle and its assets. */
struct BattleBandBuilder* Gen3Battle_newBandBuilder(const struct Gen3Battle* battle);

/** A move's type id (0 NORMAL .. 17 DARK), from the ROM's move data. */
int32_t Gen3Battle_moveType(const struct Gen3Battle* battle, int32_t id);

/**
 * Render thread: the battle's windows in [snapshot] as a [BandState] (everything the bottom screen's picture depends
 * on), or null outside the battle scene or without [Gen3Game.ui].
 * C: false for null, else true and the state in out.
 */
bool Gen3Battle_bandState(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, struct BandState* out);

/**
 * Emu thread, live memory: the level-up stat window is coming or up (the battle script from "X grew to LV. n!" to
 * the end of drawlvlupbox), so the top screen holds its picture: the window and its banner never show there.
 * The message prints and waits for A first, so the hold is on well before the window's first frame.
 * C: read32 is gen3_read32 on mem.
 */
bool Gen3Battle_levelUpPopup(const struct Gen3Battle* battle, const struct Gen3Mem* mem);

/**
 * Emu thread, live memory: an in-battle Yes/No prompt is coming or up (switch Pokémon, use next Pokémon, learn/stop
 * learning move, caught Pokémon nickname, or Emerald's CONTROLLER_YESNOBOX), so the top screen holds its picture and
 * B_WIN_YESNO never shows there.
 */
bool Gen3Battle_yesNoPopup(const struct Gen3Battle* battle, const struct Gen3Mem* mem);

/** Emu thread, live memory: the battle scene is running (not its Bag or party screens).
 * C: read8 / read32 are gen3_read8 / gen3_read32 on mem. */
bool Gen3Battle_isBattleScene(const struct Gen3Battle* battle, const struct Gen3Mem* mem);

/** Emu thread, live memory: widened title screen / Main Menu mode (TitleTop_NONE when on any other screen). */
int32_t Gen3Battle_titleTopMode(const struct Gen3Battle* battle, const struct Gen3Mem* mem);

/** Emu thread, live memory: one loop of [mirror] for the game's full-screen menus (nothing without [Gen3Game.menus]).
 * C: read8 / read32 are gen3_read8 / gen3_read32 on mem. */
void Gen3Battle_stepMenus(const struct Gen3Battle* battle, struct MenuMirror* mirror, const struct Gen3Mem* mem);

/** Whether the FR / LG L/R Help System is currently active (false for releases without one). */
bool Gen3Battle_helpActive(const struct Gen3Battle* battle, const struct Gen3Mem* mem);

/** Render thread: the padding colour's palette RAM index for the mirrored screen in [snapshot], or -1 on another. */
int32_t Gen3Battle_mirrorPadding(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot);

/**
 * Render thread: the battle in [snapshot] is on its way into or out of the Bag or the party screen (the battle
 * controller on CONTROLLER_OPENBAG or CONTROLLER_CHOOSEPOKEMON while the screen fades): no message prints meanwhile.
 */
bool Gen3Battle_inMenuTransition(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot);

/** Render thread: which of its screens the battle in [snapshot] is on, or null outside the battle scene. Cheap.
 * C: false for null, else true and the mode in out. */
bool Gen3Battle_mode(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, enum BattleMode* out);

/** Render thread: the battle in [snapshot] (a Gen3Native slot), or null outside the battle scene.
 * C: false for null, else true and the view in out. */
bool Gen3Battle_read(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, struct BattleView* out);

/* ---- companion object ---- */

/**
 * Emu thread, once the ROM is loaded: the move names and data for [game] from [read8] (bus reads), and the
 * battle UI's art through [rom] (bus address, length) when the release has it mapped.
 *
 * C: read8 is gen3_read8 on the memory read8 points at; rom is gen3_rom_bytes on its memory, NULL for null (rom's
 * default). game must outlive the result. Allocated (Gen3Battle_free); NULL only when memory runs out.
 */
struct Gen3Battle* Gen3Battle_load(const struct Gen3Game* game, const struct Gen3Mem* read8, const struct Gen3Mem* rom);

void Gen3Battle_free(struct Gen3Battle* battle);

/** The Gen III type chart (the game's own: no Fairy, Steel resists Ghost and Dark). */
extern const char* const TypeChart_NAMES[18];

/** The damage multiplier times 4: 16 double super, 8 super, 4 neutral, 2 not very, 1 quarter, 0 none. */
int32_t TypeChart_multiplier(int32_t attack, int32_t type1, int32_t type2);

#endif
