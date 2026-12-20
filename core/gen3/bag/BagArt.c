/* BagArt.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagArt.kt (the comments on the types are in
 * BagArt.h). */
#include "bag/BagArt.h"

#include "Lz77.h"

#include <stdlib.h>
#include <string.h>

/* ---- Tiles ---- */

int32_t Tiles_index(const struct Tiles* t, int32_t tile, int32_t x, int32_t y) {
	int32_t o = tile * 32 + y * 4 + x / 2;
	if (o < 0 || o >= t->bytes.size) {
		return 0;
	}
	int32_t b = t->bytes.data[o] & 0xFF;
	return (x & 1) == 0 ? b & 0xF : b >> 4;
}

/* ---- BagArt ---- */

const struct Gen3Font* BagArt_fontsGet(const struct BagArt* art, int32_t id) {
	for (int32_t i = 0; i < art->fontsSize; ++i) {
		if (art->fonts[i].key == id) {
			return &art->fonts[i].value;
		}
	}
	return NULL;
}

const struct BagArt_Icon* BagArt_icon(const struct BagArt* art, int32_t itemId) {
	int32_t id = itemId >= 1 && itemId < art->release->iconCount - 1 ? itemId : art->release->iconCount - 1;
	return art->hasIcon[id] ? &art->icons[id] : NULL;
}

/* ---- companion object ---- */

#define ITEM_SIZE 0x2C
#define RETURN_PLACES BagArt_RETURN_PLACES
#define TMHM_COUNT BagArt_TMHM_COUNT
#define MOVE_COUNT BagArt_MOVE_COUNT

static int64_t u32(const uint8_t* b, int32_t at) {
	return (int64_t) (b[at] & 0xFF) | ((int64_t) (b[at + 1] & 0xFF) << 8) | ((int64_t) (b[at + 2] & 0xFF) << 16) |
	       ((int64_t) (b[at + 3] & 0xFF) << 24);
}

/* colors(b, count): C: b is size bytes; into out. */
static void colors(const uint8_t* b, int32_t size, int32_t count, int32_t* out) {
	for (int32_t it = 0; it < count; ++it) {
		out[it] = it * 2 + 1 < size ? (b[it * 2] & 0xFF) | ((b[it * 2 + 1] & 0xFF) << 8) : 0;
	}
}

/* load's local functions. rom(address, length) is gen3_rom_bytes(mem, address, length). */

/* lz(address, max): allocated (size in *size), NULL for null. */
static uint8_t* lz(const struct Gen3Mem* mem, int64_t address, int32_t max, int32_t* size) {
	const uint8_t* packed = gen3_rom_bytes(mem, address, max);
	return packed ? Lz77_decompress(packed, max, 0, size) : NULL;
}

/* string(address, max = 300): false for null. */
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

/* pointers(address, count): the ROM's bytes of them, NULL for null (read with u32(b, it * 4)). */
static const uint8_t* pointers(const struct Gen3Mem* mem, int64_t address, int32_t count) {
	return gen3_rom_bytes(mem, address, count * 4);
}

/* fixedString(b, at, size) */
static struct ByteArray fixedString(const uint8_t* b, int32_t at, int32_t size) {
	int32_t n = 0;
	while (n < size && b[at + n] != 0xFF) {
		++n;
	}
	return (struct ByteArray) { b + at, n };
}

/* An lz(...)?.let(::Tiles) of the art's: false for null. */
static bool lzTiles(const struct Gen3Mem* mem, int64_t address, int32_t max, struct Tiles* out) {
	int32_t size = 0;
	uint8_t* bytes = lz(mem, address, max, &size);
	if (!bytes) {
		return false;
	}
	out->bytes = (struct ByteArray) { bytes, size };
	return true;
}

/* An lz(...)?.let { colors(it, count) }: false for null. */
static bool lzColors(const struct Gen3Mem* mem, int64_t address, int32_t max, int32_t count, int32_t* out) {
	int32_t size = 0;
	uint8_t* bytes = lz(mem, address, max, &size);
	if (!bytes) {
		return false;
	}
	colors(bytes, size, count, out);
	free(bytes);
	return true;
}

/* A rom(address, 32)?.let { colors(it, 16) }: false for null. */
static bool romColors(const struct Gen3Mem* mem, int64_t address, int32_t* out) {
	const uint8_t* b = gen3_rom_bytes(mem, address, 32);
	if (!b) {
		return false;
	}
	colors(b, 32, 16, out);
	return true;
}

/* icon(id)'s getOrPut block: the icon of id from its pointers, false for null. */
static bool decodeIcon(const struct Gen3Mem* mem, const int64_t* iconPointers, int32_t id, struct BagArt_Icon* out) {
	struct Tiles tiles;
	if (!lzTiles(mem, iconPointers[id * 2], 0x200, &tiles)) {
		return false;
	}
	if (!lzColors(mem, iconPointers[id * 2 + 1], 0x80, 16, out->palette)) {
		free((void*) tiles.bytes.data);
		return false;
	}
	// 3x3 tiles, row by row.
	for (int32_t p = 0; p < 24 * 24; ++p) {
		out->pixels[p] = (uint8_t) Tiles_index(&tiles, (p / 24 / 8) * 3 + (p % 24) / 8, p % 8, (p / 24) % 8);
	}
	free((void*) tiles.bytes.data);
	return true;
}

void BagArt_free(struct BagArt* art) {
	if (!art) {
		return;
	}
	free((void*) art->bgTiles.bytes.data);
	free((void*) art->bagMale.bytes.data);
	free((void*) art->bagFemale.bytes.data);
	free((void*) art->arrows.bytes.data);
	free(art);
}

struct BagArt* BagArt_load(const struct BagRelease* r, const struct Gen3UiAddresses* ui, const struct Gen3Mem* mem) {
	if (r->iconCount < 1 || r->iconCount > BagArt_MAX_ICONS || r->pocketCount > BagArt_MAX_POCKETS ||
	    ui->fontsSize > Gen3UiAddresses_MAX_FONTS) {
		return NULL; /* C: past the bounds of BagArt.h: not one of the releases' tables */
	}
	struct BagArt* a = calloc(1, sizeof(*a));
	if (!a) {
		return NULL;
	}
	a->release = r;
	const uint8_t* b = NULL;
	int32_t size = 0;
	uint8_t* unpacked = NULL;

	bool emerald = r->kind == BagRelease_Kind_EMERALD;
	if (!lzTiles(mem, r->bgTiles, 0x1000, &a->bgTiles)) {
		goto null;
	}
	unpacked = lz(mem, r->bgMap, 0x1000, &size);
	if (!unpacked || size < 0x500) { /* takeIf { it.size >= 0x500 } */
		goto null;
	}
	colors(unpacked, size, 0x400, a->bgMap);
	free(unpacked);
	unpacked = NULL;
	int32_t paletteCount = emerald ? 32 : 48;
	if (!lzColors(mem, r->bgPalette, 0x100, paletteCount, a->bgPalettes)) {
		goto null;
	}
	a->bgPalettesSize = paletteCount;
	// FR / LG: the female palette replaces palette 0 only; Emerald: both palettes.
	unpacked = lz(mem, r->bgPaletteFemale, 0x100, &size);
	if (!unpacked) {
		goto null;
	}
	if (emerald) {
		colors(unpacked, size, paletteCount, a->bgPalettesFemale);
		a->bgPalettesFemaleSize = paletteCount;
	} else {
		memcpy(a->bgPalettesFemale, a->bgPalettes, sizeof(a->bgPalettes)); /* bgPal.copyOf() */
		a->bgPalettesFemaleSize = a->bgPalettesSize;
		colors(unpacked, size, 16, a->bgPalettesFemale); /* colors(f, 16).copyInto(it) */
	}
	free(unpacked);
	unpacked = NULL;
	if (emerald) {
		memcpy(a->windowPalette, a->bgPalettes + 16, 16 * sizeof(int32_t)); /* bgPal.copyOfRange(16, 32) */
	} else if (!romColors(mem, r->windowPalette, a->windowPalette)) {
		goto null;
	}
	if (emerald) {
		memcpy(a->windowPaletteFemale, a->bgPalettesFemale + 16, 16 * sizeof(int32_t));
	} else {
		memcpy(a->windowPaletteFemale, a->windowPalette, sizeof(a->windowPalette));
	}
	const uint8_t* heights = gen3_rom_bytes(mem, ui->fontInfos, ui->fontInfoCount * 12);
	if (!heights) {
		goto null;
	}
	/* ui.fonts.associate { f -> f.id to Gen3Font(...) }: a key seen again keeps its place and takes the new font */
	for (int32_t i = 0; i < ui->fontsSize; ++i) {
		const struct FontAddress* f = &ui->fonts[i];
		const uint8_t* glyphs = gen3_rom_bytes(mem, f->glyphs, f->count * f->glyphBytes);
		if (!glyphs) {
			goto null;
		}
		const uint8_t* widths = gen3_rom_bytes(mem, f->widths, f->count);
		if (!widths) {
			goto null;
		}
		int32_t height = f->id < ui->fontInfoCount ? heights[f->id * 12 + 5] & 0xFF : 16;
		struct Gen3Font font = { { glyphs, f->count * f->glyphBytes }, { widths, f->count }, f->glyphBytes, height };
		int32_t at = 0;
		while (at < a->fontsSize && a->fonts[at].key != f->id) {
			++at;
		}
		a->fonts[at] = (struct Gen3AssetsFont) { f->id, font };
		if (at == a->fontsSize) {
			++a->fontsSize;
		}
	}
	const uint8_t* iconBytes = gen3_rom_bytes(mem, r->iconTable, r->iconCount * 8);
	if (!iconBytes) {
		goto null;
	}
	const uint8_t* itemTable = gen3_rom_bytes(mem, r->items, (r->iconCount - 1) * ITEM_SIZE);
	if (!itemTable) {
		goto null;
	}
	int32_t itemTableSize = (r->iconCount - 1) * ITEM_SIZE;
	int32_t itemCount = r->iconCount - 1;
	for (int32_t i = 0; i < itemCount; ++i) {
		int32_t at = i * ITEM_SIZE;
		if (at + ITEM_SIZE > itemTableSize) {
			goto null;
		}
		int64_t desc = u32(itemTable, at + 0x14);
		struct BagItem* item = &a->items[i];
		item->name = fixedString(itemTable, at, 14);
		item->description = (struct ByteArray) { NULL, 0 };
		if (desc >= 0x08000000LL && desc < 0x0A000000LL && !string(mem, desc, 300, &item->description)) {
			item->description = (struct ByteArray) { NULL, 0 }; /* string(desc) ?: emptyList() */
		}
		item->important = (int8_t) itemTable[at + 0x18] != 0;
	}
	a->itemsSize = itemCount;
	if (!(b = pointers(mem, r->pocketNames, r->pocketCount))) {
		goto null;
	}
	for (int32_t i = 0; i < r->pocketCount; ++i) {
		if (!string(mem, u32(b, i * 4), 32, &a->pocketNames[i])) {
			goto null;
		}
	}
	a->pocketNamesSize = r->pocketCount;

	/* return BagArt(...): the arguments in their order */
	if (!lzTiles(mem, r->bagMale, 0x1000, &a->bagMale) || !lzTiles(mem, r->bagFemale, 0x1000, &a->bagFemale) ||
	    !lzColors(mem, r->bagPalette, 0x80, 16, a->bagPalette)) {
		goto null;
	}
	if (!lzTiles(mem, r->arrowTiles, 0x100, &a->arrows) || !romColors(mem, r->arrowPalette, a->arrowPalette)) {
		goto null;
	}
	if (!(b = gen3_rom_bytes(mem, r->selectIcon, 0xC0))) {
		goto null;
	}
	a->selectIcon.bytes = (struct ByteArray) { b, 0xC0 };
	if (!string(mem, r->cancelLabel, 32, &a->cancelLabel)) {
		goto null;
	}
	if (!emerald && !string(mem, r->cancelDescription, 32, &a->cancelDescription)) {
		goto null;
	}
	if (!string(mem, r->times, 16, &a->times) || !string(mem, r->selector, 8, &a->selector)) {
		goto null;
	}
	if (emerald) {
		if (!string(mem, r->returnTo, 32, &a->returnTo)) {
			goto null;
		}
		if (!(b = pointers(mem, r->returnToPlaces, RETURN_PLACES))) {
			goto null;
		}
		for (int32_t i = 0; i < RETURN_PLACES; ++i) {
			if (!string(mem, u32(b, i * 4), 32, &a->returnToPlaces[i])) {
				goto null;
			}
		}
		a->returnToPlacesSize = RETURN_PLACES;
		if (!(b = gen3_rom_bytes(mem, r->tmhmMoves, TMHM_COUNT * 2))) {
			goto null;
		}
		colors(b, TMHM_COUNT * 2, TMHM_COUNT, a->tmhmMoves);
		a->tmhmMovesSize = TMHM_COUNT;
		if (!(b = gen3_rom_bytes(mem, r->moveNames, MOVE_COUNT * 13))) {
			goto null;
		}
		for (int32_t it = 0; it < MOVE_COUNT; ++it) {
			a->moveNames[it] = fixedString(b, it * 13, 13);
		}
		a->moveNamesSize = MOVE_COUNT;
		if (!string(mem, r->tmFormat, 32, &a->tmFormat) || !string(mem, r->hmFormat, 32, &a->hmFormat)) {
			goto null;
		}
		if (!(b = gen3_rom_bytes(mem, r->hmIcon, 0x80))) {
			goto null;
		}
		a->hmIcon.bytes = (struct ByteArray) { b, 0x80 };
		a->hasHmIcon = true;
		if (!(b = gen3_rom_bytes(mem, r->ballTiles, 0x80))) {
			goto null;
		}
		a->ball.bytes = (struct ByteArray) { b, 0x80 };
		a->hasBall = true;
		if (!romColors(mem, r->ballPalette, a->ballPalette)) {
			goto null;
		}
	} /* else: the empty lists, null icons and IntArray(16) of zeros calloc left */
	for (int32_t it = 0; it < r->iconCount * 2; ++it) {
		a->iconPointers[it] = u32(iconBytes, it * 4);
	}
	/* C: every icon icon() can give (ids 1 .. iconCount - 1), decoded now (BagArt.h) */
	for (int32_t id = 1; id < r->iconCount; ++id) {
		a->hasIcon[id] = decodeIcon(mem, a->iconPointers, id, &a->icons[id]);
	}
	return a;

null:
	free(unpacked);
	BagArt_free(a);
	return NULL;
}
