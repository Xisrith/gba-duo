/* MenuFade.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/MenuFade.kt.
 *
 * Step D has only what the Bag needs (BagPanel, BagScreenRomTest.theFadeIsTheGames, MenuFadePixelTest's pixel
 * tests): the companion's FULL, amount, color and apply. Step F translates the rest of the file here, in its order:
 * the data class (level, white, overlay; paint, an Android drawing call), FAST_FADE, CLEAR and the two of(). */
#ifndef GEN3_MENU_FADE_H
#define GEN3_MENU_FADE_H

#include <stdint.h>

/**
 * How far the game has faded its screen right now, for the bottom screen's own pictures (the battle UI, the rebuilt
 * party menu and Bag) to fade with the top frame by frame on the way into and out of the full-screen menus: [level]
 * 0 (clear) .. 16 (all the fade colour), toward black or, with [white], toward white.
 *
 * From the game's palette fade (gPaletteFade: the u32 at +4 holds delayCounter in bits 0..5, y — the blend toward its
 * colour — in bits 6..10, targetY in 11..15, the colour (BGR555) in 16..30, active in 31), and, where the game has reset
 * its fade but left the screen black (the setups between screens), from palette RAM being all black. The fade's y runs a
 * frame ahead of the colours on screen; close enough.
 *
 * Shared by the party (gen3/party), the Bag (gen3/bag, which blends its own pixels with [apply]) and Gen3Bottom.
 */

/* ---- companion object (step D's part) ---- */

#define MenuFade_FULL 16

/** The fade's amount (0..16) from the u32 at gPaletteFade + 4. */
int32_t MenuFade_amount(int64_t fade4);

/** The fade's colour (BGR555) from the u32 at gPaletteFade + 4. */
int32_t MenuFade_color(int64_t fade4);

/**
 * [pixels] (ARGB, each channel a widened 5-bit value as mGBA shows it) faded [amount] / 16 of the way to [color]
 * (BGR555) as the game blends its palettes (BlendPalette: c + (((target - c) * y) >> 4)), into [out].
 * C: pixels and out are size values each (the IntArrays' size); out may not overlap pixels unless it is pixels.
 */
void MenuFade_apply(const uint32_t* pixels, int32_t size, int32_t amount, int32_t color, uint32_t* out);

#endif
