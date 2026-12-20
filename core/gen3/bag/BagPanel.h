/* BagPanel.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagPanel.kt.
 *
 * C (decision D24): the Android drawing (Bitmap, Canvas, Paint, Rect) is gfx/Canvas.h's calls in game pixels: the
 * bitmap is an array of the panel's, drawColor and drawBitmap are Canvas_drawColor and Canvas_drawBitmap. The art is
 * loaded at once in prepare, on the caller's thread (the Kotlin starts a thread "gen3-bag-art"): the core calls it
 * while the game loads. android.util.Log lines are left out where they stood. */
#ifndef GEN3_BAG_BAG_PANEL_H
#define GEN3_BAG_BAG_PANEL_H

#include "Frontend.h"
#include "Gen3Battle.h"
#include "bag/BagArt.h"
#include "bag/BagReader.h"
#include "bag/BagScreen.h"
#include "bag/BagShowing.h"
#include "gen3_mem.h"
#include "popup/GameWindows.h"
#include "popup/PopupParents.h"
#include "popup/Popups.h"

#include <stdbool.h>
#include <stdint.h>

/** The art loaded for each battle (game) on its own thread, so the first Bag never waits for it ([prepare]).
 * C: the reader and the screen are the Loaded's own (has* false for null), with the art the screen draws and (C) the
 * Popups take makes in the Kotlin: made here, while the game loads, so take allocates nothing. */
struct BagPanel_Loaded {
	const struct Gen3Battle* battle;
	bool hasReader;
	struct BagReader reader;
	struct BagArt* art;
	bool hasScreen;
	struct BagScreen screen;
	bool hasPopups;
	struct Popups popups;
};

/* C: the pixels of the picture (BagScreen's size). */
#define BagPanel_PIXELS (BagScreen_WIDTH * BagScreen_HEIGHT)

/**
 * The rebuilt Bag on the bottom screen, in place of the mirrored frame while the game is on the Bag's item list, the
 * game's popups over it (the item menu, quantities, YES / NO, messages: gen3/popup) (render thread only): [update]
 * reads each snapshot and decides with [BagShowing], [drawTo] puts it on the screen.
 *
 * C: made by BagPanel_init (its arrays and the two Shown it reads into allocated there), freed by BagPanel_free.
 */
struct BagPanel {
	/* C: the ROM the art is read from (the Kotlin's Gen3Native.romBytes, a global there): mem's ROM. */
	const struct Gen3Mem* rom;

	const struct Gen3Battle* forBattle;
	struct BagReader* reader; /* NULL for null */
	struct BagScreen* screen; /* NULL for null */
	struct BagView shownView;
	bool hasShownView;
	struct Popups* popups;                /* NULL for null */
	const struct WindowRelease* windows;  /* NULL for null */
	const struct PopupParent* parent;     /* NULL for null */
	struct Popups_Shown* shownPopups;     /* NULL for null; one of shownStorage */
	/** Snapshots in a row on the Bag's screen with neither its list nor a popup nor a fade. */
	int32_t between;
	/** A popup opening or closing (the list, or the list with these popups) shows once it has held 2 snapshots. */
	struct Steady steady;
	/* bitmap: Bitmap.createBitmap(WIDTH, HEIGHT, ARGB_8888); the Paint (no filtering) and the two Rects are not
	 * needed (Canvas_drawBitmap copies pixel for pixel and takes the rectangles as numbers). */
	uint32_t* bitmap;

	struct BagShowing decision;

	/** The picture changed since it was last drawn. (private set) */
	bool dirty;

	/** The rebuilt picture as built, and as shown (faded as the game is). */
	uint32_t* base;
	uint32_t* built;
	uint32_t* faded;
	int32_t shownAmount;
	int32_t shownColor;
	int32_t lastColor;

	/* @Volatile loaded (hasLoaded false for null), loadingFor */
	struct BagPanel_Loaded loaded;
	bool hasLoaded;
	const struct Gen3Battle* loadingFor;

	/* C: the storage update's Popups.Shown and view go into (the Kotlin's new values each call): a Shown is read into
	 * the one of the two that is not shownPopups; the view into view. */
	struct Popups_Shown shownStorage[2];
	struct BagView view;
};

/* The constructor: the Kotlin's initial values. rom stays the caller's (the loaded game's memory, its ROM read by
 * prepare). False when the arrays cannot be allocated (nothing to free then). */
bool BagPanel_init(struct BagPanel* p, const struct Gen3Mem* rom);
void BagPanel_free(struct BagPanel* p);

/** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
void BagPanel_reset(struct BagPanel* p);

/**
 * One new snapshot (null: none since the last call): whether the rebuilt Bag shows (see [BagShowing]). It shows
 * faded as the game's palettes are (gPaletteFade, [MenuFade]): fading in as the Bag opens, out as it closes. Once
 * the game has left the Bag's screen on its way out (a setup, the battle coming back) it stays fully faded: the
 * game left the Bag faded out, whatever its fade state says meanwhile.
 * C: snapshot NULL for null.
 */
bool BagPanel_update(struct BagPanel* p, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot);

/**
 * Draws the picture on [target] ([width] x [height]): at [scale] bottom pixels per GBA pixel (6 on 1280 x 960),
 * centred ([BottomFit]).
 * C: in game pixels: width and height are the target canvas's in game pixels and scale is 1 (the core never scales;
 * the frontend does). Another scale gives the Kotlin's placement, but each picture is still copied unscaled.
 */
void BagPanel_drawTo(struct BagPanel* p, const struct BottomTarget* target, int32_t width, int32_t height, int32_t scale);

/**
 * Render thread, as soon as the game is known: loads the Bag's art from the ROM on a thread of its own (a few
 * hundred milliseconds), so it is there by the time the Bag first opens.
 * C: at once, on the caller's thread (no thread in the core): call it while the game loads; it allocates.
 */
void BagPanel_prepare(struct BagPanel* p, const struct Gen3Battle* battle);

/* C only (step F): a new BagPanel() in the place of this one, on the same storage: every field at the constructor's
 * value, the arrays zeroed as new ones are, and the art prepare loaded kept (a new panel's prepare loads the same for
 * the same battle, and its first update takes it). Gen3Bottom_restart calls it for a new bottom screen (the Kotlin's
 * new Gen3Bottom makes a new BagPanel); nothing is allocated. */
void BagPanel_restart(struct BagPanel* p);

/* ---- companion object ---- */

/**
 * Whether the game reprinted the list's cursor grey (its list window, the parent's first own window: the cursor
 * column's colours, FR / LG {3, 2} against the normal {2, 3}, Emerald {3, 6} against {1, 3}).
 */
bool BagPanel_greyCursor(const struct WindowRelease* release, const struct PopupParent* parent,
                         const struct Gen3Mem* snapshot);

#endif
