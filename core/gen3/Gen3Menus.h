/* Gen3Menus.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Menus.kt. */
#ifndef GEN3_MENUS_H
#define GEN3_MENUS_H

#include <stdbool.h>
#include <stdint.h>

/* An entry of MenuScreens.callbacks (a Map<Long, Int>, in its order). */
struct MenuScreensEntry {
	int64_t key;
	int32_t value;
};

/** Some of a release's mirrored screens (the Bag's, the party's), and what leads to them.
 * C: each collection is its items in the Kotlin's order and their count (<field>Size). */
struct MenuScreens {
	/** gMain.callback2 of each mirrored screen, to the palette RAM colour (index 0..511) the padding around it takes. */
	const struct MenuScreensEntry* callbacks;
	int32_t callbacksSize;
	/** Battle controller commands (gBattleBufferA[0][0]) that fade out to one: the top holds from the start. */
	const int32_t* battleCommands;
	int32_t battleCommandsSize;
	/** Start menu callbacks ([Gen3Menus.startMenuCallback]) that fade out to one: the top holds from the start. */
	const int64_t* startMenuCallbacks;
	int32_t startMenuCallbacksSize;
};

/* callbacks[key]: false when the map has no such key, else true and *value its value (value may be NULL: `key in
 * callbacks`). */
bool MenuScreens_callbacksGet(const struct MenuScreens* screens, int64_t key, int32_t* value);

/**
 * The game's full-screen menus (the Bag, the party) that the bottom screen shows whole while the top screen holds its
 * picture, for one release (see [MenuMirror]). Every address was checked in a headless mGBA against the release's own
 * ROM (gMain.callback2 read while the screen is open), from the pret symbol files.
 */
struct Gen3Menus {
	/** gPaletteFade: the game's palette fade (see [fadeSettled]). */
	int64_t paletteFade;
	/** CB2_Overworld: gMain.callback2 while walking around. */
	int64_t overworldCb2;
	/** The start menu's callback pointer (FR / LG sStartMenuCallback, Emerald gMenuCallback): what the chosen item runs. */
	int64_t startMenuCallback;
	/** The mirrored screens, and what leads to them. */
	struct MenuScreens screens;
	/**
	 * gMain.callback2 of the scenes the menus lead to (the item-use animation, an evolution, the Fly / Town Map, the
	 * Fame Checker, Teachy TV, a letter, Easy Chat, a berry's tag): shown on the top screen as the game's picture,
	 * not mirrored ([MenuMirror]).
	 */
	const int64_t* scenes; /* default empty */
	int32_t scenesSize;
	/** FR / LG sInHelpSystem: non-zero while the L/R Help System runs inside AgbMain; 0 for releases without it. */
	int64_t helpActive;
	/**
	 * gMain.callback2 of the native menus whose side margins on the widened top are drawn from their BG1 (the screen's
	 * background) instead of their edge columns: Ruby / Sapphire's party menu, whose first box starts at the edge.
	 * Default empty.
	 */
	const int64_t* bg1Screens;
	int32_t bg1ScreensSize;
};

/* ---- companion object ---- */

/**
 * Whether the game's palette fade is done and clear, from the u32 at gPaletteFade + 4 (y, the blend toward the
 * fade's colour, in bits 6..10; active in bit 31). A screen faded to black and left there is not settled.
 */
bool Gen3Menus_fadeSettled(int64_t fade4);

/** Palette RAM colour 0: the backdrop, the colour the game shows where nothing is drawn. */
#define Gen3Menus_BACKDROP 0

extern const struct Gen3Menus Gen3Menus_FIRERED_11;
extern const struct Gen3Menus Gen3Menus_LEAFGREEN_11;
extern const struct Gen3Menus Gen3Menus_EMERALD;
extern const struct Gen3Menus Gen3Menus_RUBY_12;
extern const struct Gen3Menus Gen3Menus_SAPPHIRE_12;

/**
 * Whether a full-screen menu is mirrored to the bottom screen ([mirror]) and the top screen holds its picture ([hold]),
 * decided once a loop on the emu thread from the game's state, with the same steadiness as the battle split: the
 * mirror starts once the menu's screen has held for [ON_LOOPS] loops and ends once the game is back home (the battle
 * scene or the overworld) for [OFF_LOOPS] loops; the hold ends once home has also finished its fade back in for as
 * long. In between (a menu's setup, its fade out, a second menu opened from the first) the bottom keeps showing the
 * game's whole frame and the top keeps holding, so the top never shows the black between the menu and home.
 * A battle command that leads to a menu holds the top at once, before its fade to black shows. A popup the top screen
 * shouldn't show (the level-up stat window) holds it the same way, from the first loop it is coming until it has been
 * gone for [OFF_LOOPS] loops. A scene a menu leads to (the item-use animation, an evolution, a map) is the game's
 * picture on the top screen: once it has held for [ON_LOOPS] loops neither mirror nor hold is on (the top screen's kept
 * picture comes back when the next menu holds it). Pure logic.
 */
struct MenuMirror {
	/* mirror, hold, keep: read-only outside Gen3Menus.c (private set). */
	bool mirror;

	bool hold;

	/** The picture has been steady at home for a while and nothing holds it: worth keeping a copy of (for [hold]). */
	bool keep;

	int32_t menuStreak;
	int32_t homeStreak;
	int32_t settledStreak;
	bool mirrored;
	int32_t popupGone;
	int32_t sceneStreak;
	bool help;
	bool helpSavedMirror;
	bool helpSavedHold;
};

/* The Kotlin constructor: the initial values. */
void MenuMirror_init(struct MenuMirror* m);

/**
 * One loop: [menu] the game is on a mirrored screen, [opening] a way in (a battle command, a start menu choice) is
 * fading out to one, [home] the game is on the battle scene or the overworld, [settled] its palette fade is done and
 * clear, [popup] a popup the top shouldn't show is coming or up, [scene] the game is on a scene a menu led to.
 * C: popup and scene have no default (the Kotlin's is false).
 */
void MenuMirror_step(struct MenuMirror* m, bool menu, bool opening, bool home, bool settled, bool popup, bool scene);

/**
 * FR / LG Help System overlay: while [help] is true, freezes the top screen and mirrors the Help frame to the bottom
 * screen, saving the underlying [mirror] and [hold] state and restoring it once [help] becomes false.
 */
void MenuMirror_stepHelp(struct MenuMirror* m, bool help);

void MenuMirror_reset(struct MenuMirror* m);

/* ---- MenuMirror's companion object ---- */

#define MenuMirror_ON_LOOPS 2
#define MenuMirror_OFF_LOOPS 3
#define MenuMirror_KEEP_LOOPS 2

#endif
