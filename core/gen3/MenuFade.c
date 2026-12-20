/* MenuFade.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/MenuFade.kt (the comments are in MenuFade.h).
 * Step D's part: amount, color and apply; the rest comes with step F. */
#include "MenuFade.h"

#include "kotlin.h"

#include <string.h>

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
