/* PartyScreenRs.c: the idle party and the placeholder for Ruby / Sapphire (see PartyScreenRs.h). */
#include "party/PartyScreenRs.h"

#include "kotlin.h"
#include "party/PartyArt.h"

#include <string.h>

#define GBA_WIDTH 240
#define GBA_HEIGHT 160

/** 213 wide: the game's columns 205..231 (the right boxes' plain middle) are left out. */
#define CUT_FROM 205
#define CUT_PX 27
/** 240x180: the game's picture 10 rows down, the stripes repeated above and below it. */
#define WIDE_DY 10
/** The background's border rows (tile row 0, and row 19 flipped) and its stripes between (one-pixel rows). */
#define BORDER 8

/** The boxes' palette banks (party_menu.c sub_806BF24): a box, a fainted Pokémon's. */
#define BANK_BOX 3
#define BANK_FAINTED 5
/** BG0's palettes: the HP bar's label and end, its fill by HP (green, yellow, red); "Lv" and the gender signs. */
#define BANK_HP_LABEL 3
#define BANK_HP_GREEN 4
#define BANK_HP_YELLOW 5
#define BANK_HP_RED 6
#define BANK_TEXT 0

/** gPartyMenuHpBar_Gfx's tiles (from BG0 tile 0x100): the bar n pixels full (0..8), "HP" (two), its end. */
#define HP_FULL_TILE 8
#define HP_LABEL_TILE 9
#define HP_END_TILE 11
#define HP_BAR_TILES 6
#define HP_BAR_PX (HP_BAR_TILES * 8)
/** The right column's bar on 213 columns. */
#define HP_BAR_CUT_PX 21
/** gPartyMenuOrderText_Gfx's tiles (from BG0 tile 0x10C): "Lv" (0x14C), the male (0x14E) and female (0x150) signs. */
#define LV_TILE 0x40
#define MALE_TILE 0x42
#define FEMALE_TILE 0x44

/** font 4's tiles of a character with no top (letters and digits), and the digits' and slash's characters. */
#define DIGIT_0 0xA1
#define SLASH 0xBA
#define EOS 0xFF
/** The fonts' pixels: the letter and its shadow (ApplyColors_ShadowedFont), and the colours the sprites print in. */
#define PIXEL_FG 0xF
#define PIXEL_SHADOW 0xE
#define TEXT_FG 15
#define TEXT_SHADOW 1
/** Font 3's digit width, which the HP string measures with (its numbers drawn in font 4). */
#define FONT3_DIGIT 6

/* ---- where things are on the game's screen (gba-duo-research pret/rs-party-menus.md D, the standard layout) ---- */

/* The boxes' top-left corners (gUnknown_083769A8, tiles), BG3 drawn one pixel lower (BG3VOFS -1). */
static void boxAt(int32_t slot, int32_t* x, int32_t* y) {
	*x = slot == 0 ? 0 : 88;
	*y = (slot == 0 ? 24 : 8 + (slot - 1) * 24) + 1;
}

/* The BG0 anchor (gUnknown_08376738, tiles): "Lv" or the status at (x - 1, y + 1), the gender at (x + 3, y + 1). */
static void anchorAt(int32_t slot, int32_t* tx, int32_t* ty) {
	*tx = slot == 0 ? 6 : 17;
	*ty = slot == 0 ? 5 : 2 + (slot - 1) * 3;
}

/* The HP bar's first tile (gUnknown_08376858): its label the two tiles before, its end the tile after. */
static void hpBarAt(int32_t slot, int32_t* tx, int32_t* ty) {
	*tx = slot == 0 ? 4 : 23;
	*ty = slot == 0 ? 7 : 2 + (slot - 1) * 3;
}

/* The slot's text window (PartyMonTextSettings, x 8): the name at +(24, 0), the level's digits at +(40, 16). */
static void textAt(int32_t slot, int32_t* x, int32_t* y) {
	*x = slot == 0 ? 8 : 96;
	*y = slot == 0 ? 32 : 8 + (slot - 1) * 24;
}

/* The HP numbers' row (PartyMonOAMSettings): the window's lower row at +(37, 32) (slot 0), +(101, 16). */
static void hpTextAt(int32_t slot, int32_t* x, int32_t* y) {
	int32_t bx, by;
	textAt(slot, &bx, &by);
	*x = bx + (slot == 0 ? 37 : 101);
	*y = by + (slot == 0 ? 32 : 16);
}

/* The icon's top-left corner (gUnknown_08376678's centres less 16) and the held item's (centre x, centre y + 6). */
static void iconAt(int32_t slot, int32_t* x, int32_t* y) {
	*x = slot == 0 ? 0 : 88;
	*y = slot == 0 ? 24 : 2 + (slot - 1) * 24;
}

/* ---- drawing ---- */

struct Rs {
	struct PartyScreenBuilder* b;
	const struct PartyArt* art;
	const struct PartyArtRs* rs;
	bool cut;  /* 213 wide */
	bool wide; /* 240x180 */
};

static uint32_t rgb(int32_t c) {
	return PartyScreenBuilder_rgb(c);
}

/* A 4bpp tile's colour index at (x, y), -1 past the tiles. */
static int32_t tilePixel(struct ByteArray tiles, int32_t tile, bool hflip, bool vflip, int32_t x, int32_t y) {
	int32_t sx = hflip ? 7 - x : x;
	int32_t sy = vflip ? 7 - y : y;
	int64_t o = (int64_t) tile * 32 + sy * 4 + sx / 2;
	if (tile < 0 || o >= tiles.size) {
		return -1;
	}
	return (tiles.data[o] >> (4 * (sx & 1))) & 0xF;
}

static void putOut(struct Rs* r, int32_t x, int32_t y, uint32_t c) {
	struct PartyScreenBuilder* b = r->b;
	if (x >= 0 && x < b->width && y >= 0 && y < b->height) {
		b->pixels[y * b->width + x] = c;
	}
}

/* A pixel at the game's (x, y), where it goes on the picture (nothing where the cut leaves it out). */
static void put(struct Rs* r, int32_t x, int32_t y, uint32_t c) {
	if (r->cut) {
		if (x >= CUT_FROM && x < CUT_FROM + CUT_PX) {
			return;
		}
		putOut(r, x >= CUT_FROM ? x - CUT_PX : x, y, c);
	} else {
		putOut(r, x, r->wide ? y + WIDE_DY : y, c);
	}
}

/* A 4bpp tile at the game's (px, py), colours from [pal] (16 of them), index 0 left as it is. [out] true: at the
 * picture's own (px, py) instead (what the cut draws again). */
static void tile(struct Rs* r, struct ByteArray tiles, int32_t t, const int32_t* pal, int32_t px, int32_t py,
                 bool hflip, bool vflip, bool out) {
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			int32_t c = tilePixel(tiles, t, hflip, vflip, x, y);
			if (c > 0) {
				if (out) {
					putOut(r, px + x, py + y, rgb(pal[c]));
				} else {
					put(r, px + x, py + y, rgb(pal[c]));
				}
			}
		}
	}
}

/** BG1, the background: drawn once into b->background (the game's 240x160), then laid out on the picture. */
static void background(struct Rs* r) {
	struct PartyScreenBuilder* b = r->b;
	const struct PartyArt* art = r->art;
	if (!b->backgroundDrawn) {
		for (int32_t ty = 0; ty < 20; ++ty) {
			for (int32_t tx = 0; tx < 30; ++tx) {
				int32_t e = art->bgMap[ty * 32 + tx];
				int32_t bank = (e >> 12) & 0xF;
				for (int32_t y = 0; y < 8; ++y) {
					for (int32_t x = 0; x < 8; ++x) {
						int32_t c = tilePixel(art->bgTiles, e & 0x3FF, (e & 0x400) != 0, (e & 0x800) != 0, x, y);
						int32_t color = c <= 0 ? art->bgPalette[0] : art->bgPalette[bank * 16 + c];
						b->background[(ty * 8 + y) * GBA_WIDTH + tx * 8 + x] = rgb(color);
					}
				}
			}
		}
		b->backgroundDrawn = true;
	}
	int32_t w = b->width;
	int32_t h = b->height;
	for (int32_t y = 0; y < h; ++y) {
		int32_t sy = y;
		if (r->wide) {
			// The stripes alternate every row: a row of them keeps the phase of the game's rows around it.
			int32_t gy = y - WIDE_DY;
			sy = y < BORDER ? y : y >= h - BORDER ? GBA_HEIGHT - (h - y) : (gy >= BORDER && gy < GBA_HEIGHT - BORDER)
			                                                                   ? gy
			                                                                   : BORDER + ((gy - BORDER) & 1);
		}
		for (int32_t x = 0; x < w; ++x) {
			int32_t sx = r->cut && x >= CUT_FROM ? x + CUT_PX : x;
			b->pixels[y * w + x] = b->background[sy * GBA_WIDTH + sx];
		}
	}
}

/** BG3: a slot's box, its tile map in one palette bank. */
static void box(struct Rs* r, int32_t slot, const struct SlotView* view) {
	const struct PartyArt* art = r->art;
	const int32_t* map;
	int32_t mw, mh;
	if (slot == 0) {
		map = r->rs->slotMain;
		mw = 11;
		mh = 7;
	} else {
		map = view->empty ? r->rs->slotWideEmpty : r->rs->slotWide;
		mw = 19;
		mh = 3;
	}
	int32_t bank = !view->empty && !view->egg && view->hp == 0 ? BANK_FAINTED : BANK_BOX;
	int32_t x0, y0;
	boxAt(slot, &x0, &y0);
	for (int32_t ty = 0; ty < mh; ++ty) {
		for (int32_t tx = 0; tx < mw; ++tx) {
			tile(r, art->bgTiles, map[ty * mw + tx], art->bgPalette + bank * 16, x0 + tx * 8, y0 + ty * 8, false, false,
			     false);
		}
	}
}

/** A BG0 tile of the order text (palette 0) at the game's tile (tx, ty). */
static void orderTile(struct Rs* r, int32_t t, int32_t tx, int32_t ty) {
	tile(r, r->rs->orderText, t, r->art->bgPalette + BANK_TEXT * 16, tx * 8, ty * 8, false, false, false);
}

/** The bar: [length] pixels from (x, y), [filled] of them full, in tiles 0 (empty) and 8 (full)'s columns. */
static void hpFill(struct Rs* r, int32_t x, int32_t y, int32_t length, int32_t filled, const int32_t* pal, bool out) {
	for (int32_t i = 0; i < length; ++i) {
		int32_t t = i < filled ? HP_FULL_TILE : 0;
		for (int32_t row = 0; row < 8; ++row) {
			int32_t c = tilePixel(r->rs->hpBar, t, false, false, i % 8, row);
			if (c > 0) {
				if (out) {
					putOut(r, x + i, y + row, rgb(pal[c]));
				} else {
					put(r, x + i, y + row, rgb(pal[c]));
				}
			}
		}
	}
}

/** BG0: the slot's status or "Lv", its gender, its HP bar. */
static void bg0(struct Rs* r, int32_t slot, const struct SlotView* view) {
	const struct PartyArt* art = r->art;
	int32_t ax, ay;
	anchorAt(slot, &ax, &ay);
	bool status = view->ailment != 0 && view->ailment != PartyReader_AILMENT_PKRS;
	if (status) {
		for (int32_t i = 0; i < 4; ++i) {
			tile(r, art->status, 4 * (view->ailment - 1) + i, art->statusPalette, (ax - 1 + i) * 8, (ay + 1) * 8, false,
			     false, false);
		}
	} else {
		orderTile(r, LV_TILE, ax - 1, ay + 1);
	}
	if (view->gender == 0 || view->gender == 254) {
		orderTile(r, view->gender == 0 ? MALE_TILE : FEMALE_TILE, ax + 3, ay + 1);
	}
	int32_t bx, by;
	hpBarAt(slot, &bx, &by);
	const int32_t* label = art->bgPalette + BANK_HP_LABEL * 16;
	tile(r, r->rs->hpBar, HP_LABEL_TILE, label, (bx - 2) * 8, by * 8, false, false, false);
	tile(r, r->rs->hpBar, HP_LABEL_TILE + 1, label, (bx - 1) * 8, by * 8, false, false, false);
	tile(r, r->rs->hpBar, HP_END_TILE, label, (bx + HP_BAR_TILES) * 8, by * 8, false, false, false);
	int32_t level = PartyScreenBuilder_hpBarLevel(view->hp, view->maxHp);
	int32_t bank = level >= 3 ? BANK_HP_GREEN : level == 2 ? BANK_HP_YELLOW : BANK_HP_RED;
	const int32_t* fill = art->bgPalette + bank * 16;
	if (r->cut && slot != 0) {
		// 21 pixels instead of 48, at the same place (the cut leaves its end tile next to it).
		hpFill(r, bx * 8, by * 8, HP_BAR_CUT_PX,
		       PartyScreenBuilder_scaledFraction(view->hp, view->maxHp, HP_BAR_CUT_PX), fill, true);
	} else {
		hpFill(r, bx * 8, by * 8, HP_BAR_PX, PartyScreenBuilder_scaledFraction(view->hp, view->maxHp, HP_BAR_PX), fill,
		       false);
	}
}

/** A 32x32 or 8x8 sprite (1D tiles from [first]) at the game's (x, y), colour index 0 transparent. */
static void sprite(struct Rs* r, struct ByteArray tiles, int32_t first, int32_t w, int32_t h, const int32_t* pal,
                   int32_t x, int32_t y) {
	int32_t across = w / 8;
	for (int32_t ty = 0; ty < h / 8; ++ty) {
		for (int32_t tx = 0; tx < across; ++tx) {
			tile(r, tiles, first + ty * across + tx, pal, x + tx * 8, y + ty * 8, false, false, false);
		}
	}
}

/* font 4: a character's lower tile (sFontType1Map[2c + 1]) and upper tile; its width (the lower tile's). */
static int32_t font4Tile(const struct PartyArtRs* rs, int32_t c, int32_t half) {
	int32_t at = c * 2 + half;
	return at >= 0 && at < rs->font4Map.size ? rs->font4Map.data[at] : -1;
}

static int32_t font4Width(const struct PartyArtRs* rs, int32_t c) {
	int32_t t = font4Tile(rs, c, 1);
	return t >= 0 && t < rs->font4Widths.size ? rs->font4Widths.data[t] : 0;
}

/* One glyph's tile (8 rows) at (x, y) in the sprites' white and shadow, its first [width] columns. */
static void glyphTile(struct Rs* r, int32_t t, int32_t width, int32_t x, int32_t y, bool out) {
	const int32_t* pal = r->rs->fontPalette;
	for (int32_t row = 0; row < 8; ++row) {
		for (int32_t col = 0; col < width && col < 8; ++col) {
			int32_t c = tilePixel(r->rs->font4Glyphs, t, false, false, col, row);
			if (c != PIXEL_FG && c != PIXEL_SHADOW) {
				continue;
			}
			uint32_t color = rgb(pal[c == PIXEL_FG ? TEXT_FG : TEXT_SHADOW]);
			if (out) {
				putOut(r, x + col, y + row, color);
			} else {
				put(r, x + col, y + row, color);
			}
		}
	}
}

/** Text in font 4 from (x, y): both tiles of each character ([both]), or its lower tile alone at y; where it ends. */
static int32_t text(struct Rs* r, const uint8_t* s, int32_t n, int32_t x, int32_t y, bool both, bool out) {
	const struct PartyArtRs* rs = r->rs;
	for (int32_t i = 0; i < n && s[i] != EOS; ++i) {
		int32_t c = s[i];
		int32_t w = font4Width(rs, c);
		if (both) {
			glyphTile(r, font4Tile(rs, c, 0), w, x, y, out);
			glyphTile(r, font4Tile(rs, c, 1), w, x, y + 8, out);
		} else {
			glyphTile(r, font4Tile(rs, c, 1), w, x, y, out);
		}
		x += w;
	}
	return x;
}

/* v as the game's digits, into out (at most 5); their count. */
static int32_t digits(int32_t v, uint8_t* out) {
	if (v < 0) {
		v = 0;
	}
	uint8_t rev[8];
	int32_t n = 0;
	do {
		rev[n++] = (uint8_t) (DIGIT_0 + v % 10);
		v /= 10;
	} while (v > 0 && n < 5);
	for (int32_t i = 0; i < n; ++i) {
		out[i] = rev[n - 1 - i];
	}
	return n;
}

/** The sprites' text: the name, the level (not with a status), the HP ("cur/max", measured in font 3's widths). */
static void slotText(struct Rs* r, int32_t slot, const struct SlotView* view) {
	int32_t x, y;
	textAt(slot, &x, &y);
	text(r, view->nickname, view->nicknameSize, x + 24, y, true, false);
	if (view->egg) {
		return;
	}
	uint8_t d[8];
	bool status = view->ailment != 0 && view->ailment != PartyReader_AILMENT_PKRS;
	if (!status) {
		text(r, d, digits(view->level, d), x + 32 + 8, y + 16, false, false);
	}
	int32_t hx, hy;
	hpTextAt(slot, &hx, &hy);
	// On 213 columns the right column's numbers are drawn on the picture itself, 27 pixels to the left.
	bool out = r->cut && slot != 0;
	if (out) {
		hx -= CUT_PX;
	}
	/* [FC 13 (15 - w)] cur "/" [FC 13 (35 - w)] max */
	int32_t n = digits(view->hp, d);
	int32_t end = text(r, d, n, hx + 15 - FONT3_DIGIT * n, hy, false, out);
	static const uint8_t slash[] = { SLASH };
	text(r, slash, 1, end, hy, false, out);
	n = digits(view->maxHp, d);
	text(r, d, n, hx + 35 - FONT3_DIGIT * n, hy, false, out);
}

/** OBJ: the icon (its frame of two) and the held item. */
static void slotSprites(struct Rs* r, int32_t slot, const struct SlotView* view) {
	const struct PartyArt* art = r->art;
	int32_t x, y;
	iconAt(slot, &x, &y);
	struct PartyArt_Icon icon;
	if (view->hasIcon && view->icon.visible && PartyArt_icon(art, view->iconSpecies, &icon)) {
		sprite(r, icon.first, view->icon.frame * 16, 32, 32, icon.second, x, y);
	}
	if (view->hasItem && view->item.visible) {
		sprite(r, art->heldItem, view->item.frame, 8, 8, art->heldItemPalette, x + 16, y + 22);
	}
}

static void init(struct Rs* r, struct PartyScreenBuilder* b) {
	r->b = b;
	r->art = b->art;
	r->rs = b->art->rs;
	r->wide = b->width >= PartyScreenBuilder_WIDE_WIDTH && b->height >= PartyScreenBuilder_WIDE_HEIGHT;
	r->cut = !r->wide && b->width < GBA_WIDTH;
}

const uint32_t* PartyScreenRs_build(struct PartyScreenBuilder* b, const struct PartyView* view) {
	struct Rs r;
	init(&r, b);
	background(&r);
	for (int32_t i = 0; i < 6; ++i) {
		box(&r, i, &view->slots[i]);
	}
	for (int32_t i = 0; i < 6; ++i) {
		const struct SlotView* slot = &view->slots[i];
		if (!slot->empty && !slot->egg) {
			bg0(&r, i, slot);
		}
	}
	for (int32_t i = 0; i < 6; ++i) {
		const struct SlotView* slot = &view->slots[i];
		if (!slot->empty) {
			slotSprites(&r, i, slot);
			slotText(&r, i, slot);
		}
	}
	return b->pixels;
}

const uint32_t* PartyScreenRs_placeholder(struct PartyScreenBuilder* b) {
	struct Rs r;
	init(&r, b);
	background(&r);
	return b->pixels;
}
