/* BattleButtons.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleButtons.kt (the comments on the
 * type are in BattleButtons.h). The companion's constants come first here: C needs them before the functions. */
#include "BattleButtons.h"

#include "BattleBand.h"

#include <stddef.h>

#define rgb BattleBandBuilder_rgb

/* ---- companion object ---- */

#define WIN_ACTION_MENU 2
#define LINE 16
#define PAD 8
#define ICON_GAP 3
#define PP_NORMAL 3
#define SLOT_COLUMNS 18
#define SLOT_MIDDLE 8
#define SHEET_TILES 16
#define MOVE_TYPE_WIDTH 32
#define MOVE_TYPE_HEIGHT 16
#define MOVE_TYPE_TILES_X 4
#define MOVE_TYPE_TILES (MOVE_TYPE_TILES_X * 2)
/** The box's text colours, as the party menu prints a Pokémon's name into it. */
#define INK 3
#define INK_SHADOW 2
#define NEWLINE 0xFE
#define PLACEHOLDER 0xFD
#define CONTROL 0xFC
#define CLEAR_TO 0x13
#define SLASH 0xBA

// party_menu.c: the slot box's palette bank, and the palBuffer colours it loads into it per state.
#define BOX_BANK 3
#define SWAP_SELECTED_BANK 7
static const int32_t OFFSETS_1[] = { 4, 5, 6 };
static const int32_t OFFSETS_2[] = { 1, 7, 8 };
static const int32_t NORMAL_1[] = { 52, 53, 54 };
static const int32_t NORMAL_2[] = { 49, 55, 56 };
static const int32_t CURR_SELECTION_1[] = { 116, 117, 118 };
static const int32_t CURR_SELECTION_2[] = { 97, 103, 104 };

/* BattleBandBuilder.CONTROL_ARGS[code] ?: 1 */
static int32_t controlArgs(int32_t code) {
	int32_t n;
	return BattleBandBuilder_CONTROL_ARGSGet(code, &n) ? n : 1;
}

/* t.getOrElse(i) { 0 } */
static int32_t at(struct ByteArray t, int32_t i) {
	return i >= 0 && i < t.size ? t.data[i] : 0;
}

static void boxPalette(const struct Gen3Assets* assets, bool selected, uint32_t out[16]);

static int32_t parseLabels(struct ByteArray s, struct BattleButtonsLabel* out, int32_t max) {
	struct BattleButtonsLabel cur = { { 0 }, 0 };
	int32_t count = 0;
#define OUT_ADD_CUR() \
	do { \
		if (cur.size > 0 && count < max) { \
			out[count++] = cur; \
		} \
		cur.size = 0; \
	} while (0)
	int32_t i = 0;
	while (i < s.size) {
		int32_t b = s.data[i];
		switch (b) {
		case NEWLINE:
			OUT_ADD_CUR();
			i++;
			break;
		case CONTROL: {
			int32_t code = at(s, i + 1);
			if (code == CLEAR_TO) {
				OUT_ADD_CUR();
			}
			i += 2 + controlArgs(code);
			break;
		}
		default:
			if (cur.size < BattleButtons_LABEL_MAX) {
				cur.data[cur.size++] = (uint8_t) b;
			}
			i++;
			break;
		}
	}
	OUT_ADD_CUR();
#undef OUT_ADD_CUR
	return count;
}

void BattleButtons_init(struct BattleButtons* buttons, const struct Gen3Assets* assets, BattleMoveNames moveNames,
                        BattleMoveType moveType, const void* moves) {
	buttons->assets = assets;
	buttons->moveNames = moveNames;
	buttons->moveType = moveType;
	buttons->moves = moves;
	const struct Gen3Font* font = Gen3Assets_fontsGet(assets, assets->normalFont);
	buttons->font = font ? font : &assets->fonts[0].value;
	buttons->spacing = assets->texts[WIN_ACTION_MENU].letterSpacing;
	boxPalette(assets, false, buttons->normal);
	boxPalette(assets, true, buttons->selected);

	buttons->labelsSize = parseLabels(assets->battleMenu, buttons->labels, BattleButtons_LABELS_MAX);
	buttons->yesNoLabelsSize = parseLabels(assets->yesNoChoice, buttons->yesNoLabels, 2);
}

static struct ByteArray label(const struct BattleButtons* buttons, int32_t command) {
	/* labels.getOrElse(command) { emptyList() } */
	if (command < 0 || command >= buttons->labelsSize) {
		return (struct ByteArray) { NULL, 0 };
	}
	return (struct ByteArray) { buttons->labels[command].data, buttons->labels[command].size };
}

static struct ByteArray yesNoLabel(const struct BattleButtons* buttons, int32_t choice) {
	if (choice < 0 || choice >= buttons->yesNoLabelsSize) {
		return (struct ByteArray) { NULL, 0 };
	}
	return (struct ByteArray) { buttons->yesNoLabels[choice].data, buttons->yesNoLabels[choice].size };
}

static void slotBox(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                    const uint32_t* pal);
static int32_t textWidth(const struct BattleButtons* buttons, struct ByteArray t);
static void text(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                 struct ByteArray t, int32_t x0, int32_t y0, uint32_t fg, uint32_t shadow);
static int32_t typeIcon(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                        int32_t type, int32_t x0, int32_t y0);
static void typeIconSize(const struct BattleButtons* buttons, int32_t type, int32_t* width, int32_t* height);

static void drawLabelButton(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                            struct ByteArray l, bool chosen) {
	const uint32_t* pal = chosen ? buttons->selected : buttons->normal;
	slotBox(buttons, out, width, box, pal);
	text(buttons, out, width, box, l, box->left + (Box_width(box) - textWidth(buttons, l)) / 2,
	     box->top + (Box_height(box) - LINE) / 2 - 1, pal[INK], pal[INK_SHADOW]);
}

void BattleButtons_command(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                           int32_t command, bool chosen) {
	drawLabelButton(buttons, out, width, box, label(buttons, command), chosen);
}

void BattleButtons_yesNo(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                         int32_t choice, bool chosen) {
	drawLabelButton(buttons, out, width, box, yesNoLabel(buttons, choice), chosen);
}

/* number2(a) + listOf(SLASH) + number2(b), into out (5 bytes), padded with [pad] (Gen3Assets.numberPad) */
static struct ByteArray numbers(int32_t a, int32_t b, int32_t pad, uint8_t out[5]) {
	BattleBandBuilder_number2Pad(a, pad, out);
	out[2] = SLASH;
	BattleBandBuilder_number2Pad(b, pad, out + 3);
	return (struct ByteArray) { out, 5 };
}

void BattleButtons_move(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                        const struct BandState* state, int32_t i, bool chosen) {
	const struct Gen3Assets* assets = buttons->assets;
	const uint32_t* pal = chosen ? buttons->selected : buttons->normal;
	slotBox(buttons, out, width, box, pal);
	int32_t id = i >= 0 && i < state->movesSize ? state->moves[i] : 0;
	int32_t x = box->left + PAD;
	int32_t y = box->top + (Box_height(box) - 2 * LINE) / 2 - 1;
	text(buttons, out, width, box, buttons->moveNames(buttons->moves, id), x, y, pal[INK], pal[INK_SHADOW]);
	if (id == 0) {
		return;
	}
	int32_t iconWidth = typeIcon(buttons, out, width, box, buttons->moveType(buttons->moves, id), x, y + LINE + 1);
	int32_t pp = i >= 0 && i < state->ppsSize ? state->pps[i] : 0;
	int32_t max = i >= 0 && i < state->maxPpsSize ? state->maxPps[i] : 0;
	// Ruby / Sapphire have no PP colours: the box's ink, whatever is left.
	int32_t s = assets->hasPpPalette ? BattleBandBuilder_ppState(pp, max) : PP_NORMAL;
	uint32_t fg = s == PP_NORMAL ? pal[INK] : rgb(assets->ppPalette[s * 2]);
	uint32_t shadow = s == PP_NORMAL ? pal[INK_SHADOW] : rgb(assets->ppPalette[s * 2 + 1]);
	text(buttons, out, width, box, assets->ppLabel, x + iconWidth + ICON_GAP, y + LINE, fg, shadow);
	uint8_t bytes[5];
	struct ByteArray n = numbers(pp, max, assets->numberPad, bytes);
	text(buttons, out, width, box, n, box->right - PAD - textWidth(buttons, n), y + LINE, fg, shadow);
}

int32_t BattleButtons_moveWidth(const struct BattleButtons* buttons, int32_t id) {
	uint8_t bytes[5];
	int32_t name = textWidth(buttons, buttons->moveNames(buttons->moves, id));
	int32_t iconWidth;
	int32_t iconHeight;
	typeIconSize(buttons, buttons->moveType(buttons->moves, id), &iconWidth, &iconHeight);
	int32_t info = iconWidth + ICON_GAP +
	               textWidth(buttons, buttons->assets->ppLabel) + ICON_GAP +
	               textWidth(buttons, numbers(99, 99, buttons->assets->numberPad, bytes));
	return 2 * PAD + (name >= info ? name : info);
}

int32_t BattleButtons_labelWidth(const struct BattleButtons* buttons, int32_t command) {
	return textWidth(buttons, label(buttons, command));
}

int32_t BattleButtons_yesNoLabelWidth(const struct BattleButtons* buttons, int32_t choice) {
	return textWidth(buttons, yesNoLabel(buttons, choice));
}

static void boxPalette(const struct Gen3Assets* assets, bool selected, uint32_t out[16]) {
	const int32_t* buf = assets->partyBgPalette;
	if (assets->slotBankSwap) {
		// Ruby / Sapphire's party_menu.c: the whole bank, 3 for a box, 7 for the box the cursor is on.
		for (int32_t it = 0; it < 16; ++it) {
			out[it] = rgb(buf[(selected ? SWAP_SELECTED_BANK : BOX_BANK) * 16 + it]);
		}
		return;
	}
	int32_t p[16];
	for (int32_t it = 0; it < 16; ++it) {
		p[it] = buf[BOX_BANK * 16 + it];
	}
	const int32_t* ids1 = selected ? CURR_SELECTION_1 : NORMAL_1;
	const int32_t* ids2 = selected ? CURR_SELECTION_2 : NORMAL_2;
	for (int32_t k = 0; k < 3; ++k) {
		p[OFFSETS_1[k]] = buf[ids1[k]];
	}
	for (int32_t k = 0; k < 3; ++k) {
		p[OFFSETS_2[k]] = buf[ids2[k]];
	}
	for (int32_t it = 0; it < 16; ++it) {
		out[it] = rgb(p[it]);
	}
}

static void put(uint32_t* out, int32_t width, const struct Box* box, int32_t x, int32_t y, uint32_t c);

static void slotBox(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                    const uint32_t* pal) {
	const struct Gen3Assets* assets = buttons->assets;
	int32_t across = (Box_width(box) + 7) / 8;
	int32_t down = (Box_height(box) + 7) / 8;
	for (int32_t ty = 0; ty < down; ++ty) {
		for (int32_t tx = 0; tx < across; ++tx) {
			int32_t col = tx == 0 ? 0 : tx == across - 1 ? SLOT_COLUMNS - 1 : SLOT_MIDDLE;
			int32_t row = ty == 0 ? 0 : ty == down - 1 ? 2 : 1;
			int32_t px = tx == across - 1 ? box->right - 8 : box->left + tx * 8;
			int32_t py = ty == down - 1 ? box->bottom - 8 : box->top + ty * 8;
			int32_t xMax = tx < across - 1 ? box->right - 8 : box->right;
			int32_t tile = assets->slotWideNoHp[row * SLOT_COLUMNS + col];
			for (int32_t y = 0; y < 8; ++y) {
				for (int32_t x = 0; x < 8; ++x) {
					if (px + x >= xMax) {
						continue;
					}
					int32_t o = tile * 32 + y * 4 + x / 2;
					if (o >= assets->partyBgTiles.size) {
						continue;
					}
					int32_t c = kt_shr((int8_t) assets->partyBgTiles.data[o], 4 * (x & 1)) & 0xF;
					if (c != 0) {
						put(out, width, box, px + x, py + y, pal[c]);
					}
				}
			}
		}
	}
}

/* menuInfoIcons.getOrNull(type + 1): NULL for null */
static const int32_t* icon(const struct BattleButtons* buttons, int32_t type) {
	int32_t i = type + 1; /* type is a byte from the ROM (moveType): no overflow */
	return i >= 0 && i < Gen3Assets_MENU_INFO_ICONS ? buttons->assets->menuInfoIcons[i] : NULL;
}

/* C: the Pair into width and height; (0, 0) for none. */
static void typeIconSize(const struct BattleButtons* buttons, int32_t type, int32_t* width, int32_t* height) {
	if (buttons->assets->hasMoveTypes) {
		bool ok = type >= 0 && type < Gen3Assets_TYPES;
		*width = ok ? MOVE_TYPE_WIDTH : 0;
		*height = ok ? MOVE_TYPE_HEIGHT : 0;
		return;
	}
	const int32_t* it = icon(buttons, type);
	*width = it ? it[0] : 0;
	*height = it ? it[1] : 0;
}

static int32_t typeIcon(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                        int32_t type, int32_t x0, int32_t y0) {
	const struct Gen3Assets* assets = buttons->assets;
	if (assets->hasMoveTypes) {
		if (type < 0 || type >= Gen3Assets_TYPES) {
			return 0;
		}
		const int32_t* pal = assets->moveTypesPalette + assets->moveTypesPalBank[type] * 16;
		/* gMoveTypes_Gfx is 32x16 with transparent rows 0 and 15 (14px ink in rows 1..14); shift up 1px so its top
		 * border aligns with the 12px menuInfo badge and sits centered beside PP. */
		int32_t top = y0 - 1;
		for (int32_t y = 0; y < MOVE_TYPE_HEIGHT; ++y) {
			for (int32_t x = 0; x < MOVE_TYPE_WIDTH; ++x) {
				int32_t t = type * MOVE_TYPE_TILES + (y / 8) * MOVE_TYPE_TILES_X + x / 8;
				int32_t o = t * 32 + (y % 8) * 4 + (x % 8) / 2;
				if (o >= assets->moveTypesTiles.size) {
					continue;
				}
				int32_t c = kt_shr((int8_t) assets->moveTypesTiles.data[o], 4 * (x & 1)) & 0xF;
				if (c != 0) {
					put(out, width, box, x0 + x, top + y, rgb(pal[c]));
				}
			}
		}
		return MOVE_TYPE_WIDTH;
	}
	const int32_t* ic = icon(buttons, type);
	if (!ic) {
		return 0;
	}
	int32_t w = ic[0];
	int32_t h = ic[1];
	int32_t tile = ic[2];
	for (int32_t y = 0; y < h; ++y) {
		for (int32_t x = 0; x < w; ++x) {
			int32_t t = tile + (y / 8) * SHEET_TILES + x / 8;
			int32_t o = t * 32 + (y % 8) * 4 + (x % 8) / 2;
			if (o >= assets->menuInfoTiles.size) {
				continue;
			}
			int32_t c = kt_shr((int8_t) assets->menuInfoTiles.data[o], 4 * (x & 1)) & 0xF;
			if (c != 0) {
				put(out, width, box, x0 + x, y0 + y, rgb(assets->menuInfoPalette[c]));
			}
		}
	}
	return w;
}

static int32_t nextGlyph(struct ByteArray t, int32_t* i);

static int32_t textWidth(const struct BattleButtons* buttons, struct ByteArray t) {
	int32_t sum = 0;
	int32_t i = 0;
	for (int32_t g; (g = nextGlyph(t, &i)) >= 0;) {
		sum += Gen3Font_width(buttons->font, g) + buttons->spacing;
	}
	return sum;
}

/** The glyphs [t] prints (control codes and placeholders left out).
 * C: glyphs(t) one at a time, from *i on: the next glyph, or -1 once t ends (the list walked in its order, not built). */
static int32_t nextGlyph(struct ByteArray t, int32_t* i) {
	while (*i < t.size) {
		int32_t b = t.data[(*i)++];
		switch (b) {
		case CONTROL:
			*i += 1 + controlArgs(at(t, *i));
			break;
		case PLACEHOLDER:
			(*i)++;
			break;
		case NEWLINE:
			break;
		default:
			return b;
		}
	}
	return -1;
}

static void text(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                 struct ByteArray t, int32_t x0, int32_t y0, uint32_t fg, uint32_t shadow) {
	const struct Gen3Font* font = buttons->font;
	int32_t x = x0;
	int32_t i = 0;
	for (int32_t g; (g = nextGlyph(t, &i)) >= 0;) {
		int32_t gw = Gen3Font_width(font, g);
		for (int32_t gy = 0; gy < LINE; ++gy) {
			for (int32_t gx = 0; gx < gw; ++gx) {
				int32_t v = Gen3Font_pixel(font, g, gx, gy);
				if (v == 1 || v == 2) {
					put(out, width, box, x + gx, y0 + gy, v == 1 ? fg : shadow);
				}
			}
		}
		x += gw + buttons->spacing;
	}
}

static void put(uint32_t* out, int32_t width, const struct Box* box, int32_t x, int32_t y, uint32_t c) {
	if (x >= box->left && x < box->right && y >= box->top && y < box->bottom) {
		out[y * width + x] = c;
	}
}
