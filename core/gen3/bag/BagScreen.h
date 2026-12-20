/* BagScreen.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagScreen.kt (step C put the companion's
 * WIDTH here first, for PopupRomTest's canvas). */
#ifndef GEN3_BAG_BAG_SCREEN_H
#define GEN3_BAG_BAG_SCREEN_H

#include "bag/BagArt.h"
#include "bag/BagReader.h"

#include <stdbool.h>
#include <stdint.h>

/* C: the companion's public constants first (WIDTH and HEIGHT size the class's buffers). */

/* ---- companion object (its public part) ---- */

#define BagScreen_WIDTH 213
#define BagScreen_HEIGHT 160

/** BGR555 to ARGB, as mGBA widens it. */
uint32_t BagScreen_rgb(int32_t c);

/** The list rows shown (the game: FR / LG 6, Emerald 8). */
#define BagScreen_FRLG_ROWS 6
#define BagScreen_EMERALD_ROWS 6

/* C: the room of a text the screen builds as it draws (a description re-wrapped, a name or a quantity filled in):
 * a description is at most 299 bytes (BagArt reads it within 300), a wrap at most doubles it (a line break added after
 * each hyphen); names, formats and places are at most 31 bytes each. What would not fit is left out (no game's text
 * comes near). */
#define BagScreen_TEXT_BYTES 1024

/* C: the scratch the drawing functions fill on each build (the Kotlin's lists), declared in BagScreen.c. */
struct BagScreen_Scratch;

/**
 * The Bag screen for the bottom screen, rebuilt from the game's own art ([BagArt]) and its state ([BagView]): the
 * pocket name, the bag picture for the pocket, the item list with quantities, the cursor and scroll arrows, CANCEL /
 * CLOSE BAG, and the selected item's icon and description in the bottom box. One GBA pixel is one pixel here; the
 * picture is [WIDTH] x [HEIGHT] (the bottom screen at 6 screen pixels a GBA pixel). Same art, fonts, colours and text
 * positions as the game's 240-pixel screen; what differs, to fit 213 at one pixel size:
 *
 * - FireRed / LeafGreen: columns that are the same all along are left out (inside the list's panel between the names
 *   and the quantities, plain stripes); rows, list and bar as the game's. A description that fits 3 lines beside
 *   the icon box (172 pixels, re-wrapped) shows with the icon; a longer one shows as the game wraps it (200 pixels)
 *   across the whole bar, without the icon.
 * - Emerald: the list's panel is used whole (TMs, HMs and berries fill its width), the left column rebuilt 80 pixels
 *   wide from the game's own tiles (the name bar without its Poké Ball, the dots, the bag, the icon box), and the
 *   description box runs along the bottom under both, icon box joined on top as the game has it (2 lines hold every
 *   description); the list shows [EMERALD_ROWS] rows.
 *
 * The rows shown are the game's own window less the rows that don't fit, always with the cursor's row in it
 * ([window]). Under a popup ([BagView.popup]) the screen is as the game leaves it meanwhile: no arrows, no
 * description (the popup layer prints the game's message where the game prints it), the cursor in the colours the
 * game reprinted it in ([BagView.greyCursor]). Pure Kotlin: one builder per render thread (it reuses its buffers).
 *
 * C: the buffers (game, clean, out) and the scratch are allocated by BagScreen_init, freed by BagScreen_free.
 */
struct BagScreen {
	const struct BagArt* art;
	bool emerald;
	uint32_t* game;  /* GAME_W * GAME_H */
	uint32_t* clean; /* GAME_W * GAME_H */
	uint32_t* out;   /* WIDTH * HEIGHT */

	/** Where drawing goes (the background first, then the picture). */
	uint32_t* target;
	int32_t targetW;

	struct BagScreen_Scratch* scratch;
};

/* The constructor. False when the buffers cannot be allocated (nothing to free then). art stays the caller's. */
bool BagScreen_init(struct BagScreen* s, const struct BagArt* art);
void BagScreen_free(struct BagScreen* s);

/** The rows shown: the first one, how many, and the cursor's place among them. */
struct BagScreen_Window {
	int32_t first;
	int32_t rows;
	int32_t cursor;
};

/* The data class's ==. */
bool BagScreen_Window_equals(const struct BagScreen_Window* a, const struct BagScreen_Window* b);

/**
 * The game shows [BagView.scroll] .. + its maximum rows with the cursor on [BagView.cursor]; this shows [maxRows]
 * of them: the top ones, or (cursor further down) the ones ending at the cursor's row.
 */
struct BagScreen_Window BagScreen_window(const struct BagScreen* s, const struct BagView* v);

/** The picture for [v], [WIDTH] x [HEIGHT] ARGB (the same array each call). C: s->out. */
const uint32_t* BagScreen_build(struct BagScreen* s, const struct BagView* v);

/* Triple<Int, Int, Boolean> */
struct BagScreen_DescriptionLines {
	int32_t first;
	int32_t second;
	bool third;
};

/**
 * How many lines [item]'s description takes in this layout, the most it has room for, and whether the item's icon
 * shows beside it (FR / LG: only when it fits [FR_TEXT_LINES] lines beside the icon box).
 */
struct BagScreen_DescriptionLines BagScreen_descriptionLines(struct BagScreen* s, int32_t item);

#endif
