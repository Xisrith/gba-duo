/* Gen3Game.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Game.kt. */
#ifndef GEN3_GAME_H
#define GEN3_GAME_H

#include "Gen3Assets.h"
#include "Gen3BattleLayout.h"
#include "Gen3Menus.h"

#include <stdbool.h>
#include <stdint.h>

struct BattleTop;
struct Gen3BattleTransition;
struct Gen3LevelUp;
struct Gen3LevelUpFixed;
struct OverworldTop;
struct TitleTop;

/**
 * Where the battle lives in one Gen III ROM release. RAM addresses from the pret decompilations and the GBADuo packs;
 * every value here was checked against the release's own ROM and battle save states in a headless mGBA
 * (gba-duo-research/README.md). A release not listed gets no Gen III frontend (a black bottom screen then).
 *
 * C: the values the Kotlin shares between releases (windows, ui, menus, levelUp, battleTop) are pointers to constant
 * tables; NULL is the Kotlin's null.
 */
struct Gen3Game {
	const char* name;
	/** gMain: callback2 at +4, the inBattle flag (bit 1) at [inBattleOffset]. */
	int64_t gMain;
	int32_t inBattleOffset;
	/** BattleMainCB2: gMain.callback2 while the battle scene runs (not the Bag or party opened from it). */
	int64_t battleMainCb2;
	/** gBattleMons: 0x58 bytes per battler. */
	int64_t battleMons;
	/** gBattleBufferA[0][0]: the command the player's controller is on. */
	int64_t bufferA;
	/** gBattleControllerExecFlags: bit 0 = the player's controller is busy with that command. */
	int64_t execFlags;
	int64_t actionCursor;
	int64_t moveCursor;
	/** gBattleCommunication (RAM): [0] MULTIUSE_STATE, [1] CURSOR_POSITION (0 YES, 1 NO). */
	int64_t battleCommunication;
	/** gMultiUsePlayerCursor (RAM): Emerald's CONTROLLER_YESNOBOX cursor (0 YES, 1 NO); 0 elsewhere. */
	int64_t yesNoCursor;
	/** gDisplayedStringBattle: the battle message being printed, placeholders already filled in. */
	int64_t battleText;
	/** ROM: gMoveNames (13 bytes each) and gBattleMoves (12 bytes each). */
	int64_t moveNames;
	int64_t battleMoves;
	/** Where the battle's windows sit in the frame's bottom 48 rows (measured from the game's own pixels). */
	const struct BattleWindows* windows; /* default BattleWindows.FRLG */
	/** The battle UI's art in the ROM, for drawing it from the game's own assets; null: none. */
	const struct Gen3UiAddresses* ui;
	/** The full-screen menus the bottom screen mirrors (the Bag, the party); null: none. */
	const struct Gen3Menus* menus;
	/** Where the level-up stat window's state lives; null: none. */
	const struct Gen3LevelUp* levelUp;
	/** How the top screen widens the battle scene with its background; null: it is not widened. */
	const struct BattleTop* battleTop;
	/** Overworld-to-battle transition addresses (gTasks, Task_BattleTransition, gBattleTypeFlags); null: none. */
	const struct Gen3BattleTransition* battleTransition;
	/** How the top screen widens the overworld to 284x160 (native overworld_top.c); null: not widened. */
	const struct OverworldTop* overworldTop;
	/** Title screen and Main Menu callbacks for the widened 284x160 top screen; null: not widened. */
	const struct TitleTop* titleTop;
};

/* ---- companion object ---- */

/** The release, from the header's game code and version byte; null for one not supported. */
const struct Gen3Game* Gen3Game_detect(const char* gameCode, int32_t revision);

/**
 * The battle scene on the top screen, widened to 284x160 with the battle background (native battle_top.c): what differs
 * between the releases. Checked in a headless mGBA running battle_top.c on every terrain (gba-duo-research
 * shots-extended).
 */
struct BattleTop {
	/** The background's stripes repeat every [period] rows above and below the scene. */
	int32_t period;
	/**
	 * The player's platform is drawn whole from the foe's: its pixel at (x, y) is the foe's at (x + [dx], y + [dy]).
	 * Emerald: where the player's top half is the foe's top half. FireRed / LeafGreen (other art on the player's side):
	 * the foe's left edge on the player's, its widest row on the frame's row 111.
	 */
	int32_t dx;
	int32_t dy;
};

/* The data class's ==: every field; a and b may be NULL (null), equal only to NULL. */
bool BattleTop_equals(const struct BattleTop* a, const struct BattleTop* b);

/* ---- BattleTop's companion object ---- */

/** The widened picture's size, fixed in battle_top.h (BATTLE_TOP_W x BATTLE_TOP_H). */
#define BattleTop_WIDTH 284
#define BattleTop_HEIGHT 160

extern const struct BattleTop BattleTop_FRLG;
extern const struct BattleTop BattleTop_EMERALD;
extern const struct BattleTop BattleTop_RS;

/** RAM layout for widening the Gen III overworld top screen to 284x160 (native overworld_top.c). */
struct OverworldTop {
	uint32_t gMain;
	uint32_t inBattleOffset;
	uint32_t overworldCb2;
	uint32_t backupMapLayout;
	uint32_t mapHeader;
	/** gSaveBlock1Ptr; 0 where SaveBlock1 sits at the fixed address [saveBlock1] (R / S gSaveBlock1). */
	uint32_t saveBlock1Ptr;
	uint32_t saveBlock1;
	uint32_t objectEvents;
	uint32_t sprites;
	/** gSpriteCoordOffset.x and .y (R / S: gSpriteCoordOffsetX and gSpriteCoordOffsetY, two variables). */
	uint32_t spriteCoordOffsetX;
	uint32_t spriteCoordOffsetY;
	uint16_t primaryMetatiles;
	bool isFrlg;
};

extern const struct OverworldTop OverworldTop_FRLG;
extern const struct OverworldTop OverworldTop_EMERALD;
extern const struct OverworldTop OverworldTop_RUBY_12;
extern const struct OverworldTop OverworldTop_SAPPHIRE_12;

/** Widened title sequence / Main Menu mode values (kept in sync with battle_top.h's enum TitleTopMode). */
#define TitleTop_NONE 0
#define TitleTop_FRLG_MODE 1
#define TitleTop_EMERALD_MODE 2
#define TitleTop_MAIN_MENU_MODE 3
#define TitleTop_EDGE_EXTEND_MODE 4
/** A native menu whose margins are drawn from its BG1 (Gen3Menus.bg1Screens: Ruby / Sapphire's party menu). */
#define TitleTop_BG1_MODE 5

/**
 * Callbacks (gMain.callback2) of the title screen and Main Menu for one release, so the top screen can widen to
 * 284x160 across the title screen and Main Menu without snapping to 240x160 in between. Boot intro stays 240x160.
 */
struct TitleTop {
	/** TitleTop_FRLG_MODE or TitleTop_EMERALD_MODE: which title screen renderer to use. */
	int32_t titleMode;
	int64_t titleInitCb2;
	int64_t titleMainCb2;
	/** Optional fade-out callback between title screen and Main Menu (Emerald CB2_GoToMainMenu; 0 if none). */
	int64_t titleExitCb2;
	int64_t menuInitCb2;
	int64_t menuMainCb2;
};

extern const struct TitleTop TitleTop_FRLG;
extern const struct TitleTop TitleTop_EMERALD;
extern const struct TitleTop TitleTop_RUBY_12;
extern const struct TitleTop TitleTop_SAPPHIRE_12;

/**
 * The level-up stat window (pret's Cmd_drawlvlupbox) in one release. Checked in a headless mGBA by levelling up from the
 * research battle states (gba-duo-research/tools/trace.py): the script's bytes, the window's states frame by frame, and
 * the stats it shows against the game's own window.
 */
struct Gen3LevelUp {
	/** gBattlescriptCurrInstr: the battle script command being run. */
	int64_t scriptInstr;
	/**
	 * BattleScript_LevelUp (ROM): fanfare, printstring "X grew to LV. n!", setbyte (where the script waits while the
	 * message prints and waits for A), then drawlvlupbox at [drawBox], which runs until the window and banner are gone.
	 */
	int64_t script;
	/** gBattleScripting: drawlvlupboxState at +0x1E. */
	int64_t battleScripting;
	/** gBattleStruct (a pointer): expGetterMonId at +0x10. */
	int64_t battleStruct;
	/** gBattleResources (a pointer): beforeLvlUp at +0x10, a pointer to the stats before (HP ATK DEF SPEED SPATK SPDEF). */
	int64_t battleResources;
	/** gPlayerParty: 100 bytes a Pokémon, its stats (max HP, attack, defense, speed, sp. atk, sp. def) at +0x58. */
	int64_t party;
	/** Where Ruby / Sapphire keep what FR / LG / Emerald reach through the pointers above; NULL for those. */
	const struct Gen3LevelUpFixed* fixed;
};

/**
 * Ruby / Sapphire's level-up window (pokeruby atk6C_drawlvlupbox; gba-duo-research pret/rs-battle-ui.md 7): its state
 * and the learn-move Yes/No's are bytes of gBattleStruct, which sits at a fixed place in gSharedMem, and the stats before
 * the level are a fixed array; the window is drawn whole at once, so its states are fewer.
 */
struct Gen3LevelUpFixed {
	/** gBattleStruct->atk6C_statetracker: 0 drawing page 1, 1 page 1 shown, 2 page 2 shown, 3 closing. */
	int64_t boxState;
	/** gBattleStruct->atk5A_StateTracker: 1 while yesnoboxlearnmove's box is up. */
	int64_t learnMoveState;
	/** gBattleStruct->expGetterMonId (u8). */
	int64_t expGetter;
	/** gBattleResources_statsBeforeLvlUp: the stats before (HP ATK DEF SPEED SPATK SPDEF), u16 each. */
	int64_t statsBefore;
	/** The states the window is shown in, and the first of page 2's. */
	int32_t shownFirst;
	int32_t shownLast;
	int32_t page2;
};

/** The drawlvlupbox command: printstring (3 bytes) and setbyte (6) after the fanfare (3). */
int64_t Gen3LevelUp_drawBox(const struct Gen3LevelUp* levelUp);

/**
 * Where the overworld-to-battle transition state lives in one release (read-only).
 * Checked against the release's own ROM and live wild/trainer battle transitions in headless mGBA.
 */
struct Gen3BattleTransition {
	/** gTasks: 16 tasks, 0x28 bytes each (func at +0, isActive at +4, s16 data[0..15] at +8). */
	int64_t tasks;
	/** Task_BattleTransition: active in gTasks while the overworld battle transition animation runs. */
	int64_t transitionTask;
	/** gBattleTypeFlags (u32): bit 3 (0x08) is BATTLE_TYPE_TRAINER. */
	int64_t battleTypeFlags;
};

#endif
