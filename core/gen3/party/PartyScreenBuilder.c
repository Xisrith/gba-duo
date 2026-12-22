/* PartyScreenBuilder.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyScreenBuilder.kt (the
 * comments on the type and its public functions are in PartyScreenBuilder.h). */
#include "party/PartyScreenBuilder.h"

#include "Gen3Assets.h"
#include "kotlin.h"
#include "party/PartyScreenRs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the companion's private constants (here before their use) ---- */

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT
#define GBA_WIDTH 240
#define BALL 32
#define PILL_SHIFT 64
/** Columns past the panel's left edge that the mirrored frame takes (its rounded corners). */
#define CORNER 8

#define LEFT_DX PartyScreenBuilder_LEFT_DX
#define RIGHT_DX PartyScreenBuilder_RIGHT_DX
#define RIGHT_END_DX PartyScreenBuilder_RIGHT_END_DX
#define CUT_TILES 3
#define CUT_PX (CUT_TILES * 8)
#define CUT_COLUMN 14 // box columns 14..16 (three of the bar's tiles 11..16) are left out
#define RIGHT_TILES (18 - CUT_TILES)
/** Where the background switches from the left offset to the right one (under the right column's boxes). */
#define BG_CUT 150

#define GAME_LEFT_X 8 // window (1, 3)
#define GAME_LEFT_Y 24
#define GAME_RIGHT_X 96 // windows (12, 1 + 3k)
#define GAME_RIGHT_Y 8
#define CANCEL_X 184 // sCancelButton_Tilemap at (23, 17)
#define CANCEL_TEXT_X 192 // its window at (24, 17)
#define CANCEL_Y 136
/** The message window (1, 17): 17 tiles of the game's 21 here, so it ends before CANCEL. */
#define MESSAGE_X 8
#define MESSAGE_Y 136
#define MESSAGE_TILES PartyScreenBuilder_MESSAGE_TILES
/** A long message's window: it ends at 150 or later (its right frame then goes under CANCEL's ball), starts at 6 or later. */
#define MESSAGE_RIGHT 150
#define MESSAGE_MIN_X 6

#define CONTROL 0xFC
#define PLACEHOLDER 0xFD
#define NEWLINE 0xFE
#define EXTRA_SYMBOL 0xF9
#define SLASH 0xBA

// party_menu.c's palette tables: palBuffer ids into the box palette's entries.
static const int32_t OFFSETS_1[] = { 4, 5, 6 };
static const int32_t OFFSETS_2[] = { 1, 7, 8 };
static const int32_t GENDER_OFFSETS[] = { 11, 12 };
static const int32_t HP_OFFSETS[] = { 9, 10 };
static const int32_t NO_MON_OFFSETS[] = { 1, 11, 12 };
static const int32_t MALE[] = { 59, 60 };
static const int32_t FEMALE[] = { 75, 76 };
static const int32_t HP_GREEN[] = { 57, 58 };
static const int32_t HP_YELLOW[] = { 73, 74 };
static const int32_t HP_RED[] = { 89, 90 };
static const int32_t EMPTY_SLOT_1[] = { 52, 53, 54 };
static const int32_t FAINTED_1[] = { 84, 85, 86 };
static const int32_t CURR_SELECTION_1[] = { 116, 117, 118 };
static const int32_t CURR_SELECTION_FAINTED[] = { 148, 149, 150 };
static const int32_t SELECTED_FOR_ACTION_1[] = { 100, 101, 102 };
static const int32_t EMPTY_SLOT_2[] = { 49, 55, 56 };
static const int32_t FAINTED_2[] = { 81, 87, 88 };
static const int32_t CURR_SELECTION_2[] = { 97, 103, 104 };
static const int32_t SELECTED_FOR_ACTION_2[] = { 161, 167, 168 };
static const int32_t NO_MON[] = { 17, 27, 28 };

/* The window's room: 18 x 8 x 7 x 8 indices. */
#define WINDOW_SIZE (18 * 8 * 7 * 8)

#define rgb PartyScreenBuilder_rgb

/* pal[i] of a palette of size colours. Kotlin: throws outside it (no tile map of the games' points there); C: 0. */
static int32_t colorAt(const int32_t* pal, int32_t size, int32_t i) {
	return i >= 0 && i < size ? pal[i] : 0;
}

static bool isWide(const struct PartyScreenBuilder* b) {
	return b->width >= PartyScreenBuilder_WIDE_WIDTH && b->height >= PartyScreenBuilder_WIDE_HEIGHT;
}

bool PartyScreenBuilder_init(struct PartyScreenBuilder* b, const struct PartyArt* art) {
	return PartyScreenBuilder_initSize(b, art, WIDTH, HEIGHT);
}

bool PartyScreenBuilder_initSize(struct PartyScreenBuilder* b, const struct PartyArt* art, int32_t width,
                                 int32_t height) {
	memset(b, 0, sizeof(*b));
	b->art = art;
	PartyScreenBuilder_setSize(b, width, height);
	b->pixels = calloc(PartyScreenBuilder_MAX_WIDTH * PartyScreenBuilder_MAX_HEIGHT, sizeof(uint32_t));
	b->background = calloc(GBA_WIDTH * HEIGHT, sizeof(uint32_t));
	b->window = calloc(WINDOW_SIZE, sizeof(int32_t));
	b->backgroundDrawn = false;
	if (!b->pixels || !b->background || !b->window) {
		free(b->pixels);
		free(b->background);
		free(b->window);
		return false;
	}
	return true;
}

void PartyScreenBuilder_setSize(struct PartyScreenBuilder* b, int32_t width, int32_t height) {
	bool wide = width >= PartyScreenBuilder_WIDE_WIDTH && height >= PartyScreenBuilder_WIDE_HEIGHT;
	b->width = wide ? PartyScreenBuilder_WIDE_WIDTH : WIDTH;
	b->height = wide ? PartyScreenBuilder_WIDE_HEIGHT : HEIGHT;
}

void PartyScreenBuilder_free(struct PartyScreenBuilder* b) {
	free(b->pixels);
	free(b->background);
	free(b->window);
	b->pixels = NULL;
	b->background = NULL;
	b->window = NULL;
}

static void drawBackground(struct PartyScreenBuilder* b);
static void eraseCancelPill(struct PartyScreenBuilder* b);
static void drawSlot(struct PartyScreenBuilder* b, const struct PartyView* view, int32_t i);
static void drawCancel(struct PartyScreenBuilder* b, const struct PartyView* view);
static void drawMessage(struct PartyScreenBuilder* b, const struct PartyView* view);
static void sprite(struct PartyScreenBuilder* b, const struct SpriteView* s, struct ByteArray tiles, const int32_t* pal,
                   int32_t w, int32_t h, int32_t tile, int32_t dx, int32_t dy);
static int32_t drawTile(struct ByteArray tiles, int32_t tile, bool hflip, bool vflip, int32_t x, int32_t y);

const uint32_t* PartyScreenBuilder_build(struct PartyScreenBuilder* b, const struct PartyView* view) {
	if (b->art->rs) {
		return PartyScreenRs_build(b, view); // Ruby / Sapphire's party menu, another design
	}
	drawBackground(b);
	if (view->idle) {
		eraseCancelPill(b);
	}
	for (int32_t i = 0; i < 6; ++i) {
		drawSlot(b, view, i);
	}
	if (!view->idle) { // the idle party: the background where CANCEL and the message box go
		drawCancel(b, view);
		drawMessage(b, view);
		sprite(b, &view->cancelBall, b->art->pokeball, b->art->pokeballPalette, 32, 32, view->cancelBall.frame * 16,
		       RIGHT_END_DX, 0);
	}
	return b->pixels;
}

static void eraseCancelPill(struct PartyScreenBuilder* b) {
	uint32_t* pixels = b->pixels;
	int32_t w = b->width;
	int32_t h = b->height;
	// The background's empty button where CANCEL goes would read as a button: the panel's stripes from beside it.
	if (isWide(b)) {
		for (int32_t y = h - 24; y < h; ++y) {
			for (int32_t x = CANCEL_X - 8; x < w; ++x) {
				pixels[y * w + x] = pixels[y * w + x - PILL_SHIFT];
			}
		}
		return;
	}
	for (int32_t y = CANCEL_Y - 8; y < CANCEL_Y + 24; ++y) {
		for (int32_t x = CANCEL_X + RIGHT_END_DX - 8; x < w; ++x) {
			pixels[y * w + x] = pixels[y * w + x - PILL_SHIFT];
		}
	}
}

/* (range).first { predicate }: C: the first index of from, from + step, .. up to (not past) end where the pixel at
 * at(index) is not surround. Kotlin: throws when there is none (no art of the games' gives none); C: from. */
static int32_t firstNotSurround(const uint32_t* pixels, int32_t from, int32_t end, int32_t step, int32_t stride,
                                int32_t base, uint32_t surround) {
	for (int32_t it = from; step > 0 ? it < end : it >= end; it += step) {
		if (pixels[base + it * stride] != surround) {
			return it;
		}
	}
	return from;
}

/* List<Int>(x0, y0, x1, y1) */
struct Bounds {
	int32_t x0;
	int32_t y0;
	int32_t x1;
	int32_t y1;
};

static struct Bounds spriteBounds(struct ByteArray tiles, int32_t w, int32_t h, int32_t tile);

const uint32_t* PartyScreenBuilder_placeholder(struct PartyScreenBuilder* b, bool ball) {
	if (b->art->rs) {
		return PartyScreenRs_placeholder(b); // Ruby / Sapphire: no Poké Ball sprite, the background alone
	}
	uint32_t* pixels = b->pixels;
	int32_t w = b->width;
	int32_t h = b->height;
	drawBackground(b);
	eraseCancelPill(b);
	// The panel framed on both sides: its left edge (the dark margin, the frame, the rounded corners) mirrored onto
	// the right, as the game's tiles flipped horizontally.
	uint32_t surround = pixels[(h / 2) * w];
	int32_t left = firstNotSurround(pixels, 0, w / 2, 1, 1, (h / 2) * w, surround);
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < left + CORNER; ++x) {
			pixels[y * w + w - 1 - x] = pixels[y * w + x];
		}
	}
	if (ball) {
		// The ball's own pixels (not its 32x32 sprite) in the exact middle of the framed panel, in whole pixels.
		int32_t top = firstNotSurround(pixels, 0, h / 2, 1, w, w / 2, surround);
		int32_t bottom = firstNotSurround(pixels, h - 1, h / 2, -1, w, w / 2, surround);
		struct Bounds bb = spriteBounds(b->art->pokeball, BALL, BALL, 0); /* val (bx0, by0, bx1, by1) */
		int32_t x = left + (w - 2 * left - (bb.x1 - bb.x0 + 1)) / 2 - bb.x0;
		int32_t y = top + (bottom - top + 1 - (bb.y1 - bb.y0 + 1)) / 2 - bb.y0;
		struct SpriteView at = { x, y, 0, true };
		sprite(b, &at, b->art->pokeball, b->art->pokeballPalette, BALL, BALL, 0, 0, 0);
	}
	return pixels;
}

/** The bounding box (x0, y0, x1, y1) of a 4bpp sprite's drawn (non-transparent) pixels. */
static struct Bounds spriteBounds(struct ByteArray tiles, int32_t w, int32_t h, int32_t tile) {
	int32_t x0 = w;
	int32_t y0 = h;
	int32_t x1 = -1;
	int32_t y1 = -1;
	int32_t across = w / 8;
	for (int32_t ty = 0; ty < h / 8; ++ty) {
		for (int32_t tx = 0; tx < across; ++tx) {
			for (int32_t y = 0; y < 8; ++y) { /* drawTile(tiles, tile + ty * across + tx, false, false) { x, y, c -> */
				for (int32_t x = 0; x < 8; ++x) {
					int32_t c = drawTile(tiles, tile + ty * across + tx, false, false, x, y);
					if (c < 0) {
						continue;
					}
					if (c != 0) {
						x0 = x0 < tx * 8 + x ? x0 : tx * 8 + x;
						x1 = x1 > tx * 8 + x ? x1 : tx * 8 + x;
						y0 = y0 < ty * 8 + y ? y0 : ty * 8 + y;
						y1 = y1 > ty * 8 + y ? y1 : ty * 8 + y;
					}
				}
			}
		}
	}
	return (struct Bounds) { x0, y0, x1, y1 };
}

// ---- BG1: the background, with the cut --------------------------------------------------------------------

static void drawBackground(struct PartyScreenBuilder* b) {
	if (!b->backgroundDrawn) {
		const int32_t* pal = b->art->bgPalette;
		for (int32_t ty = 0; ty < 20; ++ty) {
			for (int32_t tx = 0; tx < 30; ++tx) {
				int32_t e = b->art->bgMap[ty * 32 + tx];
				for (int32_t y = 0; y < 8; ++y) { /* drawTile(..) { x, y, c -> */
					for (int32_t x = 0; x < 8; ++x) {
						int32_t c = drawTile(b->art->bgTiles, e & 0x3FF, (e & 0x400) != 0, (e & 0x800) != 0, x, y);
						if (c < 0) {
							continue;
						}
						b->background[(ty * 8 + y) * GBA_WIDTH + tx * 8 + x] =
							rgb(c == 0 ? pal[0] : colorAt(pal, PartyArt_BG_PALETTE, ((kt_shr(e, 12)) & 0xF) * 16 + c));
					}
				}
			}
		}
		b->backgroundDrawn = true;
	}
	if (isWide(b)) {
		int32_t h = b->height;
		for (int32_t y = 0; y < h; ++y) {
			int32_t sy;
			if (y < 16) {
				sy = y;
			} else if (y >= h - 16) {
				sy = HEIGHT - (h - y);
			} else {
				/* Interior stripes alternate every 2 rows in FR/LG and Emerald; 148 interior rows keep phase even. */
				sy = 16 + ((y - 16) & 1);
			}
			memcpy(b->pixels + (size_t) y * GBA_WIDTH, b->background + (size_t) sy * GBA_WIDTH,
			       GBA_WIDTH * sizeof(uint32_t));
		}
		return;
	}
	for (int32_t y = 0; y < HEIGHT; ++y) {
		for (int32_t x = 0; x < WIDTH; ++x) {
			int32_t gx = x < BG_CUT ? x - LEFT_DX : x - RIGHT_END_DX;
			b->pixels[y * WIDTH + x] = b->background[y * GBA_WIDTH + gx];
		}
	}
}

// ---- The slot boxes -------------------------------------------------------------------------------------------

static void boxPalette(const struct PartyScreenBuilder* b, const struct SlotView* slot, int32_t* p);
static void hpBar(struct PartyScreenBuilder* b, const struct SlotView* slot, const int32_t* dims, bool left, bool wide);
static void print(struct PartyScreenBuilder* b, int32_t* win, int32_t ww, int32_t wh, struct ByteArray text, int32_t x0,
                  int32_t y0, int32_t fg, int32_t shadow);
static void put(struct PartyScreenBuilder* b, int32_t x, int32_t y, uint32_t c);

/* The joins of List<Int>s drawSlot prints (C: into the builder's text). */
static void textClear(struct PartyScreenBuilder_Text* t) {
	t->size = 0;
}

static void textAdd(struct PartyScreenBuilder_Text* t, int32_t v) {
	if (t->size < PartyScreenBuilder_TEXT_BYTES) { /* no text of the games' comes near the room */
		t->data[t->size++] = (uint8_t) v;
	}
}

static void textAddAll(struct PartyScreenBuilder_Text* t, struct ByteArray a) {
	for (int32_t i = 0; i < a.size; ++i) {
		textAdd(t, a.data[i]);
	}
}

static struct ByteArray textView(const struct PartyScreenBuilder_Text* t) {
	return (struct ByteArray) { t->data, t->size };
}

static void digits(const struct PartyScreenBuilder* b, int32_t v, int32_t n, bool right, struct PartyScreenBuilder_Text* out);

static void drawSlot(struct PartyScreenBuilder* b, const struct PartyView* view, int32_t i) {
	const struct PartyArt* art = b->art;
	int32_t* window = b->window;
	const struct SlotView* slot = &view->slots[i];
	bool left = i == 0;
	bool wide = isWide(b);
	const int32_t* dims = art->infoRects[left ? 0 : 1];
	int32_t tilesW = left ? 10 : (wide ? 18 : RIGHT_TILES);
	int32_t tilesH = left ? 7 : 3;
	int32_t ww = tilesW * 8;
	int32_t wh = tilesH * 8;
	memset(window, 0, (size_t) (ww * wh) * sizeof(int32_t)); /* window.fill(0, 0, ww * wh) */
	const int32_t* map;
	if (left) {
		map = slot->egg ? art->slotMainNoHp : art->slotMain;
	} else if (slot->empty) {
		map = art->slotWideEmpty;
	} else if (slot->egg) {
		map = art->slotWideNoHp;
	} else {
		map = art->slotWide;
	}
	int32_t mapW = left ? 10 : 18;
	for (int32_t ty = 0; ty < tilesH; ++ty) {
		for (int32_t tx = 0; tx < tilesW; ++tx) {
			// On 213px the right column skips three of the HP bar's six tiles (columns 14..16 of 18); 240px keeps all 18.
			int32_t sx = left || wide || tx < CUT_COLUMN ? tx : tx + CUT_TILES;
			int32_t tile = map[ty * mapW + sx];
			for (int32_t y = 0; y < 8; ++y) { /* drawTile(art.bgTiles, tile, false, false) { x, y, c -> */
				for (int32_t x = 0; x < 8; ++x) {
					int32_t c = drawTile(art->bgTiles, tile, false, false, x, y);
					if (c < 0) {
						continue;
					}
					window[(ty * 8 + y) * ww + tx * 8 + x] = c;
				}
			}
		}
	}
	int32_t pal[16];
	boxPalette(b, slot, pal);
	if (!slot->empty) {
		int32_t shift = left || wide ? 0 : -CUT_PX; // what sits right of the cut (the HP numbers and the bar's end)
		print(b, window, ww, wh, (struct ByteArray) { slot->nickname, slot->nicknameSize }, dims[0], dims[1], 3, 2);
		if (!slot->egg) {
			if (slot->ailment == 0 || slot->ailment == PartyReader_AILMENT_PKRS) {
				textClear(&b->text); /* art.levelText + digits(slot.level, 0, false) */
				textAddAll(&b->text, art->levelText);
				digits(b, slot->level, 0, false, &b->text);
				print(b, window, ww, wh, textView(&b->text), dims[4], dims[5], 3, 2);
			}
			switch (slot->gender) {
			case 0:
				print(b, window, ww, wh, art->maleText, dims[8], dims[9], 11, 12);
				break;
			case 254:
				print(b, window, ww, wh, art->femaleText, dims[8], dims[9], 11, 12);
				break;
			}
			textClear(&b->text); /* digits(slot.hp, 3, true) + SLASH */
			digits(b, slot->hp, 3, true, &b->text);
			textAdd(&b->text, SLASH);
			print(b, window, ww, wh, textView(&b->text), dims[12] + shift, dims[13], 3, 2);
			textClear(&b->text); /* art.slashText + digits(slot.maxHp, 3, true) */
			textAddAll(&b->text, art->slashText);
			digits(b, slot->maxHp, 3, true, &b->text);
			print(b, window, ww, wh, textView(&b->text), dims[16] + shift, dims[17], 3, 2);
			hpBar(b, slot, dims, left, wide);
		}
	}
	int32_t dx = wide ? 0 : (left ? LEFT_DX : RIGHT_DX);
	int32_t dy = wide && view->idle ? 22 : 0;
	int32_t wx = (left ? GAME_LEFT_X : GAME_RIGHT_X) + dx;
	int32_t wy = (left ? GAME_LEFT_Y : GAME_RIGHT_Y + (i - 1) * 24) + dy;
	for (int32_t y = 0; y < wh; ++y) {
		for (int32_t x = 0; x < ww; ++x) {
			int32_t c = window[y * ww + x];
			if (c != 0) {
				put(b, wx + x, wy + y, rgb(colorAt(pal, 16, c)));
			}
		}
	}
	if (slot->empty) {
		return;
	}
	if (slot->hasBall) {
		sprite(b, &slot->ball, art->pokeball, art->pokeballPalette, 32, 32, slot->ball.frame * 16, dx, dy);
	}
	struct PartyArt_Icon icon;
	if (slot->hasIcon && PartyArt_icon(art, slot->iconSpecies, &icon)) { /* val (tiles, p) */
		sprite(b, &slot->icon, icon.first, icon.second, 32, 32, slot->icon.frame * 16, dx, dy);
	}
	if (slot->hasItem) {
		sprite(b, &slot->item, art->heldItem, art->heldItemPalette, 8, 8, slot->item.frame, dx, dy);
	}
	if (slot->hasStatus) {
		sprite(b, &slot->status, art->status, art->statusPalette, 32, 8, slot->status.frame * 4, dx, dy);
	}
}

/* fun load(ids, offsets) = ids.forEachIndexed { k, id -> p[offsets[k]] = buf[id] } (each table has 2 or 3 ids) */
#define load(ids, offsets) \
	do { \
		for (int32_t k = 0; k < (int32_t) (sizeof(ids) / sizeof(ids[0])); ++k) { \
			p[(offsets)[k]] = buf[(ids)[k]]; \
		} \
	} while (0)

/** The slot box's palette: the box colours LoadPartyBoxPalette picks for its state, the HP bar's and gender's.
 * C: into p (16 colours; the Kotlin's new IntArray). */
static void boxPalette(const struct PartyScreenBuilder* b, const struct SlotView* slot, int32_t* p) {
	const int32_t* buf = b->art->bgPalette;
	for (int32_t it = 0; it < 16; ++it) {
		p[it] = buf[3 * 16 + it];
	}
	int32_t f = slot->palFlags;
	bool sel = (f & PartyReader_PAL_SELECTED) != 0;
	if ((f & PartyReader_PAL_NO_MON) != 0) {
		load(NO_MON, NO_MON_OFFSETS);
	} else if ((f & PartyReader_PAL_TO_SOFTBOIL) != 0 || (f & PartyReader_PAL_TO_SWITCH) != 0) {
		load(SELECTED_FOR_ACTION_1, OFFSETS_1);
		if (sel) {
			load(CURR_SELECTION_2, OFFSETS_2);
		} else {
			load(SELECTED_FOR_ACTION_2, OFFSETS_2);
		}
	} else if ((f & PartyReader_PAL_SWITCHING) != 0) {
		load(SELECTED_FOR_ACTION_1, OFFSETS_1);
		load(SELECTED_FOR_ACTION_2, OFFSETS_2);
	} else if ((f & PartyReader_PAL_FAINTED) != 0) {
		if (sel) {
			load(CURR_SELECTION_FAINTED, OFFSETS_1);
			load(CURR_SELECTION_2, OFFSETS_2);
		} else {
			load(FAINTED_1, OFFSETS_1);
			load(FAINTED_2, OFFSETS_2);
		}
	} else if (sel) {
		load(CURR_SELECTION_1, OFFSETS_1);
		load(CURR_SELECTION_2, OFFSETS_2);
	} else if (!slot->empty) {
		load(EMPTY_SLOT_1, OFFSETS_1);
		load(EMPTY_SLOT_2, OFFSETS_2);
	}
	if (!slot->empty && !slot->egg) {
		if (slot->gender == 254) {
			load(FEMALE, GENDER_OFFSETS);
		} else {
			load(MALE, GENDER_OFFSETS);
		}
		switch (PartyScreenBuilder_hpBarLevel(slot->hp, slot->maxHp)) {
		case 3:
		case 4:
			load(HP_GREEN, HP_OFFSETS);
			break;
		case 2:
			load(HP_YELLOW, HP_OFFSETS);
			break;
		default:
			load(HP_RED, HP_OFFSETS);
			break;
		}
	}
}

#undef load

/* fun fill(c, fx, fy, w, h): C: on the builder's window, ww its row. Kotlin: throws for an index outside the window's
 * room (no info rect of the games' gives one); C: such a pixel is left out. */
static void fill(int32_t* window, int32_t ww, int32_t c, int32_t fx, int32_t fy, int32_t w, int32_t h) {
	for (int32_t yy = fy; yy < fy + h; ++yy) {
		for (int32_t xx = fx; xx < fx + w; ++xx) {
			int32_t at = yy * ww + xx;
			if (at >= 0 && at < WINDOW_SIZE) {
				window[at] = c;
			}
		}
	}
}

/** DisplayPartyPokemonHPBar into the window, over the right column's bar (full 48px on 240px, 24px on 213px). */
static void hpBar(struct PartyScreenBuilder* b, const struct SlotView* slot, const int32_t* dims, bool left, bool wide) {
	int32_t x = dims[20];
	int32_t y = dims[21];
	int32_t full = left || wide ? dims[22] : dims[22] - CUT_PX;
	int32_t ww = left ? 80 : (wide ? 18 : RIGHT_TILES) * 8;
	int32_t f = PartyScreenBuilder_scaledFraction(slot->hp, slot->maxHp, full);
	fill(b->window, ww, HP_OFFSETS[1], x, y, f, 1);
	fill(b->window, ww, HP_OFFSETS[0], x, y + 1, f, 2);
	if (f != full) {
		fill(b->window, ww, 0x0D, x + f, y, full - f, 1);
		fill(b->window, ww, 0x02, x + f, y + 1, full - f, 2);
	}
}

// ---- CANCEL and the message box ---------------------------------------------------------------------------------

static int32_t textWidth(struct ByteArray text, const struct Gen3Font* font, int32_t spacing);
static void glyphs(struct ByteArray text, const struct Gen3Font* font, int32_t spacing, int32_t x0, int32_t y0,
                   int32_t maxX, int32_t maxY, void (*out)(void* context, int32_t x, int32_t y, int32_t v),
                   void* context);

/* drawCancel's and drawMessage's glyphs lambda { x, y, v -> put(x, y, rgb(p[if (v == 1) fg else shadow])) }: its
 * captures (drawCancel's fg and shadow are 3 and 2). */
struct PutContext {
	struct PartyScreenBuilder* b;
	const int32_t* p;
	int32_t fg;
	int32_t shadow;
};

static void putGlyph(void* context, int32_t x, int32_t y, int32_t v) {
	struct PutContext* c = context;
	put(c->b, x, y, rgb(c->p[v == 1 ? c->fg : c->shadow]));
}

static void drawCancel(struct PartyScreenBuilder* b, const struct PartyView* view) {
	const struct PartyArt* art = b->art;
	bool selected = view->cursor == PartyReader_SLOT_CANCEL;
	const int32_t* pal = art->bgPalette;
	for (int32_t ty = 0; ty < 2; ++ty) {
		for (int32_t tx = 0; tx < 7; ++tx) {
			int32_t e = art->cancelMap[ty * 7 + tx];
			int32_t bank = selected ? 2 : 1; // AnimatePartySlot(SLOT_CANCEL): SetBgTilemapPalette 1 / 2
			for (int32_t y = 0; y < 8; ++y) { /* drawTile(..) { x, y, c -> */
				for (int32_t x = 0; x < 8; ++x) {
					int32_t c = drawTile(art->bgTiles, e & 0x3FF, (e & 0x400) != 0, (e & 0x800) != 0, x, y);
					if (c < 0) {
						continue;
					}
					put(b, CANCEL_X + RIGHT_END_DX + tx * 8 + x, CANCEL_Y + ty * 8 + y,
					    rgb(c == 0 ? pal[0] : pal[bank * 16 + c]));
				}
			}
		}
	}
	// The CANCEL window (24, 17), 6x2 tiles, palette 3: FONT_SMALL centred in 48 pixels from 3.
	int32_t w = textWidth(art->cancelText, art->smallFont, art->smallSpacing);
	int32_t p[16];
	for (int32_t it = 0; it < 16; ++it) {
		p[it] = art->bgPalette[3 * 16 + it];
	}
	struct PutContext c = { b, p, 3, 2 };
	glyphs(art->cancelText, art->smallFont, art->smallSpacing, CANCEL_TEXT_X + RIGHT_END_DX + 3 + (48 - w) / 2,
	       CANCEL_Y + 1, WIDTH, HEIGHT, putGlyph, &c);
}

/* drawMessage's fun frameTile(n, px, py, clipRight = WIDTH): C: clipRight given by every caller. */
static void frameTile(struct PartyScreenBuilder* b, struct ByteArray frameTiles, const int32_t* framePal, int32_t n,
                      int32_t px, int32_t py, int32_t clipRight) {
	for (int32_t y = 0; y < 8; ++y) { /* drawTile(frameTiles, n, false, false) { x, y, c -> */
		for (int32_t x = 0; x < 8; ++x) {
			int32_t c = drawTile(frameTiles, n, false, false, x, y);
			if (c < 0) {
				continue;
			}
			if (c != 0 && px + x < clipRight) {
				put(b, px + x, py + y, rgb(framePal[c]));
			}
		}
	}
}

/**
 * The message window with the frame around it (DrawStdFrameWithCustomTileAndPalette), its text in FONT_NORMAL. 17
 * tiles wide; a longer message (FR's "Choose a POKéMON or CANCEL.") widens it, to the right up to the CANCEL
 * button's Poké Ball, then to the left up to the screen's edge (the frame tiles' outer columns are empty).
 */
static void drawMessage(struct PartyScreenBuilder* b, const struct PartyView* view) {
	const struct PartyArt* art = b->art;
	struct ByteArray prompt = { view->prompt, view->promptSize };
	if (prompt.size == 0 && !view->promptBox) {
		return;
	}
	int32_t need = textWidth(prompt, art->normalFont, art->normalSpacing);
	int32_t w = MESSAGE_TILES * 8 > need ? MESSAGE_TILES * 8 : need;
	int32_t left = MESSAGE_X < MESSAGE_RIGHT - w ? MESSAGE_X : MESSAGE_RIGHT - w;
	left = left < MESSAGE_MIN_X ? MESSAGE_MIN_X : left; /* coerceAtLeast */
	int32_t top = MESSAGE_Y;
	int32_t h = 16;
	struct ByteArray frameTiles;
	const int32_t* framePal;
	if (art->release->userFrame) {
		/* frameType.coerceIn(0, frameTiles.size - 1): Kotlin: throws for no frames (Emerald has 20); C: no box */
		if (art->assets->frameTilesSize < 1) {
			return;
		}
		int32_t t = kt_coerce_in(view->frameType, 0, art->assets->frameTilesSize - 1);
		frameTiles = art->assets->frameTiles[t];
		framePal = art->assets->framePalettes[t];
	} else {
		if (!art->hasStdFrame) { /* art.stdFrame ?: return */
			return;
		}
		frameTiles = art->stdFrame;
		framePal = art->messagePalette;
	}
	frameTile(b, frameTiles, framePal, 0, left - 8, top - 8, WIDTH);
	frameTile(b, frameTiles, framePal, 2, left + w, top - 8, WIDTH);
	frameTile(b, frameTiles, framePal, 6, left - 8, top + h, WIDTH);
	frameTile(b, frameTiles, framePal, 8, left + w, top + h, WIDTH);
	for (int32_t k = 0; k < (w + 7) / 8; ++k) {
		frameTile(b, frameTiles, framePal, 1, left + k * 8, top - 8, left + w);
		frameTile(b, frameTiles, framePal, 7, left + k * 8, top + h, left + w);
	}
	for (int32_t k = 0; k < 2; ++k) {
		frameTile(b, frameTiles, framePal, 3, left - 8, top + k * 8, WIDTH);
		frameTile(b, frameTiles, framePal, 5, left + w, top + k * 8, WIDTH);
	}
	const int32_t* tp = art->messagePalette;
	int32_t fg = art->normalColors[0]; /* val (fg, bg, shadow) = Triple(..) */
	int32_t bg = art->normalColors[1];
	int32_t shadow = art->normalColors[2];
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w; ++x) {
			put(b, left + x, top + y, rgb(tp[bg]));
		}
	}
	struct PutContext c = { b, tp, fg, shadow };
	glyphs(prompt, art->normalFont, art->normalSpacing, left, top + art->release->messageY, left + w, top + h, putGlyph,
	       &c);
}

// ---- Drawing helpers --------------------------------------------------------------------------------------

/** A 4bpp sprite ([w] x [h], 1D tiles from [tile]) at its place on the game's screen, moved by ([dx], [dy]). */
static void sprite(struct PartyScreenBuilder* b, const struct SpriteView* s, struct ByteArray tiles, const int32_t* pal,
                   int32_t w, int32_t h, int32_t tile, int32_t dx, int32_t dy) {
	if (!s->visible) {
		return;
	}
	int32_t across = w / 8;
	for (int32_t ty = 0; ty < h / 8; ++ty) {
		for (int32_t tx = 0; tx < across; ++tx) {
			for (int32_t y = 0; y < 8; ++y) { /* drawTile(tiles, tile + ty * across + tx, false, false) { x, y, c -> */
				for (int32_t x = 0; x < 8; ++x) {
					int32_t c = drawTile(tiles, tile + ty * across + tx, false, false, x, y);
					if (c < 0) {
						continue;
					}
					if (c != 0) {
						put(b, s->x + dx + tx * 8 + x, s->y + dy + ty * 8 + y, rgb(pal[c]));
					}
				}
			}
		}
	}
}

/* private inline fun drawTile(tiles, tile, hflip, vflip, out: (Int, Int, Int) -> Unit): C: the body of its loop for
 * pixel (x, y): the colour index c it gives out, or -1 where its loop goes on without calling out (past the tiles).
 * Each caller runs the loop (y 0..7, then x 0..7) and the lambda's body. Kotlin: throws for a negative offset (no
 * tile number of the games' gives one); C: -1 there too. */
static int32_t drawTile(struct ByteArray tiles, int32_t tile, bool hflip, bool vflip, int32_t x, int32_t y) {
	int32_t sx = hflip ? 7 - x : x;
	int32_t sy = vflip ? 7 - y : y;
	int64_t o = (int64_t) tile * 32 + sy * 4 + sx / 2;
	if (o >= tiles.size || o < 0) {
		return -1;
	}
	/* (tiles[o].toInt() shr (4 * (sx and 1))) and 0xF: the byte's sign bits are masked off */
	return (tiles.data[o] >> (4 * (sx & 1))) & 0xF;
}

/* print's lambda { x, y, v -> if (x >= 0 && y >= 0) win[y * ww + x] = if (v == 1) fg else shadow }: its captures. */
struct WindowContext {
	int32_t* win;
	int32_t ww;
	int32_t fg;
	int32_t shadow;
};

static void putWindow(void* context, int32_t x, int32_t y, int32_t v) {
	struct WindowContext* c = context;
	if (x >= 0 && y >= 0) {
		c->win[y * c->ww + x] = v == 1 ? c->fg : c->shadow;
	}
}

/** AddTextPrinterParameterized3 into a box window: FONT_SMALL, colour indices [fg] and [shadow], clipped to it. */
static void print(struct PartyScreenBuilder* b, int32_t* win, int32_t ww, int32_t wh, struct ByteArray text, int32_t x0,
                  int32_t y0, int32_t fg, int32_t shadow) {
	struct WindowContext c = { win, ww, fg, shadow };
	glyphs(text, b->art->smallFont, b->art->smallSpacing, x0, y0, ww, wh, putWindow, &c);
}

/** The glyphs of [text] from ([x0], [y0]); [out] gets each letter (1) and shadow (2) pixel inside [maxX] x [maxY].
 * C: out is a function with one context (the Kotlin's inline lambda). */
static void glyphs(struct ByteArray text, const struct Gen3Font* font, int32_t spacing, int32_t x0, int32_t y0,
                   int32_t maxX, int32_t maxY, void (*out)(void* context, int32_t x, int32_t y, int32_t v),
                   void* context) {
	int32_t x = x0;
	int32_t i = 0;
	while (i < text.size) {
		int32_t g = text.data[i++];
		if (g == CONTROL) {
			i += 2;
			continue;
		}
		if (g == PLACEHOLDER) {
			i++;
			continue;
		}
		if (g == EXTRA_SYMBOL) {
			g = 0x100 + (i < text.size ? text.data[i] : 0); /* text.getOrElse(i++) { 0 } */
			i++;
		} else if (g == NEWLINE) {
			break;
		}
		int32_t gw = Gen3Font_width(font, g);
		for (int32_t gy = 0; gy < 16; ++gy) {
			for (int32_t gx = 0; gx < gw; ++gx) {
				int32_t v = Gen3Font_pixel(font, g, gx, gy);
				if (v != 1 && v != 2) {
					continue;
				}
				int32_t px = x + gx;
				int32_t py = y0 + gy;
				if (px < maxX && py < maxY) {
					out(context, px, py, v);
				}
			}
		}
		x += gw + spacing;
	}
}

static int32_t textWidth(struct ByteArray text, const struct Gen3Font* font, int32_t spacing) {
	int32_t sum = 0; /* text.sumOf { font.width(it) + spacing } */
	for (int32_t i = 0; i < text.size; ++i) {
		sum += Gen3Font_width(font, text.data[i]) + spacing;
	}
	return sum;
}

/** ConvertIntToDecimalStringN: left-aligned, or right-aligned in [n] places padded with the release's pad.
 * C: added to out (the Kotlin's new list). */
static void digits(const struct PartyScreenBuilder* b, int32_t v, int32_t n, bool right, struct PartyScreenBuilder_Text* out) {
	char s[16];
	int32_t size = snprintf(s, sizeof(s), "%ld", (long) v); /* v.toString() */
	if (right && size < n) { /* List(n - s.size) { art.release.numberPad } + s */
		for (int32_t it = 0; it < n - size; ++it) {
			textAdd(out, b->art->release->numberPad);
		}
	}
	for (int32_t it = 0; it < size; ++it) { /* .map { 0xA1 + (it - '0') } */
		textAdd(out, 0xA1 + (s[it] - '0'));
	}
}

static void put(struct PartyScreenBuilder* b, int32_t x, int32_t y, uint32_t c) {
	if (x >= 0 && x < b->width && y >= 0 && y < b->height) {
		b->pixels[y * b->width + x] = c;
	}
}

/* ---- companion object ---- */

#undef rgb

/* fun e(v) = (v shl 3) or (v shr 2) */
static uint32_t e(int32_t v) {
	return ((uint32_t) v << 3) | (uint32_t) kt_shr(v, 2);
}

uint32_t PartyScreenBuilder_rgb(int32_t c) {
	return (0xFFu << 24) | (e(c & 31) << 16) | (e(kt_shr(c, 5) & 31) << 8) | e(kt_shr(c, 10) & 31);
}

int32_t PartyScreenBuilder_scaledFraction(int32_t hp, int32_t max, int32_t scale) {
	if (max <= 0) {
		return 0;
	}
	/* hp * scale with Int's wrap-around */
	int32_t f = kt_coerce_in((int32_t) ((uint32_t) hp * (uint32_t) scale) / max, 0, scale);
	return f == 0 && hp > 0 ? 1 : f;
}

int32_t PartyScreenBuilder_hpBarLevel(int32_t hp, int32_t max) {
	if (hp == max) {
		return 4;
	}
	int32_t f = PartyScreenBuilder_scaledFraction(hp, max, 48);
	if (f > 24) {
		return 3;
	}
	if (f > 9) {
		return 2;
	}
	if (f > 0) {
		return 1;
	}
	return 0;
}
