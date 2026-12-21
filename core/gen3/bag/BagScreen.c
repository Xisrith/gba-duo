/* BagScreen.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagScreen.kt (the comments on the types and
 * public functions are in BagScreen.h).
 *
 * C: a List<Int> of the game's text is a struct ByteArray (a view: on the art's ROM bytes, or on one of the scratch's
 * texts, filled by the function that makes it); a Map<Int, List<Int>> of placeholders is a struct Vars. */
#include "bag/BagScreen.h"

#include "kotlin.h"

#include <stdlib.h>
#include <string.h>

/* ---- the companion's private constants (here before their use) ---- */

#define WIDTH BagScreen_WIDTH
#define HEIGHT BagScreen_HEIGHT
#define GAME_W 240
#define GAME_H 160
#define BLACK 0xFF000000u

#define FRLG_ROWS BagScreen_FRLG_ROWS
#define EMERALD_ROWS BagScreen_EMERALD_ROWS

// FR / LG layout (game coordinates where they're the game's).
/** The top part's height, the bar's top (the game's: the bar is 48 rows). */
#define FR_TOP 112
/** Where the panel's 24 left-out columns start. */
#define FR_CUT_X 172
#define FR_CUT_W 24
#define FR_BAR_X 120
/** The icon box in the game's bar. */
#define FR_BOX_L 6
#define FR_BOX_T 122
#define FR_BOX_R 34
#define FR_BOX_B 150
/** The game's scroll arrows sit 2 right of its panel's middle; the narrowed panel's middle is 12 further left. */
#define FR_SCROLL_X 148
/** The description's width beside the icon box, and the lines the bar holds. */
#define FR_TEXT_WIDTH 172
#define FR_TEXT_LINES 3

// Emerald layout (27 tiles wide, the last 3 pixels, plain stripes, cropped): 10 tiles of left column, then
// the game's panel from its tile column 13, so everything in the panel sits 24 pixels left of the game's.
#define EM_W 216
#define EM_LEFT_TILES 10
#define EM_PANEL_TILE 13
#define EM_SHIFT ((EM_PANEL_TILE - EM_LEFT_TILES) * 8)
#define EM_DOTS 2
/** The icon box's tile rows (4) right above the description box's (from [EM_BOX_TOP] to the bottom). */
#define EM_ICON_TOP 11
#define EM_BOX_TOP 15
/** The bag sprite's corner: its art centred in the 82px left column (0..81) between the dots and icon box. */
#define EM_BAG_X 9
#define EM_BAG_Y 29
/** The description's place in the bottom box (4px outer margin + 4px inner padding each side), 2 lines. */
#define EM_TEXT_Y 3
#define EM_TEXT_WIDTH 196
#define EM_TEXT_LINES 2
#define STRIPES 0x0002

#define FR_SMALL 0
#define FR_NORMAL_COPY 1
#define FR_NORMAL 2
#define EM_NORMAL 1
#define EM_NARROW 7
#define FR_KEY_ITEMS 1
#define EM_TMHM 2
#define EM_BERRIES 3
#define EM_KEY_ITEMS 4

#define ITEM_TM_CASE 364
#define ITEM_BERRY_POUCH 365
#define ITEM_TM01 289
#define ITEM_HM01 339
#define ITEM_HM08 346
#define FIRST_BERRY 133

#define LEFT 0
#define RIGHT 1
#define UP 2
#define DOWN 3

#define STR_VAR_1 0x02
#define STR_VAR_2 0x03
#define SPACE 0x00
#define HYPHEN 0xAE
#define DIGIT_0 0xA1
#define SPACER 0x77
#define NEWLINE 0xFE
#define PLACEHOLDER 0xFD
#define CONTROL 0xFC
#define PARAGRAPH 0xFB
#define SCROLL 0xFA
#define EXTRA_SYMBOL 0xF9
static const int32_t POWERS[] = { 1, 10, 100, 1000, 10000 };

/** Bytes after a 0xFC control code, by code (pret's text control codes); codes not listed take one.
 * C: CONTROL_ARGS[code] ?: 1. */
static int32_t controlArgs(int32_t code) {
	switch (code) {
	case 0x04:
		return 3;
	case 0x07:
	case 0x09:
	case 0x0A:
	case 0x0F:
	case 0x15:
	case 0x16:
	case 0x17:
	case 0x18:
		return 0;
	case 0x0B:
	case 0x10:
		return 2;
	default:
		return 1;
	}
}

uint32_t BagScreen_rgb(int32_t c) {
	/* fun e(v) = (v shl 3) or (v shr 2), on a 5-bit v */
#define e(v) ((uint32_t) ((v) << 3 | (v) >> 2))
	return 0xFF000000u | e(c & 31) << 16 | e(kt_shr(c, 5) & 31) << 8 | e(kt_shr(c, 10) & 31);
#undef e
}

/* ---- the scratch: the texts a build makes ---- */

/* A text being built (an ArrayList<Int> of bytes): what does not fit BagScreen_TEXT_BYTES is left out. */
struct Text {
	uint8_t data[BagScreen_TEXT_BYTES];
	int32_t size;
};

static void add(struct Text* t, int32_t b) {
	if (t->size < BagScreen_TEXT_BYTES) {
		t->data[t->size++] = (uint8_t) b;
	}
}

static void addAll(struct Text* t, struct ByteArray b) {
	for (int32_t i = 0; i < b.size; ++i) {
		add(t, b.data[i]);
	}
}

static struct ByteArray view(const struct Text* t) {
	return (struct ByteArray) { t->data, t->size };
}

/* wrap's pieces: a run of the text (start, size) and whether it is glued to the one before. */
struct Piece {
	int32_t start;
	int32_t size;
	bool glued;
};

struct BagScreen_Scratch {
	struct Text description; /* description(v): Emerald's CLOSE BAG line */
	struct Text wrapped;     /* wrap() */
	struct Text name;        /* emeraldName() */
	struct Text measured;    /* expand() for width() */
	struct Text printed;     /* print()'s expand() */
	struct Text number1;     /* number(): a quantity, a TM / HM's or a berry's number */
	struct Piece pieces[BagScreen_TEXT_BYTES];
};

/* A Map<Int, List<Int>> of placeholders, in its order (mapOf: at most 2 here). */
struct Vars {
	int32_t keys[2];
	struct ByteArray values[2];
	int32_t size;
};

static const struct ByteArray EMPTY = { NULL, 0 };
static const struct Vars NO_VARS = { { 0 }, { { NULL, 0 } }, 0 };

/* vars[key]: false for null */
static bool varsGet(const struct Vars* vars, int32_t key, struct ByteArray* out) {
	for (int32_t i = 0; i < vars->size; ++i) {
		if (vars->keys[i] == key) {
			*out = vars->values[i];
			return true;
		}
	}
	return false;
}

/* text.getOrElse(i) { 0 } */
static int32_t getOrElse(struct ByteArray text, int32_t i) {
	return i >= 0 && i < text.size ? text.data[i] : 0;
}

/* palette.getOrElse(i) { 0 } on an IntArray of size */
static int32_t colorAt(const int32_t* palette, int32_t size, int32_t i) {
	return i >= 0 && i < size ? palette[i] : 0;
}

bool BagScreen_init(struct BagScreen* s, const struct BagArt* art) {
	memset(s, 0, sizeof(*s));
	s->art = art;
	s->emerald = art->release->kind == BagRelease_Kind_EMERALD;
	s->game = calloc(GAME_W * GAME_H, sizeof(uint32_t));
	s->clean = calloc(GAME_W * GAME_H, sizeof(uint32_t));
	s->out = calloc(WIDTH * HEIGHT, sizeof(uint32_t));
	s->scratch = calloc(1, sizeof(struct BagScreen_Scratch));
	if (!s->game || !s->clean || !s->out || !s->scratch) {
		BagScreen_free(s);
		return false;
	}
	s->target = s->game;
	s->targetW = GAME_W;
	return true;
}

void BagScreen_free(struct BagScreen* s) {
	free(s->game);
	free(s->clean);
	free(s->out);
	free(s->scratch);
	s->game = NULL;
	s->clean = NULL;
	s->out = NULL;
	s->scratch = NULL;
}

bool BagScreen_Window_equals(const struct BagScreen_Window* a, const struct BagScreen_Window* b) {
	return a->first == b->first && a->rows == b->rows && a->cursor == b->cursor;
}

struct BagScreen_Window BagScreen_window(const struct BagScreen* s, const struct BagView* v) {
	int32_t maxRows = s->emerald ? EMERALD_ROWS : FRLG_ROWS;
	int32_t total = BagView_total(v);
	int32_t rows = total < maxRows ? total : maxRows;
	int32_t skip = v->cursor - (rows - 1) > 0 ? v->cursor - (rows - 1) : 0;
	return (struct BagScreen_Window) { v->scroll + skip, rows, v->cursor - skip };
}

static void drawFrlg(struct BagScreen* s, const struct BagView* v);
static void drawEmerald(struct BagScreen* s, const struct BagView* v);

const uint32_t* BagScreen_build(struct BagScreen* s, const struct BagView* v) {
	if (s->emerald) {
		drawEmerald(s, v);
	} else {
		drawFrlg(s, v);
	}
	return s->out;
}

/* The private helpers, declared here in the Kotlin's order (defined below in it). */
static int32_t lines(struct ByteArray text);
static struct ByteArray frlgDescription(struct BagScreen* s, struct ByteArray text, bool* withIcon);
static const struct Gen3Font* font(const struct BagScreen* s, int32_t id);
static struct ByteArray expand(struct ByteArray text, const struct Vars* vars, struct Text* out);
static int32_t width(struct ByteArray text, const struct Gen3Font* font);
static struct ByteArray wrap(struct BagScreen* s, struct ByteArray text, const struct Gen3Font* font, int32_t maxWidth);
static struct ByteArray number(int32_t n, int32_t digits, int32_t pad, struct Text* out);

/* art.items.getOrNull(item) */
static const struct BagItem* itemOrNull(const struct BagArt* art, int32_t item) {
	return item >= 0 && item < art->itemsSize ? &art->items[item] : NULL;
}

struct BagScreen_DescriptionLines BagScreen_descriptionLines(struct BagScreen* s, int32_t item) {
	const struct BagItem* it = itemOrNull(s->art, item);
	struct ByteArray text = it ? it->description : EMPTY;
	if (s->emerald) {
		return (struct BagScreen_DescriptionLines) {
			lines(wrap(s, text, font(s, EM_NORMAL), EM_TEXT_WIDTH)), EM_TEXT_LINES, true
		};
	}
	bool withIcon = false;
	struct ByteArray shown = frlgDescription(s, text, &withIcon);
	return (struct BagScreen_DescriptionLines) { lines(shown), FR_TEXT_LINES, withIcon };
}

static int32_t lines(struct ByteArray text) {
	int32_t n = 0;
	for (int32_t i = 0; i < text.size; ++i) {
		if (text.data[i] == NEWLINE) {
			n++;
		}
	}
	return n + 1;
}

/* C: the Pair's second in *withIcon. */
static struct ByteArray frlgDescription(struct BagScreen* s, struct ByteArray text, bool* withIcon) {
	struct ByteArray beside = wrap(s, text, font(s, FR_NORMAL), FR_TEXT_WIDTH);
	if (lines(beside) <= FR_TEXT_LINES) {
		*withIcon = true;
		return beside;
	}
	*withIcon = false;
	return text;
}

/* ---- the drawing helpers (declared before the layouts that use them; in the Kotlin they follow them) ---- */

/** A text window: its place on the screen; text is clipped to it. */
struct Win {
	int32_t x;
	int32_t y;
	int32_t w;
	int32_t h;
};

static struct ByteArray description(struct BagScreen* s, const struct BagView* v);
static void scrollArrows(struct BagScreen* s, const struct BagView* v, const struct BagScreen_Window* w, int32_t x,
                         int32_t top, int32_t bottom);
static void icon(struct BagScreen* s, const struct BagView* v, int32_t x, int32_t y);
static void arrow(struct BagScreen* s, int32_t dir, int32_t cx, int32_t cy);
static void blit(struct BagScreen* s, const struct Tiles* tiles, int32_t w, int32_t h, int32_t x, int32_t y,
                 const int32_t* palette, int32_t firstTile, bool hflip, bool vflip);
static void drawTiles(struct BagScreen* s, const int32_t* palettes, int32_t palettesSize, int32_t columns,
                      int32_t (*entry)(const struct BagScreen* s, int32_t tx, int32_t ty, int32_t context), int32_t context);
static void put(struct BagScreen* s, int32_t x, int32_t y, uint32_t c);
static void print(struct BagScreen* s, struct ByteArray text, int32_t fontId, struct Win win, int32_t x, int32_t y,
                  const int32_t* palette, int32_t fg, int32_t shadow, const struct Vars* vars);

// ---- FireRed / LeafGreen --------------------------------------------------------------------------------------

/* drawFrlg's drawTiles entry (context unused) */
static int32_t frlgTile(const struct BagScreen* s, int32_t tx, int32_t ty, int32_t context) {
	(void) context;
	int32_t it = s->art->bgMap[ty * 32 + tx];
	return ty >= 14 ? (it & 0x0FFF) | (1 << 12) : it;
}

static void drawFrlg(struct BagScreen* s, const struct BagView* v) {
	const struct BagArt* art = s->art;
	s->target = s->game;
	s->targetW = GAME_W;
	const int32_t* bgPal = v->female ? art->bgPalettesFemale : art->bgPalettes;
	int32_t bgPalSize = v->female ? art->bgPalettesFemaleSize : art->bgPalettesSize;
	// The description box's rows take palette 1 while the list is up (Bag_FillMessageBoxWithPalette(0)).
	drawTiles(s, bgPal, bgPalSize, 30, frlgTile, 0);
	memcpy(s->clean, s->game, GAME_W * GAME_H * sizeof(uint32_t));

	uint32_t* out = s->out;
	const uint32_t* clean = s->clean;
	// The top: the game's rows, its columns less 24 in the panel and 3 of stripes at the right.
	for (int32_t y = 0; y < FR_TOP; ++y) {
		for (int32_t x = 0; x < WIDTH; ++x) {
			out[y * WIDTH + x] = clean[y * GAME_W + (x < FR_CUT_X ? x : x + FR_CUT_W)];
		}
	}
	// The bar (each row the same all across), its icon box only when the description fits beside it.
	bool fits = false;
	struct ByteArray described = frlgDescription(s, description(s, v), &fits);
	// Under a popup the bar keeps the icon and loses the description (the game clears its window).
	struct ByteArray text = v->popup ? EMPTY : described;
	bool withIcon = fits || v->popup;
	for (int32_t y = FR_TOP; y < HEIGHT; ++y) {
		uint32_t c = clean[y * GAME_W + FR_BAR_X];
		for (int32_t x = 0; x < WIDTH; ++x) {
			out[y * WIDTH + x] = c;
		}
	}
	if (withIcon) {
		for (int32_t y = FR_BOX_T; y < FR_BOX_B; ++y) {
			for (int32_t x = FR_BOX_L; x < FR_BOX_R; ++x) {
				out[y * WIDTH + x] = clean[y * GAME_W + x];
			}
		}
	}

	s->target = s->out;
	s->targetW = WIDTH;
	const int32_t* pal = art->windowPalette;
	const struct Gen3Font* normal = font(s, FR_NORMAL);
	// The pocket name, centred in its tab (window 2: tiles 1,1 9x2), FONT_NORMAL_COPY_1, colours {0, 1, 2}.
	struct ByteArray name = v->pocket >= 0 && v->pocket < art->pocketNamesSize ? art->pocketNames[v->pocket] : EMPTY;
	print(s, name, FR_NORMAL_COPY, (struct Win) { 8, 8, 72, 16 }, (0x48 - width(name, font(s, FR_NORMAL_COPY))) / 2, 1,
	      pal, 1, 2, &NO_VARS);

	// The bag for the pocket (its sprite at 40,68 in the game).
	int32_t frame = v->pocket == 0 ? 2 : v->pocket == 1 ? 3 : 1;
	blit(s, v->female ? &art->bagFemale : &art->bagMale, 8, 8, 8, 36, art->bagPalette, frame * 64, false, false);

	// The list (window 0: tiles 11,1 18x12): rows from upText_Y 2, a row every font height + 2; the quantities 24
	// further left than the game's.
	struct Win list = { 88, 8, WIDTH - 88, FR_TOP - 8 };
	int32_t pitch = normal->height + 2;
	struct BagScreen_Window w = BagScreen_window(s, v);
	for (int32_t i = 0; i < w.rows; ++i) {
		int32_t index = w.first + i;
		int32_t y = 2 + i * pitch;
		if (index >= v->rowsSize) {
			print(s, art->cancelLabel, FR_NORMAL, list, 9, y, pal, 2, 3, &NO_VARS);
			continue;
		}
		const struct BagRow* row = &v->rows[index];
		const struct BagItem* item = itemOrNull(art, row->item);
		bool blue = row->item == ITEM_TM_CASE || row->item == ITEM_BERRY_POUCH;
		print(s, item ? item->name : EMPTY, FR_NORMAL, list, 9, y, pal, blue ? 8 : 2, blue ? 9 : 3, &NO_VARS);
		if (v->pocket != FR_KEY_ITEMS && !(item && item->important)) {
			struct Vars vars = { { STR_VAR_1 }, { number(row->quantity, 3, SPACER, &s->scratch->number1) }, 1 };
			print(s, art->times, FR_SMALL, list, 0x6E - FR_CUT_W, y, pal, 2, 3, &vars);
		} else if (v->registered != 0 && v->registered == row->item) {
			blit(s, &art->selectIcon, 3, 2, list.x + 0x70 - FR_CUT_W, list.y + y, pal, 0, false, false);
		}
	}
	// The cursor, grey ({0, 3, 2}) where the game reprints it so under a popup.
	if (v->greyCursor) {
		print(s, art->selector, FR_NORMAL, list, 1, 2 + w.cursor * pitch, pal, 3, 2, &NO_VARS);
	} else {
		print(s, art->selector, FR_NORMAL, list, 1, 2 + w.cursor * pitch, pal, 2, 3, &NO_VARS);
	}

	// The description, colours {0, 1, 2}: beside the icon box at the game's (40, 3) in the bar, re-wrapped; or, too
	// long for that, the game's own lines centred across the whole bar (its 200-pixel window) without the icon.
	int32_t textX = withIcon ? 40 : (WIDTH - 200) / 2;
	print(s, text, FR_NORMAL, (struct Win) { textX, FR_TOP, WIDTH - textX, HEIGHT - FR_TOP }, 0, 3, pal, 1, 2, &NO_VARS);

	// The item's icon in its box; the pocket arrows either side of the bag, the list's scroll arrows.
	if (withIcon) {
		icon(s, v, FR_BOX_L + 2, FR_BOX_T + 2);
	}
	if (v->popup) {
		return;
	}
	if (v->pocket > 0) {
		arrow(s, LEFT, 8, 72);
	}
	if (v->pocket < art->release->pocketCount - 1) {
		arrow(s, RIGHT, 72, 72);
	}
	scrollArrows(s, v, &w, FR_SCROLL_X, 8, 104);
}

// ---- Emerald -------------------------------------------------------------------------------------------------

/**
 * The tile Emerald's layout puts at ([tx], [ty]) (27 x 20 tiles): the left column (10 tiles) rebuilt from the
 * game's own tiles, the game's list panel (its tile columns 13..29) with rows 2..13 of its list, and the
 * description box along the bottom (rows 15..19), the icon box joined on its top left.
 * C: context is the pocket (drawTiles' entry).
 */
static int32_t emeraldTile(const struct BagScreen* s, int32_t tx, int32_t ty, int32_t pocket) {
	const struct BagArt* art = s->art;
#define g(x, y) (art->bgMap[(y) * 32 + (x)])
	const int32_t last = EM_W / 8 - 1;
	// The box ends a tile short of the right edge (the last tile's 3 right pixels are cropped), its right side
	// the left one turned over.
	if (ty >= EM_BOX_TOP && tx == last) {
		return STRIPES;
	}
	if (ty == EM_BOX_TOP) {
		if (tx < 5) {
			return g(tx, 12); // under the icon box, joined to it
		}
		if (tx == last - 1) {
			return 0x400 | g(0, 12);
		}
		return g(5, 12);
	}
	if (ty > EM_BOX_TOP) {
		if (ty == 19) {
			return tx == 0 ? g(0, 19) : tx == last - 1 ? 0x400 | g(0, 19) : g(1, 19);
		}
		if (tx == 0) {
			return g(0, 14);
		}
		if (tx == last - 1) {
			return 0x400 | g(0, 14);
		}
		return g(1, 14);
	}
	if (tx >= EM_LEFT_TILES) {
		int32_t gx = tx - EM_LEFT_TILES + EM_PANEL_TILE;
		// The panel: its top and the list's first rows as the game has them, then its bottom edge.
		if (ty == EM_BOX_TOP - 1) {
			return gx == EM_PANEL_TILE ? 0x800 | g(EM_PANEL_TILE, 0) : g(gx, 19);
		}
		return gx == EM_PANEL_TILE && ty >= 12 ? g(EM_PANEL_TILE, 11) : g(gx, ty);
	}
	if (ty == 0) {
		return tx == 0 ? g(0, 0) : STRIPES;
	}
	// The name bar: its left end, eight middle tiles (the name's 64 pixels), its right end.
	if (ty == 1 || ty == 2) {
		return g(tx == 0 ? 3 : tx == 9 ? 12 : 4 + (tx - 1), ty);
	}
	// DrawPocketIndicatorSquare: a dot per pocket under the name, the current pocket's lit.
	if (ty == 3) {
		return tx - EM_DOTS >= 0 && tx - EM_DOTS < art->release->pocketCount ? (tx - EM_DOTS == pocket ? 0x102B : 0x1017)
		                                                                     : STRIPES;
	}
	// The icon box (the game's, its bottom joined to the description box's top).
	if (ty >= EM_ICON_TOP && tx < 5) {
		return g(tx, ty - EM_ICON_TOP + 8);
	}
	return STRIPES;
#undef g
}

static struct ByteArray emeraldName(struct BagScreen* s, int32_t pocket, int32_t item);

static void drawEmerald(struct BagScreen* s, const struct BagView* v) {
	const struct BagArt* art = s->art;
	s->target = s->game;
	s->targetW = EM_W;
	const int32_t* bgPal = v->female ? art->bgPalettesFemale : art->bgPalettes;
	int32_t bgPalSize = v->female ? art->bgPalettesFemaleSize : art->bgPalettesSize;
	drawTiles(s, bgPal, bgPalSize, EM_W / 8, emeraldTile, v->pocket);
	uint32_t* out = s->out;
	for (int32_t y = 0; y < HEIGHT; ++y) {
		memcpy(out + y * WIDTH, s->game + y * EM_W, WIDTH * sizeof(uint32_t));
	}
	// Give the category bar (y = 8..23) a 1px striped left border so it sits cleanly inside the screen edge,
	// keeping its right end anchored to the panel tab at x = 79.
	for (int32_t y = 8; y < 24; ++y) {
		uint32_t stripe = out[y * WIDTH + 80];
		memmove(out + y * WIDTH + 1, out + y * WIDTH, 78 * sizeof(uint32_t));
		out[y * WIDTH + 0] = stripe;
	}
	// Centre the bottom description box with 4px striped margins on both left (x = 0..3, matching the icon
	// box's left edge at x = 4) and right (x = 209..212), keeping both rounded corners cleanly over stripes.
	int32_t cornerX = EM_W - 16;
	for (int32_t y = EM_BOX_TOP * 8; y < EM_BOX_TOP * 8 + 8; ++y) {
		uint32_t stripe = out[y * WIDTH + EM_W - 6];
		if (out[y * WIDTH + cornerX - 4] == stripe) {
			for (int32_t x = cornerX; x < cornerX + 8; ++x) {
				out[y * WIDTH + x] = stripe;
			}
		}
	}
	for (int32_t y = EM_BOX_TOP * 8; y < HEIGHT; ++y) {
		uint32_t stripe = out[y * WIDTH + WIDTH - 1];
		uint32_t leftEdge[8];
		uint32_t rightEdge[8];
		memcpy(leftEdge, out + y * WIDTH, 8 * sizeof(uint32_t));
		memcpy(rightEdge, out + y * WIDTH + 200, 8 * sizeof(uint32_t));
		uint32_t mid = out[y * WIDTH + 48];
		for (int32_t x = 0; x < 4; ++x) {
			out[y * WIDTH + x] = stripe;
		}
		memcpy(out + y * WIDTH + 4, leftEdge, 8 * sizeof(uint32_t));
		for (int32_t x = 12; x < 201; ++x) {
			out[y * WIDTH + x] = mid;
		}
		memcpy(out + y * WIDTH + 201, rightEdge, 8 * sizeof(uint32_t));
		for (int32_t x = 209; x < WIDTH; ++x) {
			out[y * WIDTH + x] = stripe;
		}
		// Keep the top-left corner clean above the box's top edge (matching the top-right corner).
		if (y < EM_BOX_TOP * 8 + 8 && mid == stripe) {
			for (int32_t x = 4; x < 12; ++x) {
				out[y * WIDTH + x] = stripe;
			}
		}
	}
	s->target = s->out;
	s->targetW = WIDTH;
	const int32_t* pal = v->female ? art->windowPaletteFemale : art->windowPalette;

	// The bag (its frame for the pocket), above the icon box; the item's icon in its box; the pocket arrows at the
	// ends of the name bar (left arrow nudged +1px for the 1px left striped margin).
	blit(s, v->female ? &art->bagFemale : &art->bagMale, 8, 8, EM_BAG_X, EM_BAG_Y, art->bagPalette, (v->pocket + 1) * 64,
	     false, false);
	icon(s, v, 8, EM_ICON_TOP * 8 + 8);
	if (!v->popup) {
		arrow(s, LEFT, 7, 16);
		arrow(s, RIGHT, 74, 16);
	}

	// The pocket name, centred in the bar's 64 pixels (nudged +1px with the bar), COLORID_POCKET_NAME {0, 1, 4}.
	struct ByteArray name = v->pocket >= 0 && v->pocket < art->pocketNamesSize ? art->pocketNames[v->pocket] : EMPTY;
	print(s, name, EM_NORMAL, (struct Win) { 9, 8, 63, 16 }, (63 - width(name, font(s, EM_NORMAL))) / 2, 1, pal, 1, 4,
	      &NO_VARS);

	// The list (window 0: tiles 14,2 15x16, here 24 further left): FONT_NARROW, rows from upText_Y 1, a row every
	// font height.
	struct Win list = { 112 - EM_SHIFT, 16, 120, EMERALD_ROWS * 16 };
	int32_t pitch = font(s, EM_NARROW)->height;
	struct BagScreen_Window w = BagScreen_window(s, v);
	for (int32_t i = 0; i < w.rows; ++i) {
		int32_t index = w.first + i;
		int32_t y = 1 + i * pitch;
		if (index >= v->rowsSize) {
			print(s, art->cancelLabel, EM_NARROW, list, 8, y, pal, 1, 3, &NO_VARS);
			continue;
		}
		const struct BagRow* row = &v->rows[index];
		const struct BagItem* item = itemOrNull(art, row->item);
		if (row->item >= ITEM_HM01 && row->item <= ITEM_HM08 && art->hasHmIcon) {
			blit(s, &art->hmIcon, 2, 2, list.x + 8, list.y + y - 1, pal, 0, false, false);
		}
		print(s, emeraldName(s, v->pocket, row->item), EM_NARROW, list, 8, y, pal, 1, 3, &NO_VARS);
		int32_t digits = v->pocket == EM_BERRIES                               ? 3
		                 : v->pocket != EM_KEY_ITEMS && !(item && item->important) ? 2
		                                                                          : 0;
		if (digits > 0) {
			struct Vars vars = { { STR_VAR_1 }, { number(row->quantity, digits, SPACER, &s->scratch->number1) }, 1 };
			int32_t qw = width(expand(art->times, &vars, &s->scratch->measured), font(s, EM_NARROW));
			print(s, art->times, EM_NARROW, list, 119 - qw, y, pal, 1, 3, &vars);
		} else if (v->registered != 0 && v->registered == row->item) {
			blit(s, &art->selectIcon, 3, 2, list.x + 96, list.y + y - 1, pal, 0, false, false);
		}
	}
	// The cursor, COLORID_GRAY_CURSOR {0, 3, 6} where the game reprints it so under a popup.
	if (v->greyCursor) {
		print(s, art->selector, EM_NORMAL, list, 0, 1 + w.cursor * pitch, pal, 3, 6, &NO_VARS);
	} else {
		print(s, art->selector, EM_NORMAL, list, 0, 1 + w.cursor * pitch, pal, 1, 3, &NO_VARS);
	}
	if (v->popup) {
		return; // the game's message goes in the box instead of the description (gen3/popup)
	}
	scrollArrows(s, v, &w, 172 - EM_SHIFT, 12, 16 + EMERALD_ROWS * 16 + 4);

	// The description along the bottom box, COLORID_NORMAL {0, 1, 3}, re-wrapped to its width (2 lines).
	struct Win box = { 4, EM_BOX_TOP * 8, WIDTH - 8, HEIGHT - EM_BOX_TOP * 8 };
	print(s, wrap(s, description(s, v), font(s, EM_NORMAL), EM_TEXT_WIDTH), EM_NORMAL, box, 4, EM_TEXT_Y, pal, 1, 3,
	      &NO_VARS);
}

/** An item's name as Emerald's list shows it: TMs / HMs and berries numbered ("No.01 FOCUS PUNCH"). */
static struct ByteArray emeraldName(struct BagScreen* s, int32_t pocket, int32_t item) {
	const struct BagArt* art = s->art;
	const struct BagItem* it = itemOrNull(art, item);
	struct ByteArray name = it ? it->name : EMPTY;
	struct BagScreen_Scratch* k = s->scratch;
	switch (pocket) {
	case EM_TMHM: {
		int32_t m = item - ITEM_TM01;
		int32_t move = m >= 0 && m < art->tmhmMovesSize ? art->tmhmMoves[m] : 0;
		struct ByteArray moveName = move >= 0 && move < art->moveNamesSize ? art->moveNames[move] : EMPTY;
		if (item >= ITEM_HM01) {
			struct Vars vars = { { STR_VAR_1, STR_VAR_2 }, { number(item - ITEM_HM01 + 1, 1, DIGIT_0, &k->number1), moveName }, 2 };
			return expand(art->hmFormat, &vars, &k->name);
		}
		struct Vars vars = { { STR_VAR_1, STR_VAR_2 }, { number(item - ITEM_TM01 + 1, 2, DIGIT_0, &k->number1), moveName }, 2 };
		return expand(art->tmFormat, &vars, &k->name);
	}
	case EM_BERRIES: {
		struct Vars vars = { { STR_VAR_1, STR_VAR_2 }, { number(item - FIRST_BERRY + 1, 2, DIGIT_0, &k->number1), name }, 2 };
		return expand(art->tmFormat, &vars, &k->name);
	}
	default:
		return name;
	}
}

// ---- Shared pieces -------------------------------------------------------------------------------------------

/** The selected item's description; for CANCEL / CLOSE BAG, FR / LG "CLOSE BAG", Emerald "Return to the …". */
static struct ByteArray description(struct BagScreen* s, const struct BagView* v) {
	const struct BagArt* art = s->art;
	int32_t selected = BagView_selected(v);
	if (selected < v->rowsSize) {
		const struct BagItem* it = itemOrNull(art, v->rows[selected].item);
		return it ? it->description : EMPTY;
	}
	if (s->emerald) {
		struct ByteArray place = v->location >= 0 && v->location < art->returnToPlacesSize ? art->returnToPlaces[v->location]
		                                                                                  : EMPTY;
		struct Vars vars = { { STR_VAR_1 }, { place }, 1 };
		return expand(art->returnTo, &vars, &s->scratch->description);
	}
	return art->cancelDescription;
}

static void scrollArrows(struct BagScreen* s, const struct BagView* v, const struct BagScreen_Window* w, int32_t x,
                         int32_t top, int32_t bottom) {
	if (w->first > 0) {
		arrow(s, UP, x, top);
	}
	if (w->first + w->rows < BagView_total(v)) {
		arrow(s, DOWN, x, bottom);
	}
}

static void icon(struct BagScreen* s, const struct BagView* v, int32_t x, int32_t y) {
	int32_t selected = BagView_selected(v);
	int32_t item = selected < v->rowsSize ? v->rows[selected].item : -1;
	const struct BagArt_Icon* icon = BagArt_icon(s->art, item);
	if (!icon) {
		return;
	}
	for (int32_t py = 0; py < 24; ++py) {
		for (int32_t px = 0; px < 24; ++px) {
			int32_t c = icon->pixels[py * 24 + px];
			if (c != 0) {
				put(s, x + px, y + py, BagScreen_rgb(icon->palette[c]));
			}
		}
	}
}

/** A scroll arrow (the game's 16x16 sprite, centred on [cx], [cy], at rest). */
static void arrow(struct BagScreen* s, int32_t dir, int32_t cx, int32_t cy) {
	int32_t first = dir == UP || dir == DOWN ? 4 : 0;
	blit(s, &s->art->arrows, 2, 2, cx - 8, cy - 8, s->art->arrowPalette, first, dir == RIGHT, dir == DOWN);
}

/** [w] x [h] tiles of [tiles] (one-dimensional, from [firstTile]) at ([x], [y]) in [palette]; colour 0 transparent.
 * C: firstTile, hflip and vflip have no default (the Kotlin's: 0, false, false); palette is 16 colours. */
static void blit(struct BagScreen* s, const struct Tiles* tiles, int32_t w, int32_t h, int32_t x, int32_t y,
                 const int32_t* palette, int32_t firstTile, bool hflip, bool vflip) {
	for (int32_t py = 0; py < h * 8; ++py) {
		for (int32_t px = 0; px < w * 8; ++px) {
			int32_t sx = hflip ? w * 8 - 1 - px : px;
			int32_t sy = vflip ? h * 8 - 1 - py : py;
			int32_t c = Tiles_index(tiles, firstTile + (sy / 8) * w + sx / 8, sx % 8, sy % 8);
			if (c != 0) {
				put(s, x + px, y + py, BagScreen_rgb(palette[c]));
			}
		}
	}
}

/**
 * [columns] x 20 background tiles, [entry] giving each tilemap entry (tile, flips, palette). Colour 0 shows the
 * backdrop: black, as the Bag sets it.
 * C: entry is a function with one context (the Kotlin's lambda); palettes is palettesSize colours.
 */
static void drawTiles(struct BagScreen* s, const int32_t* palettes, int32_t palettesSize, int32_t columns,
                      int32_t (*entry)(const struct BagScreen* s, int32_t tx, int32_t ty, int32_t context), int32_t context) {
	for (int32_t ty = 0; ty < 20; ++ty) {
		for (int32_t tx = 0; tx < columns; ++tx) {
			int32_t e = entry(s, tx, ty, context);
			int32_t tile = e & 0x3FF;
			bool hf = (e & 0x400) != 0;
			bool vf = (e & 0x800) != 0;
			int32_t bank = (kt_shr(e, 12) & 0xF) * 16;
			for (int32_t y = 0; y < 8; ++y) {
				for (int32_t x = 0; x < 8; ++x) {
					int32_t c = Tiles_index(&s->art->bgTiles, tile, hf ? 7 - x : x, vf ? 7 - y : y);
					s->target[(ty * 8 + y) * s->targetW + tx * 8 + x] =
						c == 0 ? BLACK : BagScreen_rgb(colorAt(palettes, palettesSize, bank + c));
				}
			}
		}
	}
}

static void put(struct BagScreen* s, int32_t x, int32_t y, uint32_t c) {
	if (x >= 0 && x < s->targetW && y >= 0 && y < GAME_H) {
		s->target[y * s->targetW + x] = c;
	}
}

// ---- Text ------------------------------------------------------------------------------------------------------

static const struct Gen3Font* font(const struct BagScreen* s, int32_t id) {
	const struct Gen3Font* f = BagArt_fontsGet(s->art, id);
	return f ? f : &s->art->fonts[0].value; /* art.fonts.values.first() */
}

/** [text] with its placeholders ({STR_VAR_n}) filled in from [vars].
 * C: into out (Kotlin: a new list), or text itself with no vars. */
static struct ByteArray expand(struct ByteArray text, const struct Vars* vars, struct Text* out) {
	if (vars->size == 0) {
		return text;
	}
	out->size = 0;
	int32_t i = 0;
	while (i < text.size) {
		int32_t b = text.data[i++];
		if (b == PLACEHOLDER && i < text.size) {
			struct ByteArray v;
			if (varsGet(vars, text.data[i], &v)) {
				addAll(out, v);
				i++;
				continue;
			}
			add(out, b);
			continue;
		}
		add(out, b);
		if (b == CONTROL && i < text.size) {
			int32_t n = 1 + controlArgs(text.data[i]);
			for (int32_t k = 0; k < n; ++k) {
				if (i < text.size) {
					add(out, text.data[i++]);
				}
			}
		}
	}
	return view(out);
}

/** The width of one line of [text] (glyphs only) in [font]. */
static int32_t width(struct ByteArray text, const struct Gen3Font* font) {
	int32_t w = 0;
	int32_t i = 0;
	while (i < text.size) {
		int32_t b = text.data[i++];
		switch (b) {
		case CONTROL:
			i += 1 + controlArgs(getOrElse(text, i));
			break;
		case PLACEHOLDER:
			i++;
			break;
		case NEWLINE:
		case PARAGRAPH:
		case SCROLL:
			return w;
		case EXTRA_SYMBOL: {
			int32_t next = getOrElse(text, i++);
			w += Gen3Font_width(font, 0x100 | next);
			break;
		}
		default:
			w += Gen3Font_width(font, b);
			break;
		}
	}
	return w;
}

/**
 * Plain text (a description) re-wrapped to [maxWidth]: its words in order, a line break wherever the next word
 * would pass the width, a hyphenated word broken after a hyphen when it has to be.
 * C: into the scratch's wrapped text; a piece is a run of text (a word's bytes are consecutive in it).
 */
static struct ByteArray wrap(struct BagScreen* s, struct ByteArray text, const struct Gen3Font* font, int32_t maxWidth) {
	struct BagScreen_Scratch* k = s->scratch;
	// Pieces: a word, or the part of one up to and with a hyphen; glued = no space before it.
	int32_t pieces = 0;
	int32_t wordStart = 0;
	int32_t wordSize = 0;
	bool glued = false;
#define flush(nextGlued) \
	do { \
		if (wordSize > 0 && pieces < BagScreen_TEXT_BYTES) { \
			k->pieces[pieces++] = (struct Piece) { wordStart, wordSize, glued }; \
		} \
		wordSize = 0; \
		glued = (nextGlued); \
	} while (0)
	for (int32_t i = 0; i < text.size; ++i) {
		int32_t b = text.data[i];
		switch (b) {
		case SPACE:
		case NEWLINE:
		case PARAGRAPH:
		case SCROLL:
			flush(false);
			break;
		case HYPHEN:
			if (wordSize == 0) {
				wordStart = i;
			}
			wordSize++;
			flush(true);
			break;
		default:
			if (wordSize == 0) {
				wordStart = i;
			}
			wordSize++;
			break;
		}
	}
	flush(false);
#undef flush
	struct Text* out = &k->wrapped;
	out->size = 0;
	int32_t line = 0;
	int32_t space = Gen3Font_width(font, SPACE);
	for (int32_t p = 0; p < pieces; ++p) {
		struct ByteArray piece = { text.data + k->pieces[p].start, k->pieces[p].size };
		bool stuck = k->pieces[p].glued;
		int32_t w = width(piece, font);
		int32_t gap = stuck ? 0 : space;
		if (line > 0 && line + gap + w > maxWidth) {
			add(out, NEWLINE);
			line = 0;
		} else if (line > 0 && !stuck) {
			add(out, SPACE);
		}
		addAll(out, piece);
		line += (line > 0 ? gap : 0) + w;
	}
	return view(out);
}

/**
 * Prints [text] into [win] from ([x], [y]) as the game's text printer does (instantly): glyph by glyph in [fontId],
 * the letter in [fg] and its shadow in [shadow] (indices into [palette]); line breaks, colour and font changes,
 * CLEAR / SKIP / CLEAR_TO and placeholders ([vars]) as the game's control codes say.
 * C: vars' default was empty (NO_VARS); palette is 16 colours.
 */
static void print(struct BagScreen* s, struct ByteArray text, int32_t fontId, struct Win win, int32_t x, int32_t y,
                  const int32_t* palette, int32_t fg, int32_t shadow, const struct Vars* vars) {
	struct ByteArray t = expand(text, vars, &s->scratch->printed);
	/* var font: C names it face (a local named font would hide the function font in its own initializer) */
	const struct Gen3Font* face = font(s, fontId);
	int32_t cx = x;
	int32_t cy = y;
	int32_t fgc = fg;
	int32_t shc = shadow;
	int32_t i = 0;
	while (i < t.size) {
		int32_t b = t.data[i++];
		switch (b) {
		case NEWLINE:
		case PARAGRAPH:
		case SCROLL:
			cx = x;
			cy += face->height;
			continue;
		case PLACEHOLDER:
			i++;
			continue;
		case CONTROL: {
			int32_t code = getOrElse(t, i);
#define arg(k) getOrElse(t, i + 1 + (k))
			switch (code) {
			case 0x01:
				fgc = arg(0);
				break;
			case 0x03:
				shc = arg(0);
				break;
			case 0x04:
				fgc = arg(0);
				shc = arg(2);
				break;
			case 0x06: {
				const struct Gen3Font* f = BagArt_fontsGet(s->art, arg(0));
				face = f ? f : face;
				break;
			}
			case 0x0D:
			case 0x12:
				cx = x + arg(0);
				break;
			case 0x11:
				cx += arg(0);
				break;
			case 0x13:
				cx = cx > x + arg(0) ? cx : x + arg(0);
				break;
			}
#undef arg
			i += 1 + controlArgs(code);
			continue;
		}
		case EXTRA_SYMBOL:
			b = 0x100 | getOrElse(t, i++);
			break;
		}
		int32_t gw = Gen3Font_width(face, b);
		for (int32_t gy = 0; gy < 16; ++gy) {
			for (int32_t gx = 0; gx < gw; ++gx) {
				int32_t p = Gen3Font_pixel(face, b, gx, gy);
				if (p != 1 && p != 2) {
					continue;
				}
				int32_t px = cx + gx;
				int32_t py = cy + gy;
				if (px < 0 || py < 0 || px >= win.w || py >= win.h) {
					continue;
				}
				put(s, win.x + px, win.y + py, BagScreen_rgb(colorAt(palette, 16, p == 1 ? fgc : shc)));
			}
		}
		cx += gw;
	}
}

/** ConvertIntToDecimalStringN: [n] in [digits] digits, padded on the left with [pad] (SPACER: right-aligned).
 * C: into out (Kotlin: a new list). digits is 1..4 (POWERS); n.toString() of 0 .. 10^digits - 1 has at most digits. */
static struct ByteArray number(int32_t n, int32_t digits, int32_t pad, struct Text* out) {
	int32_t v = kt_coerce_in(n, 0, POWERS[digits] - 1);
	char s[12];
	int32_t len = 0;
	do { /* toString(), its digits from the last */
		s[len++] = (char) ('0' + v % 10);
		v /= 10;
	} while (v > 0);
	out->size = 0;
	for (int32_t k = 0; k < digits - len; ++k) {
		add(out, pad);
	}
	for (int32_t k = len - 1; k >= 0; --k) {
		add(out, DIGIT_0 + (s[k] - '0'));
	}
	return view(out);
}
