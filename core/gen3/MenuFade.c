/* MenuFade.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/MenuFade.kt (the comments are in MenuFade.h).
 * Step D translated amount, color and apply; step E the rest. */
#include "MenuFade.h"

#include "Canvas.h"
#include "Snapshot.h"
#include "kotlin.h"

#include <string.h>

/* ---- the data class ---- */

bool MenuFade_equals(const struct MenuFade* a, const struct MenuFade* b) {
	return a->level == b->level && a->white == b->white;
}

/* (level * 255 / FULL shl 24) or (if (white) 0xFFFFFF else 0): the shift on the Int's bits, as unsigned. */
uint32_t MenuFade_overlay(const struct MenuFade* fade) {
	int32_t alpha = (int32_t) ((uint32_t) fade->level * 255u) / MenuFade_FULL;
	return ((uint32_t) alpha << 24) | (fade->white ? 0xFFFFFFu : 0u);
}

void MenuFade_paint(const struct MenuFade* fade, const struct Canvas* canvas) {
	if (fade->level > 0) {
		Canvas_drawColorOver(canvas, MenuFade_overlay(fade));
	}
}

/* ---- companion object ---- */

#define FAST_FADE 1
#define HARDWARE_FADE 2

const struct MenuFade MenuFade_CLEAR = { 0, false };

/* The slot's little-endian Int at offset (b.getInt(offset)). */
static int32_t getInt(const struct Gen3Mem* b, int32_t offset) {
	return (int32_t) ((uint32_t) Snapshot_get(b, offset) | (uint32_t) Snapshot_get(b, offset + 1) << 8 |
	                  (uint32_t) Snapshot_get(b, offset + 2) << 16 | (uint32_t) Snapshot_get(b, offset + 3) << 24);
}

/* of(..) { 1 }: the lambda of the fast fade */
static int32_t one(void* context, int32_t i) {
	(void) context;
	(void) i;
	return 1;
}

/* of(fade4) { i -> b.getShort(Snapshot.OFF_PALETTE + i * 2).toInt() and 0x7FFF }: the snapshot is the context */
static int32_t paletteColor(void* context, int32_t i) {
	const struct Gen3Mem* b = context;
	int32_t at = Snapshot_OFF_PALETTE + i * 2;
	return (Snapshot_get(b, at) | Snapshot_get(b, at + 1) << 8) & 0x7FFF;
}

struct MenuFade MenuFade_of(const struct Gen3Mem* snapshot, int64_t paletteFade, bool allPalettes) {
	int32_t at = Snapshot_ramOffset(paletteFade);
	if (at < 0) {
		return MenuFade_CLEAR;
	}
	const struct Gen3Mem* b = snapshot;
	// selectedPalettes (the u32 at +0): the palettes a running fade blends (a screen's: all, or all of BG; a
	// move's animation in a battle: some, [allPalettes] leaves those out). Once a fade has run its course the
	// field is 0 and y stays as it ended (white after a move's flash, too): then only a black palette RAM says
	// the screen is dark.
	int32_t selected = getInt(b, at);
	int64_t word = (int64_t) (uint32_t) getInt(b, at + 4);
	bool active = (word & 0x80000000LL) != 0;
	// A fast fade (mode 1 in the u32 at +8, bits 8..9; BeginFastPaletteFade) steps every palette's colours
	// toward or from white or black, its kind in bits 0..5 (0 in from white, 1 out to white, 2 in from black,
	// 3 out to black), y counting 31 down to 0 and its colour field unused: on the 0..16 scale, half of y for
	// a fade in, half of 31 - y for a fade out.
	int32_t word8 = getInt(b, at + 8);
	if (active && (kt_shr(word8, 8) & 3) == FAST_FADE) {
		int64_t y = (word >> 6) & 0x1F;
		int32_t kind = word8 & 0x3F;
		int64_t level = ((kind == 1 || kind == 3 ? 31 - y : y) + 1) / 2;
		int64_t white = kind <= 1 ? 0x7FFFLL : 0LL;
		return MenuFade_ofFade(0x80000000LL | (white << 16) | (level << 6), one, NULL);
	}
	// A hardware fade (mode 2, BeginHardwarePaletteFade: Ruby / Sapphire's summary screen and the battle's way back
	// from a menu) darkens or brightens with BLDY, palette RAM untouched: the u32 at +0 is the BLDCNT it set (its
	// effect in bits 6..7: 2 brighter, 3 darker), y the BLDY level on the 0..16 scale.
	if (active && (kt_shr(word8, 8) & 3) == HARDWARE_FADE) {
		int64_t y = (word >> 6) & 0x1F;
		int64_t white = ((selected >> 6) & 3) == 2 ? 0x7FFFLL : 0LL;
		return MenuFade_ofFade(0x80000000LL | (white << 16) | (y << 6), one, NULL);
	}
	bool counts;
	if (selected == -1) {
		counts = true;
	} else if (selected == 0) {
		// the fade's last frames (it clears the field a little before it stops); in a battle a move's fade of some
		// palettes ends this way too
		counts = active && !allPalettes;
	} else {
		counts = !allPalettes;
	}
	int64_t fade4 = counts ? word : 0;
	return MenuFade_ofFade(fade4, paletteColor, (void*) b);
}

struct MenuFade MenuFade_ofFade(int64_t fade, int32_t (*palette)(void* context, int32_t i), void* context) {
	int32_t y = MenuFade_amount(fade);
	if (y > 0) {
		return (struct MenuFade) { y, MenuFade_color(fade) == 0x7FFF };
	}
	for (int32_t i = 0; i < Snapshot_PALETTE_SIZE / 2; ++i) {
		if (palette(context, i) != 0) {
			return MenuFade_CLEAR;
		}
	}
	return (struct MenuFade) { MenuFade_FULL, false };
}

/* (fade4 shr 6) and 0x1F, (fade4 shr 16) and 0x7FFF: masked, the arithmetic shift of the Long is the logical one. */
int32_t MenuFade_amount(int64_t fade4) {
	int32_t y = (int32_t) (((uint64_t) fade4 >> 6) & 0x1F);
	return y > MenuFade_FULL ? MenuFade_FULL : y; /* coerceAtMost(FULL) */
}

int32_t MenuFade_color(int64_t fade4) {
	return (int32_t) (((uint64_t) fade4 >> 16) & 0x7FFF);
}

/* fun wide(v) = (v shl 3) or (v shr 2), on Int */
static uint32_t wide(int32_t v) {
	return ((uint32_t) v << 3) | (uint32_t) kt_shr(v, 2);
}

void MenuFade_apply(const uint32_t* pixels, int32_t size, int32_t amount, int32_t color, uint32_t* out) {
	if (amount <= 0) {
		if (out != pixels) {
			memcpy(out, pixels, (size_t) size * sizeof(uint32_t)); /* pixels.copyInto(out) */
		}
		return;
	}
	int32_t tr = color & 31;
	int32_t tg = kt_shr(color, 5) & 31;
	int32_t tb = kt_shr(color, 10) & 31;
	for (int32_t i = 0; i < size; ++i) {
		uint32_t p = pixels[i];
		int32_t r = (int32_t) ((p >> 19) & 31);
		int32_t g = (int32_t) ((p >> 11) & 31);
		int32_t b = (int32_t) ((p >> 3) & 31);
		/* (t - c) * amount multiplied as unsigned: Int's wrap-around for any amount, no C undefined behaviour */
		int32_t nr = r + kt_shr((int32_t) ((uint32_t) (tr - r) * (uint32_t) amount), 4);
		int32_t ng = g + kt_shr((int32_t) ((uint32_t) (tg - g) * (uint32_t) amount), 4);
		int32_t nb = b + kt_shr((int32_t) ((uint32_t) (tb - b) * (uint32_t) amount), 4);
		out[i] = (p & 0xFF000000u) | (wide(nr) << 16) | (wide(ng) << 8) | wide(nb);
	}
}
