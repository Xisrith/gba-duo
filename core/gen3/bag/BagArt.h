/* BagArt.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagArt.kt. */
#ifndef GEN3_BAG_BAG_ART_H
#define GEN3_BAG_BAG_ART_H

#include "Gen3Assets.h"
#include "bag/BagRelease.h"
#include "gen3_mem.h"
#include "kotlin.h"

#include <stdbool.h>
#include <stdint.h>

/** 4bpp tiles (32 bytes each) and 16-colour palettes as BGR555.
 * C: bytes is a decompressed sheet (allocated, freed with BagArt_free) or a view on the ROM. */
struct Tiles {
	struct ByteArray bytes;
};

/** Colour index 0..15 of pixel ([x], [y]) of tile [tile]; 0 outside the sheet. */
int32_t Tiles_index(const struct Tiles* t, int32_t tile, int32_t x, int32_t y);

/** One item as the Bag shows it: its name and description (the game's encoded bytes) and whether it counts.
 * C: name and description point into the ROM. */
struct BagItem {
	struct ByteArray name;
	struct ByteArray description;
	bool important;
};

/** An item's icon: 24x24 colour indices and its palette; the return arrow for [itemId] out of range.
 * C: each index (0..15) a byte, not an Int: the same values in a quarter of the room (378 icons are decoded). */
struct BagArt_Icon {
	uint8_t pixels[24 * 24];
	int32_t palette[16];
};

/* C: the bounds of BagArt's lists, from the releases' tables (BagRelease) and the companion's constants. */
#define BagArt_MAX_ICONS 378   /* iconCount: FR / LG 376, Emerald 378 */
#define BagArt_MAX_POCKETS 5   /* pocketCount: FR / LG 3, Emerald 5 */
#define BagArt_MAX_PALETTES 48 /* the background's colours: FR / LG 48, Emerald 32 */
#define BagArt_RETURN_PLACES 12
#define BagArt_TMHM_COUNT 58
#define BagArt_MOVE_COUNT 355

/**
 * The Bag's art for one game, read from its ROM once and never again: the background, the bag and arrow sprites, the
 * fonts, the strings and every item's name, description and icon pointers (icons are decoded on first use). Built on
 * the game's thread at load; [icon] may be called from the render thread afterwards (it only caches).
 *
 * C: the icons are decoded in load, all of them, into icons (the Kotlin decodes each on first use and caches it):
 * the same icon for every call, and nothing allocated after the game has loaded (docs/rewrite-spec.md 6.5). So the
 * rom reader is not kept. The decompressed sheets (bgTiles, bagMale, bagFemale, arrows) are allocated; every other
 * ByteArray points into the ROM (the Kotlin's copies of it). Allocated by BagArt_load, freed with BagArt_free.
 * A List is an array of the bound above and its Size; an empty Kotlin list is size 0.
 */
struct BagArt {
	const struct BagRelease* release;
	struct Tiles bgTiles;
	/** 32x32 tilemap entries. */
	int32_t bgMap[0x400];
	/** The background palettes (male, female), 16 colours each from index 0. */
	int32_t bgPalettes[BagArt_MAX_PALETTES];
	int32_t bgPalettesSize;
	int32_t bgPalettesFemale[BagArt_MAX_PALETTES];
	int32_t bgPalettesFemaleSize;
	struct Tiles bagMale;
	struct Tiles bagFemale;
	int32_t bagPalette[16];
	/** FR / LG: BG palette 15 (the windows' text); Emerald: BG palette 1 of [bgPalettes]. */
	int32_t windowPalette[16];
	int32_t windowPaletteFemale[16];
	struct Tiles arrows;
	int32_t arrowPalette[16];
	struct Tiles selectIcon;
	struct Gen3AssetsFont fonts[Gen3UiAddresses_MAX_FONTS];
	int32_t fontsSize;
	struct BagItem items[BagArt_MAX_ICONS - 1];
	int32_t itemsSize;
	struct ByteArray pocketNames[BagArt_MAX_POCKETS];
	int32_t pocketNamesSize;
	struct ByteArray cancelLabel;
	struct ByteArray cancelDescription;
	struct ByteArray times;
	struct ByteArray selector;
	struct ByteArray returnTo;
	struct ByteArray returnToPlaces[BagArt_RETURN_PLACES];
	int32_t returnToPlacesSize;
	int32_t tmhmMoves[BagArt_TMHM_COUNT];
	int32_t tmhmMovesSize;
	struct ByteArray moveNames[BagArt_MOVE_COUNT];
	int32_t moveNamesSize;
	struct ByteArray tmFormat;
	struct ByteArray hmFormat;
	/* hmIcon, ball: Tiles?, has* false for null. */
	struct Tiles hmIcon;
	bool hasHmIcon;
	struct Tiles ball;
	bool hasBall;
	int32_t ballPalette[16];
	int64_t iconPointers[BagArt_MAX_ICONS * 2];
	/* private val icons = HashMap<Int, Icon?>(): C: every id's icon, decoded in load (hasIcon false: null). */
	struct BagArt_Icon icons[BagArt_MAX_ICONS];
	bool hasIcon[BagArt_MAX_ICONS];
};

/* fonts[id]: NULL when the map has no such key. */
const struct Gen3Font* BagArt_fontsGet(const struct BagArt* art, int32_t id);

/* C: NULL for null. */
const struct BagArt_Icon* BagArt_icon(const struct BagArt* art, int32_t itemId);

/* ---- companion object ---- */

/** Reads everything through [rom] (bus address, length); null if any piece is missing or bad.
 * C: rom is gen3_rom_bytes on mem; the result is allocated (BagArt_free), NULL for null. r and ui stay the caller's. */
struct BagArt* BagArt_load(const struct BagRelease* r, const struct Gen3UiAddresses* ui, const struct Gen3Mem* mem);

void BagArt_free(struct BagArt* art);

#endif
