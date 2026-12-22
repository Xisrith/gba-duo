/* BattleScreen.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleScreen.kt. */
#ifndef GEN3_BATTLE_SCREEN_H
#define GEN3_BATTLE_SCREEN_H

#include "BattleBand.h"
#include "Gen3Battle.h"
#include "Gen3BattleLayout.h"

#include <stdint.h>

/* C: the room for the text blocks compose has the builder fill (topText, levelUpPanel: the Kotlin's fresh IntArray
 * each call): a window's inside, which is never larger than the maximum battle layout. */
#define BattleScreen_BLOCK_PIXELS (Gen3BattleLayout_MAX_WIDTH * Gen3BattleLayout_MAX_HEIGHT)

/**
 * The bottom screen's battle picture, composed in GBA pixels (213x160 on 16:9x4:3, 240x180 on dual 4:3)
 * and shown whole at the bottom scale: every frame, glyph and button at the top screen's own pixel size.
 * The text box wears the game's frame from the band (corners as they are, edges repeated tile by tile along the new
 * sides) around two lines in the game's font ([BattleBandBuilder.topText]); the buttons below are [BattleButtons].
 */
struct BattleScreen {
	const struct BattleWindows* windows;
	int32_t width;
	int32_t height;

	/** ARGB, [width] x [height] (a shared buffer: valid until the next call). */
	uint32_t pixels[Gen3BattleLayout_MAX_WIDTH * Gen3BattleLayout_MAX_HEIGHT];

	struct Box top;
	struct Box lower;
	struct Box cells[4];
	struct Box yesNoCells[2];

	/* C: the text blocks' room (see above), made with the screen. */
	uint32_t block[BattleScreen_BLOCK_PIXELS];
};

/* The constructor (213x160). windows stays the caller's (a constant table) while the screen is used. */
void BattleScreen_init(struct BattleScreen* screen, const struct BattleWindows* windows);

/* Constructor for a chosen layout size (213x160 or 240x180). */
void BattleScreen_initSize(struct BattleScreen* screen, const struct BattleWindows* windows, int32_t width,
                           int32_t height);

/**
 * The picture for [state] from the game's art: [band] the current screen's band (240 x 48, ARGB), [commands] the
 * command screen's band (the text box's frame on the move screen, the level-up stats' frame). [prompt]: what the
 * text box shows on the move screen (the command screen's state: the game's prompt).
 * C: prompt NULL for null.
 */
const uint32_t* BattleScreen_compose(struct BattleScreen* screen, const struct BandState* state, uint32_t backdrop,
                                     const uint32_t* band, const uint32_t* commands, struct BattleBandBuilder* builder,
                                     const struct BandState* prompt);

/**
 * Ruby / Sapphire: the game's own windows from [band] ([commands]: the command screen's band as the game last drew
 * it, null when there is none: that window is left out), each inside as the game drew it.
 * C: commands NULL for null.
 */
const uint32_t* BattleScreen_composeLive(struct BattleScreen* screen, enum BattleMode mode, uint32_t backdrop,
                                         const uint32_t* band, const uint32_t* commands);

/* ---- companion object ---- */

/** How far the waiting commands fade toward the backdrop (0..16, BlendPalette's coefficient). */
#define BattleScreen_DIM_COEFF 9

/**
 * BlendPalette on one colour: each 5-bit channel of [c] moved [coeff] / 16 of the way to [target]'s (both ARGB
 * as mGBA shows the game's colours), the result a GBA colour again.
 */
uint32_t BattleScreen_blend(uint32_t c, uint32_t target, int32_t coeff);

#endif
