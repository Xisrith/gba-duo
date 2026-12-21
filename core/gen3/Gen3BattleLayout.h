/* Gen3BattleLayout.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3BattleLayout.kt. */
#ifndef GEN3_BATTLE_LAYOUT_H
#define GEN3_BATTLE_LAYOUT_H

#include "Gen3Battle.h" /* BattleMode (Gen3Battle.h declares it before it includes this file) */

#include <stdbool.h>
#include <stdint.h>

/**
 * A window of the game's battle UI inside the split band (the frame's bottom 48 rows), in band pixels: its frame is
 * [left]..[right) x 0..48 with borders [borderX] (left and right) and [borderTop] / [borderBottom]. With [mirrorRight]
 * the band has no right border here (another window covers it) and the left one, mirrored, stands in (the game's
 * frames are symmetric). [interiorRight] ends the inside (exclusive): the text and cursor the game drew.
 */
struct BandWindow {
	int32_t left;
	int32_t right;
	int32_t borderX;
	int32_t borderTop;
	int32_t borderBottom;
	int32_t interiorRight; /* default right - borderX */
	bool mirrorRight;      /* default false */
};

int32_t BandWindow_interiorLeft(const struct BandWindow* w);
int32_t BandWindow_interiorTop(const struct BandWindow* w);
int32_t BandWindow_interiorBottom(const struct BandWindow* w);
int32_t BandWindow_interiorWidth(const struct BandWindow* w);
int32_t BandWindow_interiorHeight(const struct BandWindow* w);

#define BandWindow_BAND_ROWS 48

/** The battle's windows for one engine, measured from its own pixels in a headless mGBA (FR/LG, Emerald, R/S). */
struct BattleWindows {
	/** The message box while the command menu covers its right part, and alone (both its borders showing). */
	struct BandWindow messageBeside;
	struct BandWindow messageAlone;
	struct BandWindow actions;
	struct BandWindow moves;
	struct BandWindow moveInfo;
};

extern const struct BattleWindows BattleWindows_FRLG;
extern const struct BattleWindows BattleWindows_EMERALD;
extern const struct BattleWindows BattleWindows_RS;

/** A rectangle on the bottom screen's canvas, in GBA pixels: [left]..[right) x [top]..[bottom). */
struct Box {
	int32_t left;
	int32_t top;
	int32_t right;
	int32_t bottom;
};

int32_t Box_width(const struct Box* box);
int32_t Box_height(const struct Box* box);

/* The data class's ==: every field. */
bool Box_equals(const struct Box* a, const struct Box* b);

/**
 * One window on the bottom screen, in GBA pixels of the bottom screen's canvas: [source]'s frame redrawn around
 * [left]..[right) x [top]..[bottom).
 */
struct WindowDraw {
	struct BandWindow source;
	int32_t left;
	int32_t top;
	int32_t right;
	int32_t bottom;
	/** The frame and contents come from the command screen's band (not the current screen's). */
	bool fromCommands; /* default false */
	/** Dimmed toward the backdrop: the commands waiting while the battle talks. */
	bool dimmed; /* default false */
};

int32_t WindowDraw_insideLeft(const struct WindowDraw* d);
int32_t WindowDraw_insideTop(const struct WindowDraw* d);
int32_t WindowDraw_insideRight(const struct WindowDraw* d);
int32_t WindowDraw_insideBottom(const struct WindowDraw* d);

/**
 * The bottom screen's battle layout, in GBA pixels at the top screen's own size, on a canvas of [WIDTH] x [HEIGHT]:
 * the Retroid Pocket Duo Lite's bottom canvas (ScreenProfile: 1280x960 at 6 bottom pixels per GBA pixel). Another
 * canvas gets this one centred or scaled down (BottomFit).
 *
 * Every screen of a battle has the same two parts in the same places: across the top the game's text box, exactly two
 * lines of its font inside its frame (the message, or the prompt on the command and move screens), and below it one
 * 2x2 grid in the game's cursor order (FIGHT BAG / POKéMON RUN, the moves 1 2 / 3 4), the command buttons and the move
 * buttons the same cells. The level-up stats take the whole grid in the command box's frame. [MARGIN] around the edge,
 * [GAP] between the parts.
 */
#define Gen3BattleLayout_WIDTH 213
#define Gen3BattleLayout_HEIGHT 160
#define Gen3BattleLayout_MARGIN 2
#define Gen3BattleLayout_GAP 3

/** Native dual-4:3 bottom layout (full 240px text box + roomier buttons); 213x160 stays untouched for 16:9x4:3. */
#define Gen3BattleLayout_WIDE_WIDTH 240
#define Gen3BattleLayout_WIDE_HEIGHT 180
#define Gen3BattleLayout_WIDE_MARGIN 4
#define Gen3BattleLayout_WIDE_GAP 4
#define Gen3BattleLayout_MAX_WIDTH 240
#define Gen3BattleLayout_MAX_HEIGHT 180

/** Two lines of the game's font. */
#define Gen3BattleLayout_TEXT_ROWS 32

/** The text box: the game's battle band height ([BandWindow_BAND_ROWS]), the canvas wide. */
struct Box Gen3BattleLayout_topBox(const struct BattleWindows* windows);
/** The text box for a target layout size (240x180 full-width, or 213x160). */
struct Box Gen3BattleLayout_topBoxFor(const struct BattleWindows* windows, int32_t width, int32_t height);

/** Everything below the text box: the buttons' grid, the level-up stats. */
struct Box Gen3BattleLayout_lowerArea(const struct BattleWindows* windows);
/** Lower area for a target layout size (240x180 or 213x160). */
struct Box Gen3BattleLayout_lowerAreaFor(const struct BattleWindows* windows, int32_t width, int32_t height);

/** The four buttons in the game's cursor order: 0 top left, 1 top right, 2 bottom left, 3 bottom right.
 * C: the List's 4 boxes into out. */
void Gen3BattleLayout_cells(const struct BattleWindows* windows, struct Box out[4]);
/** The four 2x2 action/move buttons for a target layout size (240x180 or 213x160). */
void Gen3BattleLayout_cellsFor(const struct BattleWindows* windows, int32_t width, int32_t height, struct Box out[4]);

/** Two stacked full-width buttons in [lowerArea] with [GAP] between them: 0 YES (top), 1 NO (bottom). */
void Gen3BattleLayout_yesNoCells(const struct BattleWindows* windows, struct Box out[2]);
/** Two stacked full-width Yes/No buttons for a target layout size (240x180 or 213x160). */
void Gen3BattleLayout_yesNoCellsFor(const struct BattleWindows* windows, int32_t width, int32_t height, struct Box out[2]);

/* The most windows live gives (each mode gives 2). */
#define Gen3BattleLayout_LIVE_MAX 2

/**
 * Ruby / Sapphire (their art isn't mapped): the game's own windows as it drew them, in their frames, the text box
 * as tall as the game's across the top and the menu below it (the commands dimmed while the battle talks).
 * C: the List into out (Gen3BattleLayout_LIVE_MAX of room); returns its size.
 */
int32_t Gen3BattleLayout_live(enum BattleMode mode, const struct BattleWindows* windows,
                              struct WindowDraw out[Gen3BattleLayout_LIVE_MAX]);
/** Ruby / Sapphire live windows for a target layout size (240x180 or 213x160). */
int32_t Gen3BattleLayout_liveFor(enum BattleMode mode, const struct BattleWindows* windows, int32_t width,
                                 int32_t height, struct WindowDraw out[Gen3BattleLayout_LIVE_MAX]);

#endif
