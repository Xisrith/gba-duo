/* PartyScreen.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyScreen.kt.
 *
 * C (decisions D18, D24): the Android drawing (Bitmap, Canvas, Paint, PorterDuff, Color, Rect) is gfx/Canvas.h's
 * calls in game pixels: the bitmap is an array of the screen's; drawColor(color, PorterDuff.Mode.SRC) (the edge
 * colour, the fade's black or white) is Canvas_drawColor, which puts the colour in place of every pixel, as SRC does;
 * drawBitmap is Canvas_drawBitmap, unscaled (the core never scales); MenuFade.paint blends the fade's overlay
 * (Canvas_drawColorOver). The art is loaded on the caller's thread in readerFor, as the Kotlin does on its render
 * thread; PartyScreen_prepare (C only) lets the core call it while the game loads, so render allocates nothing. */
#ifndef GEN3_PARTY_PARTY_SCREEN_H
#define GEN3_PARTY_PARTY_SCREEN_H

#include "Canvas.h"
#include "Gen3Battle.h"
#include "MenuFade.h"
#include "gen3_mem.h"
#include "party/PartyArt.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"
#include "popup/Popups.h"

#include <stdbool.h>
#include <stdint.h>

/* C: the pixels of the picture (PartyScreenBuilder's size). */
#define PartyScreen_PIXELS (PartyScreenBuilder_WIDTH * PartyScreenBuilder_HEIGHT)

/* C: render's and renderIdle's paint: ((Canvas) -> Unit) -> Unit, a function with one context (paintContext) that is
 * given the block to draw (a function with one context of its own) and runs it on its canvas. */
typedef void PartyScreen_Block(void* context, const struct Canvas* canvas);
typedef void PartyScreen_Paint(void* paintContext, PartyScreen_Block* block, void* context);

/**
 * The party menu rebuilt on the bottom screen (render thread), in place of the mirrored frame while the game's party
 * menu is choosing a Pokémon: the game's art at one GBA pixel = [scale] bottom pixels (213x160, centred), the cursor
 * where the game's cursor is, so the player's buttons drive it as in the game. From the menu's first (black) setup
 * frame it shows as it will come up. Its popups (the action list, its item list, YES / NO, messages) are the game's
 * own windows drawn over it (gen3/popup); the summary and the other layouts are left to the mirror.
 * On the way out of the menu or one of its screens the bottom never shows the game's fade: see [PartyPolicy].
 *
 * C: made by PartyScreen_init (its arrays and the two Shown it reads into allocated there), freed by PartyScreen_free.
 */
struct PartyScreen {
	/* C: the ROM the art is read from (the Kotlin's Gen3Native.romBytes, a global there): mem's ROM. */
	const struct Gen3Mem* rom;

	struct PartyArt* art; /* NULL for null */
	const struct Gen3Battle* artFor; /* NULL for null */
	struct PartyReader* reader; /* NULL for null; readerStorage */
	struct PartyScreenBuilder* builder; /* NULL for null; builderStorage */
	/* bitmap: Bitmap.createBitmap(WIDTH, HEIGHT, ARGB_8888); the Paint (no filtering) and the Rects src and dst are not
	 * needed (Canvas_drawBitmap copies pixel for pixel and takes the rectangles as numbers). */
	uint32_t* bitmap;
	struct PartyView shown; /* hasShown false for null */
	bool hasShown;
	struct Popups* popups; /* NULL for null; popupsStorage */
	struct Popups_Shown* shownPopups; /* NULL for null; one of shownStorage */
	/** A popup opening or closing (the menu, or the menu with these popups) shows once it has held 2 snapshots. */
	struct Steady steady;
	/** The menu as built, before its popups. */
	uint32_t* base;
	uint32_t* composed;
	/** The rebuilt menu is what the bottom screen shows now. */
	bool showing;
	/** This mirror session has been on the party menu. */
	bool involved;
	int64_t lastFrame;
	/** The game's fade the picture on screen was drawn with; the fade colour last filled. */
	struct MenuFade shownFade;
	struct MenuFade fillShown; /* hasFillShown false for null */
	bool hasFillShown;
	bool filled;
	/** Snapshots in a row whose party failed its checksums (caught mid-copy). */
	int32_t torn;
	uint32_t edge;

	struct PartyView idleView; /* hasIdleView false for null */
	bool hasIdleView;
	int32_t idleTorn;

	/** Whether the game being played is loaded (the idle party shows only then). */
	struct GameLoaded loaded;
	bool placeholderShown;

	/** Bottom pixels per GBA pixel (the screen profile's bottom scale, 6 on the 1280x960 screen). Render thread.
	 * C: 1 in the core (it never scales: decision D24); draw copies the picture unscaled at any scale. */
	int32_t scale;

	/* C: the storage of what readerFor makes (the Kotlin's new objects), and of what render reads each call (a Shown
	 * into the one of the two that is not shownPopups; a view into view). */
	struct PartyReader readerStorage;
	struct PartyScreenBuilder builderStorage;
	struct Popups popupsStorage;
	struct Popups_Shown shownStorage[2];
	struct PartyView view;
};

/* The constructor: the Kotlin's initial values. rom stays the caller's (the loaded game's memory, its ROM read by
 * readerFor). False when the arrays cannot be allocated (nothing to free then). */
bool PartyScreen_init(struct PartyScreen* p, const struct Gen3Mem* rom);
void PartyScreen_free(struct PartyScreen* p);

/**
 * One snapshot while the mirror is on: true if the bottom screen shows the rebuilt menu (or the game's fade colour
 * around it), drawn through [paint] when it changed (or [redraw]); false: the mirror draws as before.
 * C: buffer NULL for null; paint is called with its paintContext.
 */
bool PartyScreen_render(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer, bool redraw,
                        PartyScreen_Paint* paint, void* paintContext);

/** OVERWORLD PARTY: the bottom screen draws something else now; the idle party is drawn afresh when it is back. */
void PartyScreen_idleHidden(struct PartyScreen* p);

/**
 * OVERWORLD PARTY: one snapshot outside a battle (and outside the mirror): true if the bottom screen shows the idle
 * party (the six slots as the party menu draws them, no cursor, no message box, no CANCEL), faded as the game's
 * screen is, drawn through [paint] only when what it shows changed (or [redraw]); before the game proper or the first
 * Pokémon the placeholder instead; false: a release without the art (the bottom screen black).
 * C: buffer NULL for null; paint is called with its paintContext.
 */
bool PartyScreen_renderIdle(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                            bool redraw, PartyScreen_Paint* paint, void* paintContext);

/* C only: readerFor(battle) at once, so the art, the reader, the builder and the popups are made while the game
 * loads (they allocate) and render and renderIdle find them made. The Kotlin makes them on the first render. */
void PartyScreen_prepare(struct PartyScreen* p, const struct Gen3Battle* battle);

/* C only (step F): a new PartyScreen() in the place of this one, on the same storage: every field at the constructor's
 * value, the arrays zeroed as new ones are, and what readerFor made kept (a new screen's first render makes the same
 * from the same battle, and resets showing and shown, which are reset here). Gen3Bottom_restart calls it for a new
 * bottom screen (the Kotlin's new Gen3Bottom makes a new PartyScreen); nothing is allocated. */
void PartyScreen_restart(struct PartyScreen* p);

#endif
