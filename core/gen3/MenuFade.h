/* MenuFade.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/MenuFade.kt.
 *
 * Step D brought the companion's FULL, amount, color and apply (the Bag's); step E (the party, whose PartyScreen
 * reads the fade with of and lays it with paint) the rest of the file, in its order: the whole file is here. paint is
 * an Android drawing call (Canvas.drawColor of overlay, blended over the picture): Canvas_drawColorOver (gfx/Canvas.h,
 * decision D18 / D24). */
#ifndef GEN3_MENU_FADE_H
#define GEN3_MENU_FADE_H

#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

struct Canvas;

/**
 * How far the game has faded its screen right now, for the bottom screen's own pictures (the battle UI, the rebuilt
 * party menu and Bag) to fade with the top frame by frame on the way into and out of the full-screen menus: [level]
 * 0 (clear) .. 16 (all the fade colour), toward black or, with [white], toward white.
 *
 * From the game's palette fade (gPaletteFade: the u32 at +4 holds delayCounter in bits 0..5, y â€” the blend toward its
 * colour â€” in bits 6..10, targetY in 11..15, the colour (BGR555) in 16..30, active in 31), and, where the game has reset
 * its fade but left the screen black (the setups between screens), from palette RAM being all black. The fade's y runs a
 * frame ahead of the colours on screen; close enough.
 *
 * Shared by the party (gen3/party), the Bag (gen3/bag, which blends its own pixels with [apply]) and Gen3Bottom.
 */
struct MenuFade {
	int32_t level;
	bool white; /* default false */
};

/* The data class's ==. */
bool MenuFade_equals(const struct MenuFade* a, const struct MenuFade* b);

/** The fade as a colour to lay over a clear picture (alpha level / 16).
 * C: the Kotlin Int's 32 bits (0xAARRGGBB). */
uint32_t MenuFade_overlay(const struct MenuFade* fade);

/** Lays the fade over everything on [canvas] (nothing when clear).
 * C: canvas.drawColor(overlay) blends the colour over the picture (SRC_OVER): Canvas_drawColorOver. */
void MenuFade_paint(const struct MenuFade* fade, const struct Canvas* canvas);

/* ---- companion object ---- */

#define MenuFade_FULL 16

/* C: CLEAR, MenuFade(0). */
extern const struct MenuFade MenuFade_CLEAR;

/** The game's fade in [snapshot] (a Gen3Native slot) for a release whose gPaletteFade is [paletteFade].
 * C: the slot is the struct Gen3Mem (Snapshot_get); allPalettes has no default (the Kotlin's: false). */
struct MenuFade MenuFade_of(const struct Gen3Mem* snapshot, int64_t paletteFade, bool allPalettes);

/** From gPaletteFade's second word [fade] and palette RAM's colours ([palette] of 0..511).
 * C: the second of(), named ofFade; palette is a function with one context (the Kotlin's lambda). */
struct MenuFade MenuFade_ofFade(int64_t fade, int32_t (*palette)(void* context, int32_t i), void* context);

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
