/* Canvas.c: the Android drawing calls in game pixels (the comments are in Canvas.h). */
#include "Canvas.h"

#include <string.h>

void Canvas_drawColor(const struct Canvas* canvas, uint32_t color) {
	int32_t n = canvas->width > 0 && canvas->height > 0 ? canvas->width * canvas->height : 0;
	for (int32_t i = 0; i < n; ++i) {
		canvas->pixels[i] = color;
	}
}

void Canvas_drawColorOver(const struct Canvas* canvas, uint32_t color) {
	int32_t n = canvas->width > 0 && canvas->height > 0 ? canvas->width * canvas->height : 0;
	uint32_t a = color >> 24;
	uint32_t sr = (color >> 16) & 0xFF;
	uint32_t sg = (color >> 8) & 0xFF;
	uint32_t sb = color & 0xFF;
	for (int32_t i = 0; i < n; ++i) {
		uint32_t d = canvas->pixels[i];
		uint32_t r = (((d >> 16) & 0xFF) * (255 - a) + sr * a + 127) / 255;
		uint32_t g = (((d >> 8) & 0xFF) * (255 - a) + sg * a + 127) / 255;
		uint32_t b = ((d & 0xFF) * (255 - a) + sb * a + 127) / 255;
		canvas->pixels[i] = 0xFF000000u | r << 16 | g << 8 | b;
	}
}

void Canvas_drawBitmap(const struct Canvas* canvas, const uint32_t* bitmap, int32_t bitmapWidth, int32_t bitmapHeight,
                       int32_t sl, int32_t st, int32_t sr, int32_t sb, int32_t dl, int32_t dt) {
	// the source inside the bitmap; the destination moves with what is cut off its left and top
	if (sl < 0) {
		dl -= sl;
		sl = 0;
	}
	if (st < 0) {
		dt -= st;
		st = 0;
	}
	if (sr > bitmapWidth) {
		sr = bitmapWidth;
	}
	if (sb > bitmapHeight) {
		sb = bitmapHeight;
	}
	// then inside the canvas
	if (dl < 0) {
		sl -= dl;
		dl = 0;
	}
	if (dt < 0) {
		st -= dt;
		dt = 0;
	}
	if (dl + (sr - sl) > canvas->width) {
		sr = sl + (canvas->width - dl);
	}
	if (dt + (sb - st) > canvas->height) {
		sb = st + (canvas->height - dt);
	}
	if (sr <= sl || sb <= st) {
		return;
	}
	for (int32_t y = st; y < sb; ++y) {
		memcpy(canvas->pixels + (int64_t) (dt + y - st) * canvas->width + dl, bitmap + (int64_t) y * bitmapWidth + sl,
		       (size_t) (sr - sl) * sizeof(uint32_t));
	}
}
