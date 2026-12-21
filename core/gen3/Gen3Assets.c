/* Gen3Assets.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Assets.kt (the comments on the types are
 * in Gen3Assets.h). */
#include "Gen3Assets.h"

#include "Lz77.h"

#include <stdlib.h>
#include <string.h>

/* ---- Gen3UiAddresses' companion object ---- */

/* FontAddress(id, glyphs, widths, glyphBytes), count at its default. */
#define FontAddress(id, glyphs, widths, glyphBytes) { (id), (glyphs), (widths), (glyphBytes), 0x200 }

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
};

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
	free(assets);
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
	unpacked = lz(mem, a->textboxTilemap, 0x1400, &size);
	if (!unpacked || size < 0x1000) {
		goto null;
	}
	colors(unpacked, 0x800, r->tilemap);
	free(unpacked);
	unpacked = NULL;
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
	const uint8_t* heights = gen3_rom_bytes(mem, a->fontInfos, a->fontInfoCount * 12);
	if (!heights) {
		goto null;
	}
	/* a.fonts.associate { f -> f.id to Gen3Font(...) }: a key seen again keeps its place and takes the new font */
	for (int32_t i = 0; i < a->fontsSize; ++i) {
		const struct FontAddress* f = &a->fonts[i];
		const uint8_t* glyphs = gen3_rom_bytes(mem, f->glyphs, f->count * f->glyphBytes);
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
		// FR/LG's battle_bg.c sets these four in code: RGB(9,9,9), RGB(9,9,9), RGB(31,31,31), RGB(26,26,25).
		memset(r->windowTextPalette, 0, sizeof(r->windowTextPalette));
		r->windowTextPalette[12] = 0x2529;
		r->windowTextPalette[13] = 0x2529;
		r->windowTextPalette[14] = 0x7FFF;
		r->windowTextPalette[15] = 0x675A;
	}

	/* return Gen3Assets(...): the arguments in their order */
	if (!string(mem, a->battleMenuText, 64, &r->battleMenu) || !string(mem, a->yesNoText, 64, &r->yesNoChoice) ||
	    !string(mem, a->ppText, 64, &r->ppLabel) || !string(mem, a->typeText, 64, &r->typeLabel) ||
	    !string(mem, a->dynamicColorsText, 64, &r->dynamicColors)) {
		goto null;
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
	if (!(b = gen3_rom_bytes(mem, a->ppPalette, 32))) {
		goto null;
	}
	colors(b, 16, r->ppPalette);
	r->typeWindow = a->typeWindow;
	const uint8_t* pointers = gen3_rom_bytes(mem, a->levelUpStatNames, 6 * 4);
	if (!pointers) {
		goto null;
	}
	for (int32_t i = 0; i < 6; ++i) {
		if (!string(mem, u32(pointers, i * 4), 32, &r->levelUpStatNames[i])) {
			goto null;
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
	if (!(b = gen3_rom_bytes(mem, a->slotWideNoHp, SLOT_TILES))) {
		goto null;
	}
	for (int32_t it = 0; it < SLOT_TILES; ++it) {
		r->slotWideNoHp[it] = b[it] & 0xFF;
	}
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
