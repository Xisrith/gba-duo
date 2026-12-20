/* CanvasTest.c: the tests of gfx/Canvas.h, the core's stand-in for Android's drawColor and drawBitmap (decision D24).
 * No Kotlin test class: no Kotlin test draws through those calls, so there is no reference; these check the calls
 * themselves on made-up pictures, clipping at every edge included. Step E added drawColorOver (MenuFade.paint's blend):
 * checked against the decision's formula at every level of the fade, black and white. */
#include "t.h"

#include "Canvas.h"
#include "MenuFade.h"

#include <string.h>

/* A picture whose pixel (x, y) is 0xFF000000 | x << 8 | y, so a pixel says where it came from. */
static uint32_t* source(int32_t w, int32_t h) {
	uint32_t* p = t_alloc((size_t) w * h * sizeof(uint32_t));
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w; ++x) {
			p[y * w + x] = 0xFF000000u | (uint32_t) x << 8 | (uint32_t) y;
		}
	}
	return p;
}

/* What drawBitmap must give, pixel by pixel: the source pixel when (x, y) is in the copied part, else `background`. */
static uint32_t expected(int32_t x, int32_t y, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr, int32_t sb,
                         int32_t dl, int32_t dt, uint32_t background) {
	int32_t sx = x - dl + sl;
	int32_t sy = y - dt + st;
	bool in = sx >= sl && sx < sr && sy >= st && sy < sb && sx >= 0 && sx < bw && sy >= 0 && sy < bh;
	return in ? 0xFF000000u | (uint32_t) sx << 8 | (uint32_t) sy : background;
}

static void check(int32_t cw, int32_t ch, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr, int32_t sb,
                  int32_t dl, int32_t dt) {
	const uint32_t background = 0x12345678u;
	/* one spare pixel each side of the canvas: nothing may be written outside it */
	uint32_t* room = t_alloc((size_t) (cw * ch + 2) * sizeof(uint32_t));
	for (int32_t i = 0; i < cw * ch + 2; ++i) {
		room[i] = background;
	}
	struct Canvas c = { room + 1, cw, ch };
	Canvas_drawBitmap(&c, source(bw, bh), bw, bh, sl, st, sr, sb, dl, dt);
	t_context("canvas %dx%d, bitmap %dx%d, src (%d, %d)..(%d, %d) at (%d, %d)", cw, ch, bw, bh, sl, st, sr, sb, dl, dt);
	ASSERT_EQ_HEX(background, room[0]);
	ASSERT_EQ_HEX(background, room[cw * ch + 1]);
	for (int32_t y = 0; y < ch; ++y) {
		for (int32_t x = 0; x < cw; ++x) {
			ASSERT_EQ_HEX(expected(x, y, bw, bh, sl, st, sr, sb, dl, dt, background), c.pixels[y * cw + x]);
		}
	}
	t_context(NULL);
}

TEST(drawColorFillsEveryPixel) {
	uint32_t room[3 * 2 + 2] = { 7, 7, 7, 7, 7, 7, 7, 7 };
	struct Canvas c = { room + 1, 3, 2 };
	Canvas_drawColor(&c, 0xFF000000u);
	ASSERT_EQ_HEX(7, room[0]);
	for (int i = 1; i <= 6; ++i) {
		ASSERT_EQ_HEX(0xFF000000u, room[i]);
	}
	ASSERT_EQ_HEX(7, room[7]);
}

TEST(drawBitmapCopiesARectangleUnscaled) {
	check(20, 10, 8, 6, 0, 0, 8, 6, 3, 2);  /* the whole bitmap inside */
	check(20, 10, 8, 6, 2, 1, 5, 4, 10, 5); /* a part of it */
	check(8, 6, 8, 6, 0, 0, 8, 6, 0, 0);    /* exactly the canvas */
	check(8, 6, 8, 6, 0, 0, 1, 6, 7, 0);    /* one column, on the last one */
}

TEST(drawBitmapIsClippedAtTheCanvasEdges) {
	check(10, 8, 8, 6, 0, 0, 8, 6, -3, 0); /* off the left */
	check(10, 8, 8, 6, 0, 0, 8, 6, 0, -4); /* off the top */
	check(10, 8, 8, 6, 0, 0, 8, 6, 5, 0);  /* off the right */
	check(10, 8, 8, 6, 0, 0, 8, 6, 0, 5);  /* off the bottom */
	check(10, 8, 8, 6, 0, 0, 8, 6, -2, -2);
	check(10, 8, 8, 6, 0, 0, 8, 6, 7, 6);
	check(10, 8, 8, 6, 0, 0, 8, 6, 10, 0);  /* just past the right: nothing */
	check(10, 8, 8, 6, 0, 0, 8, 6, 0, -6);  /* just past the top: nothing */
	check(4, 3, 8, 6, 0, 0, 8, 6, -2, -1);  /* larger than the canvas both ways */
}

TEST(drawBitmapIsClippedAtTheBitmapEdges) {
	check(20, 10, 8, 6, -2, -1, 4, 3, 5, 5); /* a source starting before the bitmap: its part inside, moved along */
	check(20, 10, 8, 6, 5, 3, 12, 9, 0, 0);  /* a source ending past it */
	check(20, 10, 8, 6, 9, 0, 12, 6, 0, 0);  /* wholly outside: nothing */
	check(20, 10, 8, 6, 3, 3, 3, 5, 0, 0);   /* empty */
	check(20, 10, 8, 6, 5, 3, 2, 1, 0, 0);   /* inverted */
}

/* ---- drawColorOver (step E: MenuFade.paint's overlay) ---- */

/* Pixels with every channel value 0..255 in each of red, green and blue, and assorted alphas. */
static uint32_t* blendInput(int32_t n) {
	uint32_t* p = t_alloc((size_t) n * sizeof(uint32_t));
	for (int32_t i = 0; i < n; ++i) {
		uint32_t v = (uint32_t) i & 255;
		p[i] = (uint32_t) (i * 37 & 255) << 24 | v << 16 | (255 - v) << 8 | (v * 7 & 255);
	}
	return p;
}

/* The decision's formula (Canvas.h), worked out on its own: (dst * (255 - a) + src * a + 127) / 255, opaque. */
static uint32_t blended(uint32_t dst, uint32_t color) {
	uint32_t a = color >> 24;
	uint32_t out = 0xFF000000u;
	for (int shift = 0; shift <= 16; shift += 8) {
		uint32_t d = dst >> shift & 255;
		uint32_t s = color >> shift & 255;
		out |= ((d * (255 - a) + s * a + 127) / 255) << shift;
	}
	return out;
}

TEST(drawColorOverBlendsTheFadeAtEveryLevel) {
	const int32_t w = 32;
	const int32_t h = 16; /* 512 pixels: every channel value twice */
	const uint32_t* input = blendInput(w * h);
	for (int white = 0; white <= 1; ++white) {
		for (int32_t level = 0; level <= MenuFade_FULL; ++level) {
			struct MenuFade fade = { level, white != 0 };
			uint32_t color = MenuFade_overlay(&fade);
			uint32_t* room = t_alloc((size_t) (w * h + 2) * sizeof(uint32_t));
			room[0] = 0x12345678u;
			room[w * h + 1] = 0x12345678u;
			memcpy(room + 1, input, (size_t) (w * h) * sizeof(uint32_t));
			struct Canvas c = { room + 1, w, h };
			Canvas_drawColorOver(&c, color);
			t_context("%s, level %d, overlay %08X", white ? "white" : "black", (int) level, (unsigned) color);
			ASSERT_EQ_HEX(0x12345678u, room[0]);
			ASSERT_EQ_HEX(0x12345678u, room[w * h + 1]);
			for (int32_t i = 0; i < w * h; ++i) {
				ASSERT_EQ_HEX(blended(input[i], color), c.pixels[i]);
			}
			if (level == MenuFade_FULL) { /* all the fade's colour */
				ASSERT_EQ_HEX(white ? 0xFFFFFFFFu : 0xFF000000u, c.pixels[0]);
			}
			if (level == 0) { /* the colours as they were, opaque */
				ASSERT_EQ_HEX(input[5] | 0xFF000000u, c.pixels[5]);
			}
			/* MenuFade.paint: the same blend, nothing at all when clear */
			memcpy(room + 1, input, (size_t) (w * h) * sizeof(uint32_t));
			MenuFade_paint(&fade, &c);
			for (int32_t i = 0; i < w * h; ++i) {
				ASSERT_EQ_HEX(level == 0 ? input[i] : blended(input[i], color), c.pixels[i]);
			}
			t_context(NULL);
		}
	}
}

TEST(drawColorOverOnAnEmptyCanvasDrawsNothing) {
	uint32_t room[2] = { 7, 7 };
	struct Canvas none = { room + 1, 0, 5 };
	Canvas_drawColorOver(&none, 0x80FFFFFFu);
	struct Canvas flat = { room + 1, 4, 0 };
	Canvas_drawColorOver(&flat, 0x80FFFFFFu);
	struct Canvas negative = { room + 1, -3, -2 };
	Canvas_drawColorOver(&negative, 0x80FFFFFFu);
	ASSERT_EQ_HEX(7, room[0]);
	ASSERT_EQ_HEX(7, room[1]);
}
