/* Gen3Assets.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Assets.kt (the comments on the types are
 * in Gen3Assets.h). */
#include "Gen3Assets.h"

#include "Lz77.h"

#include <stdlib.h>
#include <string.h>

/* ---- Gen3UiAddresses' companion object ---- */

/* FontAddress(id, glyphs, widths, glyphBytes), count and format at their defaults. */
#define FontAddress(id, glyphs, widths, glyphBytes) { (id), (glyphs), (widths), (glyphBytes), 0x200, FontFormat_2BPP }

#define frlg(fontsAt, menu, typeNames_, frames, templates, texts, fontInfos_, statNames, plus, partyBg, slots, menuInfo, \
             menuInfoIcons_) \
	{ \
		.textboxTiles = 0x08D00000, .textboxPalette = 0x08D004D8, .textboxTilemap = 0x08D0051C, \
		.windowTemplates = (templates), .windowTexts = (texts), .fontInfos = (fontInfos_), .fontInfoCount = 8, \
		.fonts = { \
			FontAddress(0, (fontsAt), (fontsAt) + 0x4000, 32),             /* small */ \
			FontAddress(1, (fontsAt) + 0x8200, (fontsAt) + 0x10200, 64),   /* normal (copy 1) */ \
			FontAddress(2, (fontsAt) + 0x14400, (fontsAt) + 0x1C400, 64),  /* normal */ \
		}, \
		.fontsSize = 3, \
		.battleMenuText = (menu), .yesNoText = (menu) + 0x6C, .ppText = (menu) + 0x41, .typeText = (menu) + 0x45, \
		.dynamicColorsText = (menu) + 0x4B, \
		.typeNames = (typeNames_), .ppPalette = 0x08D2FBB4, .userFrames = (frames), .userFrameCount = 10, \
		.windowTextPalette = 0, .hasWindowTextPalette = false, .textPrinters = 0x02020034, .saveBlock2Ptr = 0x0300500C, \
		.typeWindow = 8, \
		.levelUpStatNames = (statNames), .levelUpPlus = (plus), .levelUpMinus = (plus) + 9, .normalFont = 2, \
		.levelUpGainSpaced = true, \
		.partyBgTiles = (partyBg), .partyBgPalette = (partyBg) + 0x2C8, .slotWideNoHp = (slots), \
		.menuInfoTiles = (menuInfo), .menuInfoPalette = (menuInfo) - 0x20, .menuInfoIcons = (menuInfoIcons_), \
		.moveTypesTiles = 0, .moveTypesPalette = 0, .moveTypesPalNums = 0, .hasMoveTypes = false, \
		.hasPpPalette = true, .codeTextColors = { 0x2529, 0x2529, 0x7FFF, 0x675A }, .slotColumns = 18, \
		.numberPad = 0x77, \
	}

/* frlg(fontsAt, menu, typeNames, frames, templates, texts, fontInfos, statNames, plus, partyBg, slots, menuInfo,
 *      menuInfoIcons), the Kotlin's named arguments in its order. */
const struct Gen3UiAddresses Gen3UiAddresses_FIRERED_11 = frlg(0x081EAF70, 0x083FE795, 0x0824F210, 0x08471EEC,
	0x082483A0, 0x083FEBD4, 0x0841F4B4,
	0x08459BA8, 0x0841B34C,
	0x08E82700, 0x0845A2A2, 0x08E95DDC, 0x08452CF4);
const struct Gen3UiAddresses Gen3UiAddresses_LEAFGREEN_11 = frlg(0x081EAF4C, 0x083FE5D1, 0x0824F1EC, 0x084717D8,
	0x0824837C, 0x083FEA10, 0x0841F2F0,
	0x084595D8, 0x0841B188,
	0x08E82780, 0x08459CD2, 0x08E95E5C, 0x08452724);

const struct Gen3UiAddresses Gen3UiAddresses_EMERALD = {
	.textboxTiles = 0x08C00000, .textboxPalette = 0x08C004E0, .textboxTilemap = 0x08C00524,
	.windowTemplates = 0x0831AA18, .windowTexts = 0x085CD42C, .fontInfos = 0x082EA590, .fontInfoCount = 10,
	.fonts = {
		FontAddress(0, 0x08633CE4, 0x0863BCE4, 64), /* small */
		FontAddress(1, 0x0864C2E4, 0x086542E4, 64), /* normal */
		FontAddress(7, 0x0863BEE4, 0x08643EE4, 64), /* narrow */
	},
	.fontsSize = 3,
	.battleMenuText = 0x085CCA3A, .yesNoText = 0x085CCABB, .ppText = 0x085CCA6F, .typeText = 0x085CCA73, .dynamicColorsText = 0x085CCA8A,
	.typeNames = 0x0831AE38, .ppPalette = 0x08D85620, .userFrames = 0x0851021C, .userFrameCount = 20,
	.windowTextPalette = 0x08D85600, .hasWindowTextPalette = true, .textPrinters = 0x020201B0,
	.saveBlock2Ptr = 0x03005D90, .typeWindow = 10,
	.levelUpStatNames = 0x08625B54, .levelUpPlus = 0x085EEA73, .levelUpMinus = 0x085EEA76, .normalFont = 1,
	.levelUpGainSpaced = false,
	.partyBgTiles = 0x08D967EC, .partyBgPalette = 0x08D96AB4, .slotWideNoHp = 0x08615A4A,
	.menuInfoTiles = 0x08DC4378, .menuInfoPalette = 0x08DC4338, .menuInfoIcons = 0x0860F0D4,
	.moveTypesTiles = 0x08D971B0, .moveTypesPalette = 0x08D97B84, .moveTypesPalNums = 0x0861CFDC,
	.hasMoveTypes = true,
	.hasPpPalette = true, .slotColumns = 18, .numberPad = 0x77,
};

/* Ruby / Sapphire 1.2 (pokeruby_rev2 / pokesapphire_rev2; gba-duo-research pret/rs-battle-ui.md). They have no window
 * tables: these are the windows battle_controller_player.c prints in, at the places its Text_InitWindow calls give
 * (the map's absolute rows, as the tables of the other releases), with the colours their strings set. The PP
 * numbers' window starts 2 pixels in (FC 11 02). */
static const struct WindowTemplate RS_TEMPLATES[Gen3Assets_WINDOWS] = {
	{ 2, 15, 26, 4, 0 },  /* the message */
	{ 2, 35, 15, 4, 0 },  /* "What should X do?" */
	{ 18, 35, 11, 4, 5 }, /* FIGHT BAG POKéMON RUN */
	{ 1, 55, 10, 2, 5 },  /* the four moves */
	{ 11, 55, 10, 2, 5 },
	{ 1, 57, 10, 2, 5 },
	{ 11, 57, 10, 2, 5 },
	{ 23, 55, 2, 2, 5 },  /* PP */
	{ 23, 57, 6, 2, 5 },  /* the move's type (TYPE/ is erased by it) */
	{ 25, 55, 4, 2, 5 },  /* the PP left */
};
#define RS_MENU_TEXT { 14, 3, 0, 0, 0, 0, 13, 14, 15 }
static const struct WindowText RS_TEXTS[Gen3Assets_WINDOWS] = {
	{ 15, 3, 0, 0, 0, 0, 1, 15, 8 },
	{ 15, 3, 0, 0, 0, 0, 1, 15, 8 },
	RS_MENU_TEXT, RS_MENU_TEXT, RS_MENU_TEXT, RS_MENU_TEXT, RS_MENU_TEXT, RS_MENU_TEXT, RS_MENU_TEXT,
	{ 14, 3, 2, 0, 0, 0, 13, 14, 15 },
};
/* gUnknown_0840165C's names in the level-up window's order: HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED. */
static const int32_t RS_LEVEL_UP_STAT_ORDER[Gen3Assets_STAT_NAMES] = { 0, 2, 4, 1, 3, 5 };

/* Where Ruby and Sapphire differ: their strings, the font, gTypeNames, the frames' table, the level-up names and
 * signs, the slot box and the type icons' palette numbers. The art itself (text box, party menu, type icons) is at
 * the same place in both. */
#define rs(font3Glyphs, font3Widths, battleMenu, typeNames_, frames, statNames, plus, slots, typePalNums) \
	{ \
		.textboxTiles = 0x08D00000, .textboxPalette = 0x08D004E0, .textboxTilemap = 0x08D00524, \
		.textboxTilemapRaw = true, .windowTemplates = 0, .windowTexts = 0, .fixedTemplates = RS_TEMPLATES, \
		.fixedTexts = RS_TEXTS, .fontInfos = 0, .fontInfoCount = 0, \
		.fonts = { { 3, (font3Glyphs), (font3Widths), 32, 254, FontFormat_RS_4BPP } }, \
		.fontsSize = 1, \
		.battleMenuText = (battleMenu), .yesNoText = (battleMenu) + 0x87, .ppText = (battleMenu) + 0x45, \
		.ppTextFirstLine = true, .typeText = (battleMenu) + 0x55, .dynamicColorsText = (battleMenu) + 0x56, \
		.typeNames = (typeNames_), .ppPalette = 0, .hasPpPalette = false, .userFrames = (frames), \
		.userFrameCount = 20, .windowTextPalette = 0, .hasWindowTextPalette = false, \
		.codeTextColors = { 0x7FE0, 0x2529, 0x7FFF, 0x675A }, .textPrinters = 0x03004210, \
		.textProgress = TextProgress_RS_WINDOW, .saveBlock2Ptr = 0x02024EA4, .saveBlock2Fixed = true, \
		.typeWindow = 8, .levelUpStatNames = (statNames), .levelUpStatOrder = RS_LEVEL_UP_STAT_ORDER, \
		.levelUpPlus = (plus), .levelUpMinus = (plus) + 2, .normalFont = 3, .levelUpGainSpaced = true, \
		.partyBgTiles = 0x08E71354, .partyBgPalette = 0x08E716A0, .slotWideNoHp = (slots), .slotColumns = 19, \
		.slotBankSwap = true, .menuInfoTiles = 0, .menuInfoPalette = 0, .menuInfoIcons = 0, \
		.moveTypesTiles = 0x08E71D10, .moveTypesPalette = 0x08E726E4, .moveTypesPalNums = (typePalNums), \
		.hasMoveTypes = true, .numberPad = 0x00, \
	}

/* rs(font3Glyphs, font3Widths, battleMenu, typeNames, frames, statNames, plus, slots, typePalNums) */
const struct Gen3UiAddresses Gen3UiAddresses_RUBY_12 = rs(0x08EA2C44, 0x081E65AC, 0x08400D0F, 0x081F9888, 0x08376208,
	0x08401678, 0x08400DC6, 0x08376A3D, 0x083C11F4);
const struct Gen3UiAddresses Gen3UiAddresses_SAPPHIRE_12 = rs(0x08EA2DF0, 0x081E653C, 0x08400D6B, 0x081F9818,
	0x08376198, 0x084016D4, 0x08400E22, 0x083769CD, 0x083C1250);

/* ---- Gen3Font ---- */

int32_t Gen3Font_width(const struct Gen3Font* font, int32_t glyph) {
	return glyph >= 0 && glyph < font->widths.size ? font->widths.data[glyph] & 0xFF : 0;
}

int32_t Gen3Font_pixel(const struct Gen3Font* font, int32_t glyph, int32_t x, int32_t y) {
	int32_t base = glyph * font->glyphBytes;
	int32_t tile = font->glyphBytes == 32 ? (y / 8) : (y / 8) * 2 + (x / 8);
	if (font->glyphBytes == 32 && x >= 8) {
		return 0;
	}
	int32_t row = base + tile * 16 + (y % 8) * 2;
	if (row + 1 >= font->glyphs.size) {
		return 0;
	}
	int32_t word = ((font->glyphs.data[row] & 0xFF) | ((font->glyphs.data[row + 1] & 0xFF) << 8));
	int32_t half = x % 8 < 4 ? word >> 8 : word & 0xFF;
	return (half >> (6 - 2 * (x % 4))) & 3;
}

/* ---- Gen3Assets' companion object ---- */

#define TEXTBOX_TILE_BYTES 0x2000
#define FRAME_TILE_BYTES 0x120
#define WINDOWS Gen3Assets_WINDOWS
#define PARTY_PALETTES Gen3Assets_PARTY_PALETTES
#define SLOT_TILES Gen3Assets_SLOT_TILES
#define SLOT_COLUMNS (Gen3Assets_SLOT_TILES / 3)
#define NEWLINE 0xFE
#define SPACE 0x00
#define MENU_INFO_BYTES 0x2000
/** sMenuInfoIcons' first 24 entries: a ball, the 18 types, TYPE, POWER, ACCURACY, PP, EFFECT (FR, LG, Emerald alike). */
#define MENU_INFO_ICONS Gen3Assets_MENU_INFO_ICONS
#define MOVE_TYPES_BYTES (Gen3Assets_TYPES * 256)
#define MOVE_TYPE_PALETTES Gen3Assets_MOVE_TYPE_PALETTES
#define MOVE_TYPE_PAL_BASE 13

const struct Gen3Font* Gen3Assets_fontsGet(const struct Gen3Assets* assets, int32_t id) {
	for (int32_t i = 0; i < assets->fontsSize; ++i) {
		if (assets->fonts[i].key == id) {
			return &assets->fonts[i].value;
		}
	}
	return NULL;
}

/* load's local functions. rom(address, length) is gen3_rom_bytes(mem, address, length). */

static uint8_t* lz(const struct Gen3Mem* mem, int64_t address, int32_t maxPacked, int32_t* size) {
	const uint8_t* packed = gen3_rom_bytes(mem, address, maxPacked);
	return packed ? Lz77_decompress(packed, maxPacked, 0, size) : NULL;
}

static int64_t u32(const uint8_t* b, int32_t at) {
	return (int64_t) (b[at] & 0xFF) | ((int64_t) (b[at + 1] & 0xFF) << 8) | ((int64_t) (b[at + 2] & 0xFF) << 16) |
	       ((int64_t) (b[at + 3] & 0xFF) << 24);
}

static void colors(const uint8_t* b, int32_t count, int32_t* out) {
	for (int32_t it = 0; it < count; ++it) {
		out[it] = (b[it * 2] & 0xFF) | ((b[it * 2 + 1] & 0xFF) << 8);
	}
}

/* string(address, max = 64): false for null. */
static bool string(const struct Gen3Mem* mem, int64_t address, int32_t max, struct ByteArray* out) {
	const uint8_t* b = gen3_rom_bytes(mem, address, max);
	if (!b) {
		return false;
	}
	const uint8_t* end = memchr(b, 0xFF, (size_t) max);
	if (!end) {
		return false;
	}
	*out = (struct ByteArray) { b, (int32_t) (end - b) };
	return true;
}

void Gen3Assets_free(struct Gen3Assets* assets) {
	if (!assets) {
		return;
	}
	free((void*) assets->tiles.data);
	free((void*) assets->partyBgTiles.data);
	free((void*) assets->moveTypesTiles.data);
	for (int32_t i = 0; i < Gen3UiAddresses_MAX_FONTS; ++i) {
		free(assets->convertedGlyphs[i]);
	}
	free(assets);
}

/**
 * Ruby / Sapphire's 4bpp 8x16 glyphs ([f]'s count of them, 64 bytes each: the top tile, then the bottom one) as the 2bpp
 * 8x16 glyphs Gen3Font_pixel reads (32 bytes each): 0xF the letter (1), 0xE its shadow (2), anything else nothing (0).
 * Allocated into *out (freed with the assets); NULL if the ROM has no such bytes or memory ran out.
 */
static const uint8_t* rsFont(const struct Gen3Mem* mem, const struct FontAddress* f, uint8_t** out) {
	const uint8_t* src = gen3_rom_bytes(mem, f->glyphs, f->count * 64);
	if (!src) {
		return NULL;
	}
	uint8_t* dst = calloc((size_t) f->count, 32);
	if (!dst) {
		return NULL;
	}
	for (int32_t g = 0; g < f->count; ++g) {
		for (int32_t y = 0; y < 16; ++y) {
			for (int32_t x = 0; x < 8; ++x) {
				int32_t n = (src[g * 64 + (y / 8) * 32 + (y % 8) * 4 + x / 2] >> (4 * (x & 1))) & 0xF;
				int32_t v = n == 0xF ? 1 : n == 0xE ? 2 : 0;
				int32_t row = g * 32 + (y / 8) * 16 + (y % 8) * 2;
				/* Gen3Font_pixel: x 0..3 in the row's second byte, 4..7 in its first, two bits each from the top */
				if (x < 4) {
					dst[row + 1] |= (uint8_t) (v << (6 - 2 * x));
				} else {
					dst[row] |= (uint8_t) (v << (6 - 2 * (x - 4)));
				}
			}
		}
	}
	*out = dst;
	return dst;
}

struct Gen3Assets* Gen3Assets_load(const struct Gen3UiAddresses* a, const struct Gen3Mem* mem) {
	struct Gen3Assets* r = calloc(1, sizeof(*r));
	if (!r) {
		return NULL;
	}
	int32_t size = 0;
	uint8_t* unpacked = NULL;
	const uint8_t* b = NULL;

	unpacked = lz(mem, a->textboxTiles, 0x1000, &size);
	r->tiles = (struct ByteArray) { unpacked, size };
	if (!unpacked || size < TEXTBOX_TILE_BYTES) {
		goto null;
	}
	unpacked = lz(mem, a->textboxPalette, 0x100, &size);
	if (!unpacked || size < 0x40) {
		goto null;
	}
	colors(unpacked, 32, r->textboxPalette);
	free(unpacked);
	if (a->textboxTilemapRaw) {
		if (!(b = gen3_rom_bytes(mem, a->textboxTilemap, 0x1000))) {
			goto null;
		}
		colors(b, 0x800, r->tilemap);
	} else {
		unpacked = lz(mem, a->textboxTilemap, 0x1400, &size);
		if (!unpacked || size < 0x1000) {
			goto null;
		}
		colors(unpacked, 0x800, r->tilemap);
		free(unpacked);
		unpacked = NULL;
	}
	if (a->fixedTemplates && a->fixedTexts) {
		memcpy(r->templates, a->fixedTemplates, sizeof(r->templates));
		memcpy(r->texts, a->fixedTexts, sizeof(r->texts));
	} else {
		if (!(b = gen3_rom_bytes(mem, a->windowTemplates, WINDOWS * 8))) {
			goto null;
		}
		for (int32_t i = 0; i < WINDOWS; ++i) {
			r->templates[i] = (struct WindowTemplate) { b[i * 8 + 1] & 0xFF, b[i * 8 + 2] & 0xFF, b[i * 8 + 3] & 0xFF,
			                                            b[i * 8 + 4] & 0xFF, b[i * 8 + 5] & 0xFF };
		}
		if (!(b = gen3_rom_bytes(mem, a->windowTexts, WINDOWS * 12))) {
			goto null;
		}
		for (int32_t i = 0; i < WINDOWS; ++i) {
			const uint8_t* e = b + i * 12; /* u(k) = b[e + k] and 0xFF */
			r->texts[i] = (struct WindowText) { e[0], e[1], e[2], e[3], e[4], e[5], e[7], e[8], e[9] };
		}
	}
	/* No gFontInfos (Ruby / Sapphire): every font 16 rows a line. */
	const uint8_t* heights = a->fontInfoCount > 0 ? gen3_rom_bytes(mem, a->fontInfos, a->fontInfoCount * 12) : NULL;
	if (a->fontInfoCount > 0 && !heights) {
		goto null;
	}
	/* a.fonts.associate { f -> f.id to Gen3Font(...) }: a key seen again keeps its place and takes the new font */
	for (int32_t i = 0; i < a->fontsSize; ++i) {
		const struct FontAddress* f = &a->fonts[i];
		const uint8_t* glyphs;
		if (f->format == FontFormat_RS_4BPP) {
			glyphs = rsFont(mem, f, &r->convertedGlyphs[i]);
		} else {
			glyphs = gen3_rom_bytes(mem, f->glyphs, f->count * f->glyphBytes);
		}
		if (!glyphs) {
			goto null;
		}
		const uint8_t* widths = gen3_rom_bytes(mem, f->widths, f->count);
		if (!widths) {
			goto null;
		}
		int32_t height = f->id < a->fontInfoCount ? heights[f->id * 12 + 5] & 0xFF : 16;
		struct Gen3Font font = { { glyphs, f->count * f->glyphBytes }, { widths, f->count }, f->glyphBytes, height };
		int32_t at = 0;
		while (at < r->fontsSize && r->fonts[at].key != f->id) {
			++at;
		}
		r->fonts[at] = (struct Gen3AssetsFont) { f->id, font };
		if (at == r->fontsSize) {
			++r->fontsSize;
		}
	}
	const uint8_t* frames = gen3_rom_bytes(mem, a->userFrames, a->userFrameCount * 8);
	if (!frames || a->userFrameCount > Gen3Assets_MAX_FRAMES) {
		goto null; /* more frames than a release has: not one of the tables above */
	}
	for (int32_t it = 0; it < a->userFrameCount; ++it) {
		if (!(b = gen3_rom_bytes(mem, u32(frames, it * 8), FRAME_TILE_BYTES))) {
			goto null;
		}
		r->frameTiles[it] = (struct ByteArray) { b, FRAME_TILE_BYTES };
	}
	r->frameTilesSize = a->userFrameCount;
	for (int32_t it = 0; it < a->userFrameCount; ++it) {
		if (!(b = gen3_rom_bytes(mem, u32(frames, it * 8 + 4), 32))) {
			goto null;
		}
		colors(b, 16, r->framePalettes[it]);
	}
	r->framePalettesSize = a->userFrameCount;
	if (a->hasWindowTextPalette) {
		unpacked = lz(mem, a->windowTextPalette, 0x80, &size);
		if (!unpacked) {
			goto null;
		}
		if (size < 32) {
			goto null; /* the Kotlin's colors(p, 16) would throw here (ArrayIndexOutOfBounds): see core/gen3/README.md */
		}
		colors(unpacked, 16, r->windowTextPalette);
		free(unpacked);
		unpacked = NULL;
	} else {
		// FR/LG's battle_bg.c sets these four in code: RGB(9,9,9), RGB(9,9,9), RGB(31,31,31), RGB(26,26,25); Ruby /
		// Sapphire's the same but colour 12.
		memset(r->windowTextPalette, 0, sizeof(r->windowTextPalette));
		for (int32_t i = 0; i < 4; ++i) {
			r->windowTextPalette[12 + i] = a->codeTextColors[i];
		}
	}

	/* return Gen3Assets(...): the arguments in their order */
	if (!string(mem, a->battleMenuText, 64, &r->battleMenu) || !string(mem, a->yesNoText, 64, &r->yesNoChoice) ||
	    !string(mem, a->ppText, 64, &r->ppLabel) || !string(mem, a->typeText, 64, &r->typeLabel) ||
	    !string(mem, a->dynamicColorsText, 64, &r->dynamicColors)) {
		goto null;
	}
	if (a->ppTextFirstLine) {
		const uint8_t* line = memchr(r->ppLabel.data, NEWLINE, (size_t) r->ppLabel.size);
		if (line) {
			r->ppLabel.size = (int32_t) (line - r->ppLabel.data);
		}
	}
	if (!(b = gen3_rom_bytes(mem, a->typeNames, 18 * 7))) {
		goto null;
	}
	for (int32_t t = 0; t < 18; ++t) {
		/* b.copyOfRange(t * 7, t * 7 + 7).takeWhile { it != 0xFF.toByte() } */
		int32_t n = 0;
		while (n < 7 && b[t * 7 + n] != 0xFF) {
			++n;
		}
		r->typeNames[t] = (struct ByteArray) { b + t * 7, n };
	}
	if (a->hasPpPalette) {
		if (!(b = gen3_rom_bytes(mem, a->ppPalette, 32))) {
			goto null;
		}
		colors(b, 16, r->ppPalette);
	}
	r->hasPpPalette = a->hasPpPalette;
	r->typeWindow = a->typeWindow;
	const uint8_t* pointers = gen3_rom_bytes(mem, a->levelUpStatNames, 6 * 4);
	if (!pointers) {
		goto null;
	}
	for (int32_t i = 0; i < 6; ++i) {
		int32_t from = a->levelUpStatOrder ? a->levelUpStatOrder[i] : i;
		struct ByteArray* name = &r->levelUpStatNames[i];
		if (!string(mem, u32(pointers, from * 4), 32, name)) {
			goto null;
		}
		while (a->levelUpStatOrder && name->size > 0 && name->data[name->size - 1] == SPACE) {
			--name->size; /* Ruby / Sapphire pad the names to 7 characters for their 2-column window */
		}
	}
	if (!string(mem, a->levelUpPlus, 64, &r->levelUpPlus) || !string(mem, a->levelUpMinus, 64, &r->levelUpMinus)) {
		goto null;
	}
	r->normalFont = a->normalFont;
	r->levelUpGainSpaced = a->levelUpGainSpaced;
	unpacked = lz(mem, a->partyBgTiles, 0x400, &size);
	if (!unpacked) {
		goto null;
	}
	r->partyBgTiles = (struct ByteArray) { unpacked, size };
	unpacked = lz(mem, a->partyBgPalette, 0x200, &size);
	if (!unpacked || size < PARTY_PALETTES * 32) {
		goto null;
	}
	colors(unpacked, PARTY_PALETTES * 16, r->partyBgPalette);
	free(unpacked);
	unpacked = NULL;
	/* The box's 3 rows of [slotColumns]; a wider one (Ruby / Sapphire's 19) keeps its first 17 columns and its last: the
	 * ones left out are its plain middle, the same tile as the 17th. */
	int32_t columns = a->slotColumns;
	if (columns < SLOT_COLUMNS || !(b = gen3_rom_bytes(mem, a->slotWideNoHp, columns * 3))) {
		goto null;
	}
	for (int32_t row = 0; row < 3; ++row) {
		for (int32_t col = 0; col < SLOT_COLUMNS; ++col) {
			int32_t from = col == SLOT_COLUMNS - 1 ? columns - 1 : col;
			r->slotWideNoHp[row * SLOT_COLUMNS + col] = b[row * columns + from] & 0xFF;
		}
	}
	r->slotBankSwap = a->slotBankSwap;
	r->numberPad = a->numberPad;
	/* FR / LG's type icons; Emerald has them too, Ruby / Sapphire not (both draw [moveTypesTiles]). */
	if (a->menuInfoTiles != 0) {
		if (!(b = gen3_rom_bytes(mem, a->menuInfoTiles, MENU_INFO_BYTES))) {
			goto null;
		}
		r->menuInfoTiles = (struct ByteArray) { b, MENU_INFO_BYTES };
		if (!(b = gen3_rom_bytes(mem, a->menuInfoPalette, 32))) {
			goto null;
		}
		colors(b, 16, r->menuInfoPalette);
		if (!(b = gen3_rom_bytes(mem, a->menuInfoIcons, MENU_INFO_ICONS * 4))) {
			goto null;
		}
		for (int32_t i = 0; i < MENU_INFO_ICONS; ++i) {
			r->menuInfoIcons[i][0] = b[i * 4] & 0xFF;
			r->menuInfoIcons[i][1] = b[i * 4 + 1] & 0xFF;
			r->menuInfoIcons[i][2] = (b[i * 4 + 2] & 0xFF) | ((b[i * 4 + 3] & 0xFF) << 8);
		}
	} else if (!a->hasMoveTypes) {
		goto null; /* no type icons at all */
	}
	if (a->hasMoveTypes) {
		unpacked = lz(mem, a->moveTypesTiles, 0x1000, &size);
		r->moveTypesTiles = (struct ByteArray) { unpacked, size };
		if (!unpacked || size < MOVE_TYPES_BYTES) {
			goto null;
		}
		unpacked = lz(mem, a->moveTypesPalette, 0x100, &size);
		if (!unpacked || size < MOVE_TYPE_PALETTES * 32) {
			goto null;
		}
		colors(unpacked, MOVE_TYPE_PALETTES * 16, r->moveTypesPalette);
		free(unpacked);
		unpacked = NULL;
		if (!(b = gen3_rom_bytes(mem, a->moveTypesPalNums, Gen3Assets_TYPES))) {
			goto null;
		}
		for (int32_t t = 0; t < Gen3Assets_TYPES; ++t) {
			int32_t bank = (b[t] & 0xFF) - MOVE_TYPE_PAL_BASE;
			if (bank < 0 || bank >= MOVE_TYPE_PALETTES) {
				goto null;
			}
			r->moveTypesPalBank[t] = bank;
		}
		r->hasMoveTypes = true;
	}
	return r;

null:
	/* unpacked is either NULL, already r's (tiles, partyBgTiles, moveTypesTiles) or a temporary of this function */
	if (unpacked != r->tiles.data && unpacked != r->partyBgTiles.data && unpacked != r->moveTypesTiles.data) {
		free(unpacked);
	}
	Gen3Assets_free(r);
	return NULL;
}
