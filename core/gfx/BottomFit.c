/* BottomFit.c: translated from app/src/main/java/com/khumam/gbaduo/screens/BottomFit.kt (the comments are in
 * BottomFit.h). */
#include "BottomFit.h"

#include "kotlin.h"

int32_t Placement_width(const struct Placement* placement) {
	return placement->right - placement->left;
}

int32_t Placement_height(const struct Placement* placement) {
	return placement->bottom - placement->top;
}

bool Placement_equals(const struct Placement* a, const struct Placement* b) {
	return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}

static int32_t min_int(int32_t a, int32_t b) {
	return a <= b ? a : b;
}

struct Placement BottomFit_place(int32_t pictureWidth, int32_t pictureHeight, int32_t surfaceWidth, int32_t surfaceHeight,
                                 int32_t scale) {
	if (pictureWidth <= 0 || pictureHeight <= 0 || surfaceWidth <= 0 || surfaceHeight <= 0) {
		return (struct Placement) { 0, 0, 0, 0 };
	}
	int32_t fits = min_int(surfaceWidth / pictureWidth, surfaceHeight / pictureHeight);
	int32_t w;
	int32_t h;
	if (fits >= 1) {
		int32_t s = kt_coerce_in(scale, 1, fits);
		w = pictureWidth * s;
		h = pictureHeight * s;
	} else {
		float shrink = kt_min_float((float) surfaceWidth / (float) pictureWidth, (float) surfaceHeight / (float) pictureHeight);
		w = min_int(surfaceWidth, kt_round_float((float) pictureWidth * shrink));
		h = min_int(surfaceHeight, kt_round_float((float) pictureHeight * shrink));
	}
	int32_t x = (surfaceWidth - w) / 2;
	int32_t y = (surfaceHeight - h) / 2;
	return (struct Placement) { x, y, x + w, y + h };
}

struct Placement BottomFit_placeExact(int32_t pictureWidth, int32_t pictureHeight, int32_t surfaceWidth,
                                      int32_t surfaceHeight, float scale) {
	if (pictureWidth <= 0 || pictureHeight <= 0 || surfaceWidth <= 0 || surfaceHeight <= 0) {
		return (struct Placement) { 0, 0, 0, 0 };
	}
	float maxScale = kt_min_float((float) surfaceWidth / (float) pictureWidth,
	                              (float) surfaceHeight / (float) pictureHeight);
	float s;
	if (maxScale >= 1.0f) {
		s = scale < 1.0f ? 1.0f : scale;
		if (s > maxScale) {
			s = maxScale;
		}
	} else {
		s = maxScale;
	}
	int32_t w = min_int(surfaceWidth, kt_round_float((float) pictureWidth * s));
	int32_t h = min_int(surfaceHeight, kt_round_float((float) pictureHeight * s));
	int32_t x = (surfaceWidth - w) / 2;
	int32_t y = (surfaceHeight - h) / 2;
	return (struct Placement) { x, y, x + w, y + h };
}
