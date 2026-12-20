/* MenuFadePixelTest.c: app/src/test/java/com/khumam/gbaduo/gen3/MenuFadePixelTest.kt translated.
 *
 * Ported in step D: 2 of its 3 tests, the two that check MenuFade.apply (the Bag's fade). Their inputs (colours, odd)
 * are generated here as the Kotlin generates them, and compared with the Kotlin's (its Reference line of each input).
 * Step E (which brought MenuFade's data class) ported the third, theOverlayIsBlackOrWhiteAtTheLevelsAlpha. */
#include "t.h"

#include "MenuFade.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * The fade as pixels (docs/rewrite-spec.md 8.1: the other tests check it as a level only). [MenuFade.apply] is the
 * Bag's fade, the game's own palette blend on a built picture: checked here on every colour the game can show, at every
 * amount. The battle picture, the party menu and the black screen fade by [MenuFade.paint] instead, an Android drawing
 * call (Canvas.drawColor of [MenuFade.overlay]) no JVM test can run: only the colour it lays over the picture is
 * checked here. With GEN3_REFERENCE set, the inputs and every faded picture are written for the C translation
 * ([Reference]).
 */

/* the companion */
#define COLOURS_W 256
#define COLOURS_H 128
#define ODD_W 64
#define ODD_H 64

static int32_t wide(int32_t v) {
	return (v << 3) | (v >> 2); /* v is a channel, 0..255: no negative shift */
}

/** A BGR555 colour as mGBA shows it: each 5-bit channel widened to 8 bits, opaque. */
static uint32_t shown(int32_t c) {
	return 0xFF000000u | (uint32_t) wide(c & 31) << 16 | (uint32_t) wide((c >> 5) & 31) << 8 |
	       (uint32_t) wide((c >> 10) & 31);
}

/** Every colour the game can show, 256 x 128: pixel i is the BGR555 colour i. */
static uint32_t* colours(void) {
	uint32_t* out = t_alloc(COLOURS_W * COLOURS_H * sizeof(uint32_t));
	for (int32_t it = 0; it < COLOURS_W * COLOURS_H; ++it) {
		out[it] = shown(it);
	}
	return out;
}

/**
 * Pixels no game picture has, 64 x 64: any alpha, channels that are not widened 5-bit values (a fixed sequence:
 * x = x * 1664525 + 1013904223 from 0x2026, one value a pixel).
 */
static uint32_t* odd(void) {
	uint32_t* out = t_alloc(ODD_W * ODD_H * sizeof(uint32_t));
	uint32_t x = 0x2026; /* Int arithmetic: wraps, as uint32_t */
	for (int32_t i = 0; i < ODD_W * ODD_H; ++i) {
		x = x * 1664525u + 1013904223u;
		out[i] = x;
	}
	return out;
}

static void channels(uint32_t p, int32_t* out) {
	out[0] = (int32_t) ((p >> 16) & 255);
	out[1] = (int32_t) ((p >> 8) & 255);
	out[2] = (int32_t) (p & 255);
}

/* must(ok) { what }: a failure with the message */
#define must(ok, ...) \
	do { \
		if (!(ok)) { \
			FAIL(__VA_ARGS__); \
		} \
	} while (0)

static const struct {
	const char* first;
	int32_t second;
} targets[] = { { "black", 0 }, { "white", 0x7FFF }, { "colour_1234", 0x1234 } };
#define TARGETS 3

static int32_t min_int(int32_t a, int32_t b) {
	return a < b ? a : b;
}

static int32_t max_int(int32_t a, int32_t b) {
	return a > b ? a : b;
}

TEST(everyColourFadesAsTheGameBlendsIt) {
	const int32_t size = COLOURS_W * COLOURS_H;
	uint32_t* c = colours();
	expect_picture("MenuFadePixelTest/everyColourFadesAsTheGameBlendsIt/any/input", c, COLOURS_W, COLOURS_H);
	for (int t = 0; t < TARGETS; ++t) {
		const char* name = targets[t].first;
		int32_t target = targets[t].second;
		int32_t end[3];
		channels(shown(target), end);
		const uint32_t* before = c;
		for (int32_t amount = 0; amount <= MenuFade_FULL; ++amount) {
			uint32_t* out = t_alloc((size_t) size * sizeof(uint32_t));
			MenuFade_apply(c, size, amount, target, out);
			expect_picture(t_format("MenuFadePixelTest/everyColourFadesAsTheGameBlendsIt/any/to_%s_amount_%02d", name, amount),
			               out, COLOURS_W, COLOURS_H);
			for (int32_t i = 0; i < size; ++i) {
				must(out[i] >> 24 == 0xFF, "to %s, amount %d, colour %d: alpha kept", name, amount, i);
				int32_t from[3];
				int32_t was[3];
				int32_t now[3];
				channels(c[i], from);
				channels(before[i], was);
				channels(out[i], now);
				for (int k = 0; k < 3; ++k) {
					// a colour the game can show, between where it started and the fade's colour, no further from
					// the fade's colour than one step earlier
					must(now[k] == wide(now[k] >> 3), "to %s, amount %d, colour %d: a 5-bit channel", name, amount, i);
					must(now[k] >= min_int(from[k], end[k]) && now[k] <= max_int(from[k], end[k]),
					     "to %s, amount %d, colour %d: between", name, amount, i);
					must(abs(now[k] - end[k]) <= abs(was[k] - end[k]), "to %s, amount %d, colour %d: nearer", name, amount, i);
				}
			}
			if (amount == 0) {
				t_context("to %s: amount 0 is the picture", name);
				ASSERT_EQ_BYTES(c, out, (size_t) size * sizeof(uint32_t));
				t_context(NULL);
			}
			if (amount == MenuFade_FULL) {
				bool all = true; /* out.all { it == shown(target) } */
				for (int32_t i = 0; i < size && all; ++i) {
					all = out[i] == shown(target);
				}
				t_context("to %s: amount 16 is the colour", name);
				ASSERT_TRUE(all);
				t_context(NULL);
			}
			before = out;
		}
	}
	// white, half way to black: 31 + ((0 - 31) * 8 >> 4) = 15 on each channel
	uint32_t* half = t_alloc((size_t) size * sizeof(uint32_t));
	MenuFade_apply(c, size, 8, 0, half);
	ASSERT_EQ_HEX(0xFF7B7B7Bu, half[0x7FFF]);
}

TEST(otherPixelsKeepTheirAlphaAndLandOnGameColours) {
	const int32_t size = ODD_W * ODD_H;
	uint32_t* o = odd();
	expect_picture("MenuFadePixelTest/otherPixelsKeepTheirAlphaAndLandOnGameColours/any/input", o, ODD_W, ODD_H);
	const int32_t amounts[] = { -1, 0, 1, 8, 15, 16 };
	for (int t = 0; t < TARGETS; ++t) {
		const char* name = targets[t].first;
		int32_t target = targets[t].second;
		for (int a = 0; a < 6; ++a) {
			int32_t amount = amounts[a];
			uint32_t* out = t_alloc((size_t) size * sizeof(uint32_t));
			MenuFade_apply(o, size, amount, target, out);
			const char* kase = amount < 0 ? "amount_minus1" : t_format("amount_%02d", amount);
			expect_picture(t_format("MenuFadePixelTest/otherPixelsKeepTheirAlphaAndLandOnGameColours/any/to_%s_%s", name, kase),
			               out, ODD_W, ODD_H);
			if (amount <= 0) {
				t_context("to %s, amount %d: the picture as it is", name, amount);
				ASSERT_EQ_BYTES(o, out, (size_t) size * sizeof(uint32_t));
				t_context(NULL);
				continue;
			}
			for (int32_t i = 0; i < size; ++i) {
				must(out[i] >> 24 == o[i] >> 24, "to %s, amount %d, pixel %d: alpha kept", name, amount, i);
				int32_t ch[3];
				channels(out[i], ch);
				for (int k = 0; k < 3; ++k) {
					must(ch[k] == wide(ch[k] >> 3), "to %s, amount %d, pixel %d: a 5-bit channel", name, amount, i);
				}
			}
		}
	}
}

TEST(theOverlayIsBlackOrWhiteAtTheLevelsAlpha) {
	/* val lines = StringBuilder(): 2 x 17 lines of at most 14 characters */
	char lines[2 * 17 * 16 + 1];
	size_t used = 0;
	lines[0] = '\0';
	const bool whites[] = { false, true };
	for (int w = 0; w < 2; ++w) {
		bool white = whites[w];
		int64_t before = -1;
		for (int32_t level = 0; level <= MenuFade_FULL; ++level) {
			struct MenuFade fade = { level, white };
			uint32_t overlay = MenuFade_overlay(&fade);
			used += (size_t) snprintf(lines + used, sizeof(lines) - used, "%d %d %08X\n", (int) level, white ? 1 : 0,
			                          (unsigned) overlay);
			ASSERT_EQ_HEX(white ? 0xFFFFFF : 0, overlay & 0xFFFFFF);
			int64_t alpha = overlay >> 24;
			t_context("level %d: more than level %d", (int) level, (int) level - 1);
			ASSERT_TRUE(alpha > before);
			t_context(NULL);
			before = alpha;
		}
		struct MenuFade clear = { 0, white };
		struct MenuFade full = { MenuFade_FULL, white };
		ASSERT_EQ_INT(0, MenuFade_overlay(&clear) >> 24);
		ASSERT_EQ_INT(255, MenuFade_overlay(&full) >> 24);
	}
	// "<level> <white> <overlay, ARGB hex>": the colour MenuFade.paint gives Canvas.drawColor
	expect_text("MenuFadePixelTest/theOverlayIsBlackOrWhiteAtTheLevelsAlpha/any/overlays", lines);
}
