/* BattleBand.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleBand.kt (the comments on the types are
 * in BattleBand.h). The companion's private constants come first here: C needs them before the functions that use
 * them.
 *
 * Where the Kotlin would throw on data no game gives (an index outside an array, a negative take), the C reads 0 or
 * leaves the pixel, each place marked "Kotlin: throws". */
#include "BattleBand.h"

#include <stdlib.h>
#include <string.h>

#define WIDTH BattleBandBuilder_WIDTH
#define ROWS BattleBandBuilder_ROWS
#define TOP_LINES BattleBandBuilder_TOP_LINES
#define LEVEL_UP_WIDTH BattleBandBuilder_LEVEL_UP_WIDTH
#define LEVEL_UP_HEIGHT BattleBandBuilder_LEVEL_UP_HEIGHT
#define rgb BattleBandBuilder_rgb

/* ---- companion object: the private constants ---- */

#define FIRST_ROW 14 // the band is tile rows 14..19 of each 20-row screen of the text box map
static const int32_t USER_FRAME_TILES[] = { 0x12, 0x22 };
static const int32_t CURSOR_TILES[] = { 1, 2 }; // ActionSelectionCreateCursorAt: tiles 1, 2, palette 0

#define LINE_HEIGHT 16
#define TEXT_PAD 3
#define COLUMN_GAP 8
#define WIN_MSG 0
#define WIN_ACTION_PROMPT 1
#define WIN_ACTION_MENU 2
#define WIN_MOVE_NAME_1 3
#define WIN_PP 7
#define WIN_PP_REMAINING 9
#define NEWLINE 0xFE
#define PLACEHOLDER 0xFD
#define CONTROL 0xFC
#define PARAGRAPH 0xFB
#define SCROLL 0xFA
#define EXTRA_SYMBOL 0xF9
#define SLASH 0xBA
#define LEVEL_UP_ROW 15
#define LEVEL_UP_VALUE_X 56
#define LVLUP_FILL 14
#define LVLUP_FG 13
#define LVLUP_SHADOW 15
#define SPACER 0x77

const struct BattleBandBuilderControlArgs BattleBandBuilder_CONTROL_ARGS[] = {
	{ 0x04, 3 }, { 0x07, 0 }, { 0x09, 0 }, { 0x0A, 0 }, { 0x0B, 2 }, { 0x0F, 0 }, { 0x10, 2 },
	{ 0x15, 0 }, { 0x16, 0 }, { 0x17, 0 }, { 0x18, 0 },
};
const int32_t BattleBandBuilder_CONTROL_ARGSSize =
	(int32_t) (sizeof(BattleBandBuilder_CONTROL_ARGS) / sizeof(BattleBandBuilder_CONTROL_ARGS[0]));

bool BattleBandBuilder_CONTROL_ARGSGet(int32_t code, int32_t* value) {
	for (int32_t i = 0; i < BattleBandBuilder_CONTROL_ARGSSize; ++i) {
		if (BattleBandBuilder_CONTROL_ARGS[i].key == code) {
			*value = BattleBandBuilder_CONTROL_ARGS[i].value;
			return true;
		}
	}
	return false;
}

/* CONTROL_ARGS[code] ?: 1 */
static int32_t controlArgs(int32_t code) {
	int32_t n;
	return BattleBandBuilder_CONTROL_ARGSGet(code, &n) ? n : 1;
}

/* list.getOrElse(i) { 0 } */
static int32_t at(struct ByteArray list, int32_t i) {
	return i >= 0 && i < list.size ? list.data[i] : 0;
}

/* colors[i] of an array of size colours. Kotlin: throws outside it; 0 here. */
static int32_t colorAt(const int32_t* colors, int32_t size, int32_t i) {
	return i >= 0 && i < size ? colors[i] : 0;
}

/* kotlin.math.abs(Int): Int.MIN_VALUE stays itself (no C overflow). */
static int32_t absInt(int32_t n) {
	return n >= 0 ? n : (int32_t) (0u - (uint32_t) n);
}

/* ---- BandState ---- */

void BandState_init(struct BandState* state, enum BattleMode mode, int32_t frameType) {
	memset(state, 0, sizeof(*state));
	state->mode = mode;
	state->frameType = frameType;
	state->printed = state->textSize;
}

static bool intsEqual(const int32_t* a, int32_t aSize, const int32_t* b, int32_t bSize) {
	return aSize == bSize && memcmp(a, b, (size_t) aSize * sizeof(*a)) == 0;
}

bool BandState_equals(const struct BandState* a, const struct BandState* b) {
	return a->mode == b->mode && a->frameType == b->frameType && a->textSize == b->textSize &&
	       memcmp(a->text, b->text, (size_t) a->textSize) == 0 && a->printed == b->printed &&
	       a->actionCursor == b->actionCursor && intsEqual(a->moves, a->movesSize, b->moves, b->movesSize) &&
	       a->moveCursor == b->moveCursor && a->pp == b->pp && a->maxPp == b->maxPp && a->moveType == b->moveType &&
	       intsEqual(a->pps, a->ppsSize, b->pps, b->ppsSize) &&
	       intsEqual(a->maxPps, a->maxPpsSize, b->maxPps, b->maxPpsSize) && a->levelUpPage == b->levelUpPage &&
	       intsEqual(a->levelUpStats, a->levelUpStatsSize, b->levelUpStats, b->levelUpStatsSize) &&
	       a->yesNoCursor == b->yesNoCursor;
}

/* state.text as a List */
static struct ByteArray textOf(const struct BandState* state) {
	return (struct ByteArray) { state->text, state->textSize };
}

/* ---- BattleBandBuilder ---- */

bool BattleBandBuilder_init(struct BattleBandBuilder* builder, const struct Gen3Assets* assets,
                            BattleMoveNames moveNames, BattleMoveType moveType, const void* moves) {
	memset(builder, 0, sizeof(*builder));
	builder->tilesCopy = malloc(assets->tiles.size > 0 ? (size_t) assets->tiles.size : 1u);
	if (!builder->tilesCopy) {
		return false;
	}
	builder->assets = assets;
	builder->moveNames = moveNames;
	builder->moveType = moveType;
	builder->moves = moves;
	/* pixels = IntArray(WIDTH * ROWS): zeroed above */
	builder->tilesFrame = -1;
	builder->tiles = assets->tiles;
	BattleButtons_init(&builder->buttons, assets, moveNames, moveType, moves);
	builder->backdrop = rgb(assets->textboxPalette[9]);
	return true;
}

void BattleBandBuilder_free(struct BattleBandBuilder* builder) {
	if (!builder) {
		return;
	}
	free(builder->tilesCopy);
	free(builder);
}

static int32_t useFrame(struct BattleBandBuilder* b, const struct BandState* state);
static const int32_t* palette(struct BattleBandBuilder* b, int32_t frame, const struct BandState* state);
static void drawScreen(struct BattleBandBuilder* b, int32_t screen, const int32_t* palette);
static void putTiles(struct BattleBandBuilder* b, int32_t screen, int32_t tx, int32_t ty, const int32_t* tileIds,
                     int32_t tileIdsSize, const int32_t* palette);
static void printWindow(struct BattleBandBuilder* b, int32_t screen, int32_t window, struct ByteArray text,
                        const int32_t* palette);

/* The Kotlin's `a + b + ...` of Lists of bytes, into b->joined (BattleBandBuilder_JOINED_MAX of room: what does not
 * fit, which no game's strings reach, is left out). */
static struct ByteArray join(struct BattleBandBuilder* b, const struct ByteArray* parts, int32_t count) {
	int32_t size = 0;
	for (int32_t k = 0; k < count; ++k) {
		for (int32_t i = 0; i < parts[k].size && size < BattleBandBuilder_JOINED_MAX; ++i) {
			b->joined[size++] = parts[k].data[i];
		}
	}
	return (struct ByteArray) { b->joined, size };
}

const uint32_t* BattleBandBuilder_build(struct BattleBandBuilder* b, const struct BandState* state) {
	const struct Gen3Assets* assets = b->assets;
	int32_t frame = useFrame(b, state);
	const int32_t* pal = palette(b, frame, state);
	int32_t screen = 0;
	switch (state->mode) {
	case BattleMode_MESSAGE:
	case BattleMode_LEVEL_UP:
	case BattleMode_YES_NO:
		screen = 0;
		break;
	case BattleMode_ACTION:
		screen = 1;
		break;
	case BattleMode_MOVES:
		screen = 2;
		break;
	}
	drawScreen(b, screen, pal);
	switch (state->mode) {
	case BattleMode_MESSAGE:
	case BattleMode_LEVEL_UP:
	case BattleMode_YES_NO: {
		/* state.text.take(state.printed) (Kotlin: throws for a negative count; none here) */
		int32_t take = kt_coerce_in(state->printed, 0, state->textSize);
		int32_t size = BattleBandBuilder_visibleLines((struct ByteArray) { state->text, take }, b->visible);
		printWindow(b, screen, WIN_MSG, (struct ByteArray) { b->visible, size }, pal);
		break;
	}
	case BattleMode_ACTION: {
		printWindow(b, screen, WIN_ACTION_PROMPT, textOf(state), pal);
		printWindow(b, screen, WIN_ACTION_MENU, assets->battleMenu, pal);
		int32_t c = state->actionCursor;
		putTiles(b, screen, 7 * (c & 1) + 16, 35 + (c & 2), CURSOR_TILES, 2, pal);
		break;
	}
	case BattleMode_MOVES: {
		for (int32_t i = 0; i < 4; ++i) {
			int32_t id = i < state->movesSize ? state->moves[i] : 0;
			struct ByteArray parts[] = { assets->dynamicColors, b->moveNames(b->moves, id) };
			printWindow(b, screen, WIN_MOVE_NAME_1 + i, join(b, parts, 2), pal);
		}
		printWindow(b, screen, WIN_PP, assets->ppLabel, pal);
		uint8_t pp[2];
		uint8_t maxPp[2];
		static const uint8_t slash[] = { SLASH };
		BattleBandBuilder_number2Pad(state->pp, assets->numberPad, pp);
		BattleBandBuilder_number2Pad(state->maxPp, assets->numberPad, maxPp);
		struct ByteArray remaining[] = { { pp, 2 }, { slash, 1 }, { maxPp, 2 } };
		printWindow(b, screen, WIN_PP_REMAINING, join(b, remaining, 3), pal);
		static const uint8_t font[] = { 0xFC, 0x06, 0x01 };
		struct ByteArray typeName = state->moveType >= 0 && state->moveType < Gen3Assets_TYPES
		                                ? assets->typeNames[state->moveType]
		                                : (struct ByteArray) { NULL, 0 };
		struct ByteArray type[] = { assets->typeLabel, { font, 3 }, assets->dynamicColors, typeName };
		printWindow(b, screen, assets->typeWindow, join(b, type, 4), pal);
		int32_t c = state->moveCursor;
		putTiles(b, screen, 9 * (c & 1) + 1, 55 + (c & 2), CURSOR_TILES, 2, pal);
		break;
	}
	}
	return b->pixels;
}

static int32_t useFrame(struct BattleBandBuilder* b, const struct BandState* state) {
	const struct Gen3Assets* assets = b->assets;
	int32_t frame = kt_coerce_in(state->frameType, 0, assets->frameTilesSize - 1);
	if (frame != b->tilesFrame) {
		// LoadUserWindowGfx(2, 0x12 / 0x22, palette 1): the player's frame replaces these tiles in battle.
		memcpy(b->tilesCopy, assets->tiles.data, (size_t) assets->tiles.size);
		for (size_t k = 0; k < sizeof(USER_FRAME_TILES) / sizeof(USER_FRAME_TILES[0]); ++k) {
			int32_t start = USER_FRAME_TILES[k];
			const struct ByteArray* f = &assets->frameTiles[frame];
			if (start * 32 + f->size <= assets->tiles.size) { /* Kotlin: copyInto throws past the end */
				memcpy(b->tilesCopy + start * 32, f->data, (size_t) f->size);
			}
		}
		b->tiles = (struct ByteArray) { b->tilesCopy, assets->tiles.size };
		b->tilesFrame = frame;
	}
	return frame;
}

// ---- The bottom screen's own text layout, in the game's fonts and colours -------------------------------

/** A font and the colours to draw it in, from one of the game's battle windows. */
struct Ink {
	const struct Gen3Font* font;
	uint32_t bank[16];
	int32_t fg;
	int32_t shadow;
	uint32_t fill;
	int32_t letterSpacing;
	int32_t lineHeight;
};

/** [fontWindow]'s font with [colorWindow]'s colours (its palette bank, foreground, shadow and fill). */
static struct Ink ink(const struct BattleBandBuilder* b, int32_t fontWindow, int32_t colorWindow,
                      const int32_t* palette) {
	const struct Gen3Assets* assets = b->assets;
	const struct WindowText* style = &assets->texts[fontWindow];
	const struct WindowText* colors = &assets->texts[colorWindow];
	int32_t base = assets->templates[colorWindow].palette * 16;
	struct Ink r;
	for (int32_t it = 0; it < 16; ++it) {
		r.bank[it] = rgb(colorAt(palette, 16 * 16, base + it));
	}
	const struct Gen3Font* font = Gen3Assets_fontsGet(assets, style->font);
	r.font = font ? font : &assets->fonts[0].value;
	r.fg = colors->fg;
	r.shadow = colors->shadow;
	r.fill = r.bank[colors->fill & 0xF];
	r.letterSpacing = style->letterSpacing;
	int32_t height = r.font->height + style->lineSpacing;
	r.lineHeight = LINE_HEIGHT >= height ? LINE_HEIGHT : height;
	return r;
}

/* ink.bank[i] (Kotlin: throws outside it; 0 here) */
static uint32_t bankAt(const struct Ink* ink, int32_t i) {
	return i >= 0 && i < 16 ? ink->bank[i] : 0;
}

/**
 * Greedy word wrap of [text] [from]..[to] to [width] game pixels in [ink]'s font. The game's own line breaks inside
 * a paragraph become spaces (the bottom screen is wider than its window); colour codes carry on.
 * C: the List<List<Placed>> is b->placed, the lines one after another, line k ending at b->lineEnds[k] (starting at
 * the end of the one before, or 0); returns the number of lines. A word's glyphs wait in b->word.
 */
static int32_t wrap(struct BattleBandBuilder* b, struct ByteArray text, int32_t from, int32_t to, const struct Ink* ink,
                    int32_t width) {
	int32_t lines = 0;     /* lines.size */
	int32_t count = 0;     /* the Placed so far: line is placed[lineStart until count] */
	int32_t lineStart = 0;
	int32_t lineWidth = 0;
	int32_t fg = ink->fg;
	int32_t shadow = ink->shadow;
	int32_t space = Gen3Font_width(ink->font, 0x00) + ink->letterSpacing;
	int32_t i = from;
	while (i < to) {
		// One word: glyphs up to the next space or break.
		int32_t wordSize = 0; /* word (index, glyph) and colors (fg, shadow), here one list */
		int32_t wordWidth = 0;
		while (i < to) {
			int32_t c = text.data[i];
			if (c == 0x00 || c == NEWLINE || c == SCROLL || c == PARAGRAPH) {
				break;
			}
			if (c == CONTROL) {
				int32_t code = at(text, i + 1);
				/* arg(k) = text.getOrElse(i + 2 + k) { 0 } */
				switch (code) {
				case 0x01:
					fg = at(text, i + 2);
					break;
				case 0x03:
					shadow = at(text, i + 2);
					break;
				case 0x04:
					fg = at(text, i + 2);
					shadow = at(text, i + 2 + 2);
					break;
				}
				i += 2 + controlArgs(code);
				continue;
			}
			if (c == PLACEHOLDER) {
				i += 2;
				continue;
			}
			b->word[wordSize++] = (struct BattleBandBuilder_Placed) { i, c, 0, fg, shadow };
			wordWidth += Gen3Font_width(ink->font, c) + ink->letterSpacing;
			i++;
		}
		if (wordSize > 0) {
			int32_t gap = count == lineStart ? 0 : space;
			if (count != lineStart && lineWidth + gap + wordWidth > width) {
				b->lineEnds[lines++] = count; /* lines.add(line); line = ArrayList() */
				lineStart = count;
				lineWidth = 0;
			}
			int32_t x = lineWidth + (count == lineStart ? 0 : space);
			for (int32_t k = 0; k < wordSize; ++k) {
				const struct BattleBandBuilder_Placed* g = &b->word[k];
				int32_t w = Gen3Font_width(ink->font, g->glyph) + ink->letterSpacing;
				if (x + w > width && count != lineStart) { // a word longer than the line: break it
					b->lineEnds[lines++] = count;
					lineStart = count;
					x = 0;
				}
				b->placed[count++] = (struct BattleBandBuilder_Placed) { g->index, g->glyph, x, g->fg, g->shadow };
				x += w;
			}
			lineWidth = x;
		}
		if (i < to) {
			i++; // the separator
		}
	}
	if (count != lineStart || lines == 0) {
		b->lineEnds[lines++] = count;
	}
	return lines;
}

/* Line k of the last wrap: b->placed[*start until end]. */
static int32_t lineStartOf(const struct BattleBandBuilder* b, int32_t k) {
	return k == 0 ? 0 : b->lineEnds[k - 1];
}

/* drawGlyph(block, bw, bh, ink, p, x0, y0), fg and shadow at their defaults: ink.bank[p.fg], ink.bank[p.shadow]. */
static void drawGlyph(uint32_t* block, int32_t bw, int32_t bh, const struct Ink* ink,
                      const struct BattleBandBuilder_Placed* p, int32_t x0, int32_t y0) {
	uint32_t fg = bankAt(ink, p->fg);
	uint32_t shadow = bankAt(ink, p->shadow);
	for (int32_t gy = 0; gy < 16; ++gy) {
		for (int32_t gx = 0; gx < Gen3Font_width(ink->font, p->glyph); ++gx) {
			int32_t v = Gen3Font_pixel(ink->font, p->glyph, gx, gy);
			if (v != 1 && v != 2) {
				continue;
			}
			int32_t x = x0 + p->x + gx;
			int32_t y = y0 + gy;
			if (x >= 0 && x < bw && y >= 0 && y < bh) {
				block[y * bw + x] = v == 1 ? fg : shadow;
			}
		}
	}
}

/** The top box's text for [state] and how much of it the game has printed. C: the Pair's printed (the text is
 * state's). */
static int32_t topSource(const struct BandState* state) {
	return kt_coerce_in(state->printed, 0, state->textSize);
}

static struct Ink topInk(const struct BattleBandBuilder* b, const int32_t* palette) {
	return ink(b, WIN_MSG, WIN_MSG, palette);
}

int32_t BattleBandBuilder_topLineCount(struct BattleBandBuilder* b, const struct BandState* state, int32_t width) {
	const int32_t* pal = palette(b, useFrame(b, state), state);
	struct ByteArray text = textOf(state);
	struct Ink topInk_ = topInk(b, pal);
	return wrap(b, text, 0, text.size, &topInk_, width - 2 * TEXT_PAD);
}

struct BattleBandBuilder_TextBlock BattleBandBuilder_topText(struct BattleBandBuilder* b,
                                                             const struct BandState* state, int32_t width,
                                                             int32_t height, uint32_t* pixels) {
	const int32_t* pal = palette(b, useFrame(b, state), state);
	struct Ink ink_ = topInk(b, pal);
	uint32_t* block = pixels;
	for (int32_t it = 0; it < width * height; ++it) {
		block[it] = ink_.fill;
	}
	struct ByteArray text = textOf(state);
	int32_t printed = topSource(state);
	if (printed > 0) {
		int32_t last = printed - 1;
		// A paragraph mark just printed is the game waiting for A with the paragraph still up: it starts over
		// only once the next one prints.
		int32_t start = 0;
		for (int32_t it = last - 1; it >= 0; --it) {
			if (text.data[it] == PARAGRAPH) {
				start = it + 1;
				break;
			}
		}
		int32_t end = text.size;
		for (int32_t it = start; it < text.size; ++it) {
			if (text.data[it] == PARAGRAPH) {
				end = it;
				break;
			}
		}
		int32_t lines = wrap(b, text, start, end, &ink_, width - 2 * TEXT_PAD);
		int32_t shown = TOP_LINES;
		/* lines.indexOfLast { line -> line.any { it.index <= last } }.coerceAtLeast(0) */
		int32_t reached = -1;
		for (int32_t k = lines - 1; k >= 0 && reached < 0; --k) {
			for (int32_t p = lineStartOf(b, k); p < b->lineEnds[k]; ++p) {
				if (b->placed[p].index <= last) {
					reached = k;
					break;
				}
			}
		}
		if (reached < 0) {
			reached = 0;
		}
		int32_t first = reached >= shown ? reached - (shown - 1) : 0;
		int32_t y0 = (height - shown * ink_.lineHeight) / 2;
		for (int32_t k = 0; k < shown; ++k) {
			if (first + k >= lines) {
				break; /* lines.getOrNull(first + k) ?: break */
			}
			for (int32_t p = lineStartOf(b, first + k); p < b->lineEnds[first + k]; ++p) {
				if (b->placed[p].index < printed) {
					drawGlyph(block, width, height, &ink_, &b->placed[p], TEXT_PAD, y0 + k * ink_.lineHeight);
				}
			}
		}
	}
	return (struct BattleBandBuilder_TextBlock) { width, height, block };
}

// ---- The level-up window ---------------------------------------------------------------------------------

/** The level-up window's colours: palette 5's TEXT_DYNAMIC_COLOR_5 / _4 / _6 (fill, letters, shadow). */
static uint32_t levelUpColor(const struct BattleBandBuilder* b, int32_t index) {
	return rgb(b->assets->windowTextPalette[index]);
}

/**
 * A string as the game's text printer runs it in [font], with no letter spacing (as the level-up window prints):
 * font changes (FC 06) and extra symbols (F9 n, glyph 0x100 + n) applied; its width in pixels. Drawn at ([x0],
 * [y0]) into [block] when given.
 * C: block NULL (its default) for none; bw, bh, x0, y0, fg and shadow are then 0, their defaults.
 */
static int32_t run(const struct BattleBandBuilder* b, struct ByteArray text, int32_t font, uint32_t* block, int32_t bw,
                   int32_t bh, int32_t x0, int32_t y0, uint32_t fg, uint32_t shadow) {
	const struct Gen3Assets* assets = b->assets;
	const struct Gen3Font* f = Gen3Assets_fontsGet(assets, font);
	if (!f) {
		f = &assets->fonts[0].value;
	}
	int32_t x = 0;
	int32_t i = 0;
	while (i < text.size) {
		int32_t c = text.data[i++];
		switch (c) {
		case CONTROL: {
			int32_t code = at(text, i);
			if (code == 0x06) {
				const struct Gen3Font* changed = Gen3Assets_fontsGet(assets, at(text, i + 1));
				if (changed) {
					f = changed;
				}
			}
			i += 1 + controlArgs(code);
			continue;
		}
		case PLACEHOLDER:
			i++;
			continue;
		case NEWLINE:
		case PARAGRAPH:
		case SCROLL:
			continue;
		case EXTRA_SYMBOL:
			c = 0x100 | at(text, i++);
			break;
		}
		if (block != NULL) {
			for (int32_t gy = 0; gy < 16; ++gy) {
				for (int32_t gx = 0; gx < Gen3Font_width(f, c); ++gx) {
					int32_t v = Gen3Font_pixel(f, c, gx, gy);
					if (v != 1 && v != 2) {
						continue;
					}
					int32_t px = x0 + x + gx;
					int32_t py = y0 + gy;
					if (px >= 0 && px < bw && py >= 0 && py < bh) {
						block[py * bw + px] = v == 1 ? fg : shadow;
					}
				}
			}
		}
		x += Gen3Font_width(f, c);
	}
	return x;
}

/* run(text, font): the width alone, block and the rest at their defaults. */
static int32_t runWidth(const struct BattleBandBuilder* b, struct ByteArray text, int32_t font) {
	return run(b, text, font, NULL, 0, 0, 0, 0, 0, 0);
}

/* C: room for digits(n): an Int's 11 characters at most ("-2147483648"). */
#define DIGITS_MAX 11

/** A number in the game's digits (ConvertIntToDecimalStringN, left-aligned). C: into out. */
static struct ByteArray digits(int32_t n, uint8_t out[DIGITS_MAX]) {
	/* n.toString().map { 0xA1 + (it - '0') }: '-' gives 0xA1 + ('-' - '0'), as the Kotlin's map does */
	char s[DIGITS_MAX];
	int32_t size = 0;
	int64_t v = n < 0 ? -(int64_t) n : n;
	do {
		s[size++] = (char) ('0' + v % 10);
		v /= 10;
	} while (v > 0);
	if (n < 0) {
		s[size++] = '-';
	}
	for (int32_t k = 0; k < size; ++k) {
		out[k] = (uint8_t) (0xA1 + (s[size - 1 - k] - '0'));
	}
	return (struct ByteArray) { out, size };
}

/** What the window writes after a stat's name: page 1 the sign and the gain, page 2 the new stat.
 * C: the Pair into sign and number (number's bytes in numberBytes). */
static void levelUpValue(const struct BattleBandBuilder* b, const struct BandState* state, int32_t i,
                         struct ByteArray* sign, struct ByteArray* number, uint8_t numberBytes[DIGITS_MAX]) {
	int32_t n = i >= 0 && i < state->levelUpStatsSize ? state->levelUpStats[i] : 0;
	if (state->levelUpPage == 2) {
		*sign = (struct ByteArray) { NULL, 0 };
		*number = digits(n, numberBytes);
	} else {
		*sign = n >= 0 ? b->assets->levelUpPlus : b->assets->levelUpMinus;
		*number = digits(absInt(n), numberBytes);
	}
}

struct BattleBandBuilder_TextBlock BattleBandBuilder_levelUpWindow(const struct BattleBandBuilder* b,
                                                                   const struct BandState* state, uint32_t* pixels) {
	const struct Gen3Assets* assets = b->assets;
	int32_t w = LEVEL_UP_WIDTH;
	int32_t h = LEVEL_UP_HEIGHT;
	uint32_t* block = pixels;
	uint32_t fill = levelUpColor(b, LVLUP_FILL);
	for (int32_t it = 0; it < w * h; ++it) {
		block[it] = fill;
	}
	uint32_t fg = levelUpColor(b, LVLUP_FG);
	uint32_t shadow = levelUpColor(b, LVLUP_SHADOW);
	int32_t font = assets->normalFont;
	for (int32_t i = 0; i < 6; ++i) {
		int32_t y = i * LEVEL_UP_ROW;
		run(b, assets->levelUpStatNames[i], font, block, w, h, 0, y, fg, shadow);
		struct ByteArray sign;
		struct ByteArray number;
		uint8_t numberBytes[DIGITS_MAX];
		levelUpValue(b, state, i, &sign, &number, numberBytes);
		int32_t n = i < state->levelUpStatsSize ? state->levelUpStats[i] : 0;
		if (state->levelUpPage == 2) {
			run(b, number, font, block, w, h, LEVEL_UP_VALUE_X + 6 * (4 - number.size), y, fg, shadow);
		} else {
			run(b, sign, font, block, w, h, LEVEL_UP_VALUE_X, y, fg, shadow);
			bool oneDigit = absInt(n) <= 9;
			if (assets->levelUpGainSpaced) {
				/* listOf(0x00) + number */
				uint8_t spaced[1 + DIGITS_MAX];
				spaced[0] = 0x00;
				memcpy(spaced + 1, number.data, (size_t) number.size);
				run(b, (struct ByteArray) { spaced, 1 + number.size }, font, block, w, h,
				    LEVEL_UP_VALUE_X + (oneDigit ? 12 : 6), y, fg, shadow);
			} else {
				run(b, number, font, block, w, h, LEVEL_UP_VALUE_X + (oneDigit ? 18 : 12), y, fg, shadow);
			}
		}
	}
	return (struct BattleBandBuilder_TextBlock) { w, h, block };
}

static int32_t levelUpValueWidth(const struct BattleBandBuilder* b);

void BattleBandBuilder_levelUpSize(const struct BattleBandBuilder* b, int32_t* width, int32_t* height) {
	const struct Gen3Assets* assets = b->assets;
	int32_t font = assets->normalFont;
	/* assets.levelUpStatNames.maxOf { run(it, font) } */
	int32_t names = runWidth(b, assets->levelUpStatNames[0], font);
	for (int32_t i = 1; i < Gen3Assets_STAT_NAMES; ++i) {
		int32_t w = runWidth(b, assets->levelUpStatNames[i], font);
		if (w > names) {
			names = w;
		}
	}
	*width = names + COLUMN_GAP + levelUpValueWidth(b);
	*height = 6 * LEVEL_UP_ROW;
}

static int32_t levelUpValueWidth(const struct BattleBandBuilder* b) {
	const struct Gen3Assets* assets = b->assets;
	int32_t font = assets->normalFont;
	uint8_t bytes[DIGITS_MAX];
	int32_t plus = runWidth(b, assets->levelUpPlus, font);
	int32_t minus = runWidth(b, assets->levelUpMinus, font);
	int32_t gain = (plus >= minus ? plus : minus) + runWidth(b, digits(99, bytes), font);
	static const uint8_t space[] = { 0x00 };
	int32_t spaced = gain + runWidth(b, (struct ByteArray) { space, 1 }, font);
	int32_t wide = runWidth(b, digits(999, bytes), font);
	return spaced >= wide ? spaced : wide;
}

struct BattleBandBuilder_TextBlock BattleBandBuilder_levelUpPanel(struct BattleBandBuilder* b,
                                                                  const struct BandState* state, int32_t width,
                                                                  int32_t height, uint32_t* pixels) {
	const struct Gen3Assets* assets = b->assets;
	const int32_t* pal = palette(b, useFrame(b, state), state);
	struct Ink menu = ink(b, WIN_ACTION_MENU, WIN_ACTION_MENU, pal);
	uint32_t* block = pixels;
	for (int32_t it = 0; it < width * height; ++it) {
		block[it] = menu.fill;
	}
	uint32_t fg = levelUpColor(b, LVLUP_FG);
	uint32_t shadow = levelUpColor(b, LVLUP_SHADOW);
	int32_t font = assets->normalFont;
	int32_t natural;
	int32_t naturalH;
	BattleBandBuilder_levelUpSize(b, &natural, &naturalH);
	int32_t x0 = (width - natural) / 2;
	int32_t y0 = (height - naturalH) / 2;
	int32_t valueRight = x0 + natural;
	int32_t valueLeft = valueRight - levelUpValueWidth(b);
	for (int32_t i = 0; i < 6; ++i) {
		int32_t y = y0 + i * LEVEL_UP_ROW;
		run(b, assets->levelUpStatNames[i], font, block, width, height, x0, y, fg, shadow);
		struct ByteArray sign;
		struct ByteArray number;
		uint8_t numberBytes[DIGITS_MAX];
		levelUpValue(b, state, i, &sign, &number, numberBytes);
		if (sign.size > 0) {
			run(b, sign, font, block, width, height, valueLeft, y, fg, shadow);
		}
		run(b, number, font, block, width, height, valueRight - runWidth(b, number, font), y, fg, shadow);
	}
	return (struct BattleBandBuilder_TextBlock) { width, height, block };
}

/** Banks 0 (text box), 1 (the player's frame), 5 (the menus' text, with the PP colours for the chosen move).
 * C: into b->palette (IntArray(16 * 16), made again on each call). */
static const int32_t* palette(struct BattleBandBuilder* b, int32_t frame, const struct BandState* state) {
	const struct Gen3Assets* assets = b->assets;
	int32_t* p = b->palette;
	memset(p, 0, sizeof(b->palette));
	memcpy(p, assets->textboxPalette, 16 * sizeof(*p));
	memcpy(p + 16, assets->framePalettes[frame], 16 * sizeof(*p));
	memcpy(p + 5 * 16, assets->windowTextPalette, 16 * sizeof(*p));
	if (state->mode == BattleMode_MOVES && assets->hasPpPalette) {
		int32_t s = BattleBandBuilder_ppState(state->pp, state->maxPp);
		p[5 * 16 + 12] = colorAt(assets->ppPalette, 16, s * 2);
		p[5 * 16 + 11] = colorAt(assets->ppPalette, 16, s * 2 + 1);
	}
	return p;
}

static void drawTile(struct BattleBandBuilder* b, int32_t entry, int32_t px, int32_t py, const int32_t* palette);

static void drawScreen(struct BattleBandBuilder* b, int32_t screen, const int32_t* palette) {
	for (int32_t ty = 0; ty < 6; ++ty) {
		for (int32_t tx = 0; tx < 30; ++tx) {
			int32_t entry = b->assets->tilemap[(screen * 20 + FIRST_ROW + ty) * 32 + tx];
			drawTile(b, entry, tx * 8, ty * 8, palette);
		}
	}
}

static void drawTile(struct BattleBandBuilder* b, int32_t entry, int32_t px, int32_t py, const int32_t* palette) {
	int32_t tile = entry & 0x3FF;
	bool hflip = (entry & 0x400) != 0;
	bool vflip = (entry & 0x800) != 0;
	int32_t bank = (entry >> 12) & 0xF;
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			int32_t sx = hflip ? 7 - x : x;
			int32_t sy = vflip ? 7 - y : y;
			int32_t o = tile * 32 + sy * 4 + sx / 2;
			int32_t index = o < b->tiles.size ? kt_shr((int8_t) b->tiles.data[o], 4 * (sx & 1)) & 0xF : 0;
			int32_t yy = py + y;
			int32_t to = yy * WIDTH + px + x;
			if (yy >= 0 && yy < ROWS && to >= 0 && to < WIDTH * ROWS) { /* Kotlin: throws outside the array */
				b->pixels[to] = index == 0 ? b->backdrop : rgb(palette[bank * 16 + index]);
			}
		}
	}
}

static void putTiles(struct BattleBandBuilder* b, int32_t screen, int32_t tx, int32_t ty, const int32_t* tileIds,
                     int32_t tileIdsSize, const int32_t* palette) {
	for (int32_t k = 0; k < tileIdsSize; ++k) {
		drawTile(b, tileIds[k], tx * 8, (ty + k - (screen * 20 + FIRST_ROW)) * 8, palette);
	}
}

/** The game's text printer, for one window: fill it, then the glyphs with its colours, control codes applied. */
static void printWindow(struct BattleBandBuilder* b, int32_t screen, int32_t window, struct ByteArray text,
                        const int32_t* palette) {
	const struct Gen3Assets* assets = b->assets;
	const struct WindowTemplate* t = &assets->templates[window];
	const struct WindowText* style = &assets->texts[window];
	int32_t left = t->left * 8;
	int32_t top = (t->top - (screen * 20 + FIRST_ROW)) * 8;
	int32_t w = t->width * 8;
	int32_t h = t->height * 8;
	int32_t bank = t->palette * 16;
	uint32_t fill = rgb(colorAt(palette, 16 * 16, bank + (style->fill & 0xF)));
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w; ++x) {
			int32_t yy = top + y;
			if (yy >= 0 && yy < ROWS && left + x < WIDTH) {
				b->pixels[yy * WIDTH + left + x] = fill;
			}
		}
	}
	const struct Gen3Font* font = Gen3Assets_fontsGet(assets, style->font);
	if (!font) {
		return;
	}
	int32_t fg = style->fg;
	int32_t shadow = style->shadow;
	int32_t x = style->x;
	int32_t y = style->y;
	int32_t i = 0;
	while (i < text.size) {
		int32_t c = text.data[i++];
		switch (c) {
		case NEWLINE:
			x = style->x;
			y += font->height + style->lineSpacing;
			break;
		case PLACEHOLDER:
			i++;
			break;
		case CONTROL: {
			int32_t code = at(text, i);
			/* arg(k) = text.getOrElse(i + 1 + k) { 0 } */
			switch (code) {
			case 0x01:
				fg = at(text, i + 1);
				break;
			case 0x03:
				shadow = at(text, i + 1);
				break;
			case 0x04:
				fg = at(text, i + 1);
				shadow = at(text, i + 1 + 2);
				break;
			case 0x06: {
				const struct Gen3Font* changed = Gen3Assets_fontsGet(assets, at(text, i + 1));
				if (changed) {
					font = changed;
				}
				break;
			}
			case 0x13:
				x = at(text, i + 1);
				break;
			}
			i += 1 + controlArgs(code);
			break;
		}
		default: {
			int32_t gw = Gen3Font_width(font, c);
			for (int32_t gy = 0; gy < 16; ++gy) {
				for (int32_t gx = 0; gx < gw; ++gx) {
					int32_t v = Gen3Font_pixel(font, c, gx, gy);
					if (v != 1 && v != 2) {
						continue;
					}
					int32_t px = x + gx;
					int32_t py = y + gy;
					if (px >= w || py >= h) {
						continue;
					}
					int32_t yy = top + py;
					int32_t to = yy * WIDTH + left + px;
					if (yy >= 0 && yy < ROWS && to >= 0 && to < WIDTH * ROWS) { /* Kotlin: throws outside the array */
						b->pixels[to] = rgb(colorAt(palette, 16 * 16, bank + (v == 1 ? fg : shadow)));
					}
				}
			}
			x += gw + style->letterSpacing;
			break;
		}
		}
	}
}

/* ---- companion object: the functions ---- */

uint32_t BattleBandBuilder_rgb(int32_t c) {
	/* e(v) = (v shl 3) or (v shr 2), on a 5-bit channel */
#define e(v) ((uint32_t) (((v) << 3) | ((v) >> 2)))
	return (0xFFu << 24) | (e(c & 31) << 16) | (e((c >> 5) & 31) << 8) | e((c >> 10) & 31);
#undef e
}

void BattleBandBuilder_number2(int32_t n, uint8_t out[2]) {
	BattleBandBuilder_number2Pad(n, SPACER, out);
}

void BattleBandBuilder_number2Pad(int32_t n, int32_t pad, uint8_t out[2]) {
	int32_t v = kt_coerce_in(n, 0, 99);
	int32_t tens = v >= 10 ? 0xA1 + v / 10 : pad;
	out[0] = (uint8_t) tens;
	out[1] = (uint8_t) (0xA1 + v % 10);
}

int32_t BattleBandBuilder_ppState(int32_t cur, int32_t max) {
	if (max == cur) {
		return 3;
	}
	if (max <= 2) {
		return cur > 1 ? 3 : 2 - cur;
	}
	if (max <= 7) {
		return cur > 2 ? 3 : 2 - cur;
	}
	if (cur == 0) {
		return 2;
	}
	if (cur <= max / 4) {
		return 1;
	}
	if (cur > max / 2) {
		return 3;
	}
	return 0;
}

int32_t BattleBandBuilder_visibleLines(struct ByteArray printed, uint8_t* out) {
	/* C: the ArrayList of lines is out itself, the lines one after another with a NEWLINE between two: `last` is
	 * where the last line starts, `before` where the one before it starts (-1: there is none). out never holds more
	 * bytes than have been read from printed (each break between two lines took one), so printed.size is room enough. */
	int32_t size = 0;
	int32_t before = -1;
	int32_t last = 0;
	int32_t i = 0;
	while (i < printed.size) {
		int32_t b = printed.data[i++];
		switch (b) {
		// the last one printed: the game waits for A with the paragraph still up
		case PARAGRAPH:
			if (i < printed.size) {
				size = 0; /* lines.clear(); lines.add(ArrayList()) */
				before = -1;
				last = 0;
			}
			break;
		case NEWLINE:
		case SCROLL:
			out[size++] = NEWLINE; /* lines.add(ArrayList()): kept as the break between two lines */
			before = last;
			last = size;
			break;
		case CONTROL: {
			int32_t code = at(printed, i);
			int32_t n = 1 + controlArgs(code);
			out[size++] = (uint8_t) b;
			for (int32_t k = 0; k < n; ++k) {
				if (i + k < printed.size) { /* printed.getOrNull(i + k)?.let { lines.last().add(it) } */
					out[size++] = printed.data[i + k];
				}
			}
			i += n;
			break;
		}
		case PLACEHOLDER:
			i++;
			break;
		default:
			out[size++] = (uint8_t) b;
			break;
		}
	}
	/* lines.takeLast(2).flatMapIndexed { k, line -> if (k == 0) line else listOf(NEWLINE) + line }: the last two
	 * lines with their break, moved to the front */
	int32_t from = before >= 0 ? before : last;
	memmove(out, out + from, (size_t) (size - from));
	return size - from;
}
