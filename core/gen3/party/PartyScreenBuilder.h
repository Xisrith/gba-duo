/* PartyScreenBuilder.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyScreenBuilder.kt. */
#ifndef GEN3_PARTY_PARTY_SCREEN_BUILDER_H
#define GEN3_PARTY_PARTY_SCREEN_BUILDER_H

#include "party/PartyArt.h"
#include "party/PartyState.h"

#include <stdbool.h>
#include <stdint.h>

/* C: the companion's public constants first (WIDTH and HEIGHT size the class's buffers). */

/* ---- companion object (its public part) ---- */

#define PartyScreenBuilder_WIDTH 213
#define PartyScreenBuilder_HEIGHT 160
#define PartyScreenBuilder_WIDE_WIDTH 240
#define PartyScreenBuilder_WIDE_HEIGHT 180
#define PartyScreenBuilder_MAX_WIDTH 240
#define PartyScreenBuilder_MAX_HEIGHT 180

/** The left column (slot 0) moves left by 2; the right column by 3 up to its cut, by 27 after it. */
#define PartyScreenBuilder_LEFT_DX (-2)
#define PartyScreenBuilder_RIGHT_DX (-3)
#define PartyScreenBuilder_RIGHT_END_DX (-27)

#define PartyScreenBuilder_MESSAGE_TILES 17

/** The widest message that still shows whole (its frame's right edge under the ball): FR's 147-pixel one. */
#define PartyScreenBuilder_MESSAGE_MAX_WIDTH 147

/** BGR555 to ARGB, as mGBA expands it. */
uint32_t PartyScreenBuilder_rgb(int32_t c);

/** GetScaledHPFraction. */
int32_t PartyScreenBuilder_scaledFraction(int32_t hp, int32_t max, int32_t scale);

/** GetHPBarLevel: 4 full, 3 green, 2 yellow, 1 red, 0 empty (on the game's 48-pixel scale). */
int32_t PartyScreenBuilder_hpBarLevel(int32_t hp, int32_t max);

/* C: the room of a text the builder joins as it draws ("Lv" and the level, the HP and "/", "/" and the max HP): a
 * string of the art is at most 63 bytes (PartyArt reads it within 64), a number at most 11 digits and a sign. */
#define PartyScreenBuilder_TEXT_BYTES 80

/* C: a text the builder joins as it draws (a List<Int> of the Kotlin's made by +). */
struct PartyScreenBuilder_Text {
	uint8_t data[PartyScreenBuilder_TEXT_BYTES];
	int32_t size;
};

/**
 * Draws the party menu (single layout) the way party_menu.c composes it, from the game's own art, onto the bottom
 * screen's 213x160 canvas (one GBA pixel = 6 bottom pixels): the background (BG1), the six slot boxes (windows on BG0:
 * the box tiles, the name, level, gender, HP numbers and bar printed into them), the sprites (Poké Balls, icons, held
 * item marks, status icons), the CANCEL button and the message box.
 *
 * The game's screen is 240 wide; 213 fit. What gives: the right column's HP bar is 3 of its 6 tiles long (24 pixels,
 * filled to the same fraction), the right column ends at the canvas' right edge (everything right of the bar's middle
 * moves left by 27, the rest by 3), the left column moves left by 2 and the message box is 4 tiles narrower. All in
 * whole GBA pixels; nothing is scaled.
 *
 * C: pixels, background and window are allocated by PartyScreenBuilder_init, freed by PartyScreenBuilder_free; the
 * texts it joins are its own (text).
 */
struct PartyScreenBuilder {
	const struct PartyArt* art;
	int32_t width;
	int32_t height;
	uint32_t* pixels; /* MAX_WIDTH * MAX_HEIGHT (active: width * height) */
	uint32_t* background; /* GBA_WIDTH * HEIGHT */
	bool backgroundDrawn;
	int32_t* window; /* 18 * 8 * 7 * 8: a box's window, palette indices (0 transparent) */
	struct PartyScreenBuilder_Text text;
};

/* The constructor (213x160). False when the buffers cannot be allocated (nothing to free then). art stays the caller's. */
bool PartyScreenBuilder_init(struct PartyScreenBuilder* b, const struct PartyArt* art);
/* Constructor for a chosen layout size (213x160 or 240x180). */
bool PartyScreenBuilder_initSize(struct PartyScreenBuilder* b, const struct PartyArt* art, int32_t width,
                                 int32_t height);
/* Switches an initialized builder between 213x160 and 240x180 without reallocating. */
void PartyScreenBuilder_setSize(struct PartyScreenBuilder* b, int32_t width, int32_t height);
void PartyScreenBuilder_free(struct PartyScreenBuilder* b);

/* The picture of view, WIDTH x HEIGHT ARGB (the same array each call: b->pixels). */
const uint32_t* PartyScreenBuilder_build(struct PartyScreenBuilder* b, const struct PartyView* view);

/**
 * The placeholder for a bottom screen with nothing to show yet (before the game proper, before the first Pokémon):
 * the party menu's own background, with ([ball]) its closed Poké Ball in the middle.
 * C: b->pixels, as build.
 */
const uint32_t* PartyScreenBuilder_placeholder(struct PartyScreenBuilder* b, bool ball);

#endif
