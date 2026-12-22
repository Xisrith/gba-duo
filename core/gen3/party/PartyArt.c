/* PartyArt.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyArt.kt (the comments on the types
 * and functions are in PartyArt.h). */
#include "party/PartyArt.h"

#include "Lz77.h"

#include <stdlib.h>
#include <string.h>

#define ICON_BYTES 0x400 /* the companion's ICON_BYTES (here before its use) */

/* rom(address, length): the Kotlin's lambda, kept by the art (PartyArt.h). */
static const uint8_t* rom(const struct PartyArt* art, int64_t address, int32_t length) {
	return gen3_rom_bytes(&art->rom, address, length);
}

/* private val icons = HashMap<Int, Pair<ByteArray, IntArray>?>() and speciesBytes: C: not kept (PartyArt.h). */

bool PartyArt_icon(const struct PartyArt* art, int32_t iconSpecies, struct PartyArt_Icon* out) {
	const uint8_t* b = rom(art, art->release->iconTable + iconSpecies * 4LL, 4);
	if (!b) {
		return false;
	}
	int64_t pointer = PartyArt_u32(b, 0);
	const uint8_t* tiles = rom(art, pointer, ICON_BYTES);
	if (!tiles) {
		return false;
	}
	b = rom(art, art->release->iconPaletteIndices + iconSpecies, 1);
	if (!b) {
		return false;
	}
	int32_t index = b[0] & 0xFF;
	b = rom(art, art->release->iconPaletteTable + index * 8LL, 4);
	if (!b) {
		return false;
	}
	int64_t palPointer = PartyArt_u32(b, 0);
	b = rom(art, palPointer, 32);
	if (!b) {
		return false;
	}
	PartyArt_colors(b, 32, 16, out->second);
	out->first = (struct ByteArray) { tiles, ICON_BYTES };
	return true;
}

struct PartyArt_Species PartyArt_species(const struct PartyArt* art, int32_t id) {
	struct PartyArt_Species out = { { NULL, 0 }, 255 };
	const uint8_t* b = rom(art, art->release->speciesNames + id * 11LL, 11);
	if (b) { /* ?.takeWhile { it != 0xFF.toByte() }?.map { it.toInt() and 0xFF } ?: emptyList() */
		int32_t n = 0;
		while (n < 11 && b[n] != 0xFF) {
			++n;
		}
		out.first = (struct ByteArray) { b, n };
	}
	b = rom(art, art->release->speciesInfo + id * 28LL + 0x10, 1);
	if (b) {
		out.second = b[0] & 0xFF;
	}
	return out;
}

int32_t PartyArt_animFrame(const struct PartyArt* art, int64_t anims, int32_t num, int32_t cmd) {
	const uint8_t* b = rom(art, anims + num * 4LL, 4);
	if (!b) {
		return 0;
	}
	int64_t table = PartyArt_u32(b, 0);
	const uint8_t* word = rom(art, table + cmd * 4LL, 4);
	if (!word) {
		return 0;
	}
	int32_t value = (int16_t) (uint16_t) ((word[0] & 0xFF) | ((word[1] & 0xFF) << 8)); /* .toShort().toInt() */
	return value < 0 ? 0 : value;
}

/* ---- companion object ---- */

int64_t PartyArt_u32(const uint8_t* b, int32_t at) {
	return (int64_t) (b[at] & 0xFF) | ((int64_t) (b[at + 1] & 0xFF) << 8) | ((int64_t) (b[at + 2] & 0xFF) << 16) |
	       ((int64_t) (b[at + 3] & 0xFF) << 24);
}

void PartyArt_colors(const uint8_t* b, int32_t size, int32_t count, int32_t* out) {
	for (int32_t it = 0; it < count; ++it) {
		out[it] = it * 2 + 1 < size ? (b[it * 2] & 0xFF) | ((b[it * 2 + 1] & 0xFF) << 8) : 0;
	}
}

void PartyArt_free(struct PartyArt* art) {
	if (!art) {
		return;
	}
	free((void*) art->bgTiles.data);
	free((void*) art->pokeball.data);
	free((void*) art->status.data);
	if (art->rs) {
		free((void*) art->rs->hpBar.data);
		free((void*) art->rs->orderText.data);
		free(art->rs);
	}
	free(art);
}

/* load's local functions. rom(address, length) is gen3_rom_bytes(mem, address, length). */

/* lz(address, maxPacked): allocated (size in *size), NULL for null. */
static uint8_t* lz(const struct Gen3Mem* mem, int64_t address, int32_t maxPacked, int32_t* size) {
	const uint8_t* packed = gen3_rom_bytes(mem, address, maxPacked);
	return packed ? Lz77_decompress(packed, maxPacked, 0, size) : NULL;
}

/* bytes(address, n): into out, false for null. */
static bool bytes(const struct Gen3Mem* mem, int64_t address, int32_t n, int32_t* out) {
	const uint8_t* b = gen3_rom_bytes(mem, address, n);
	if (!b) {
		return false;
	}
	for (int32_t it = 0; it < n; ++it) {
		out[it] = b[it] & 0xFF;
	}
	return true;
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

/* An lz(...)?.let { colors(it, count) } (after takeIf { it.size >= atLeast }): false for null. */
static bool lzColors(const struct Gen3Mem* mem, int64_t address, int32_t maxPacked, int32_t atLeast, int32_t count,
                     int32_t* out) {
	int32_t size = 0;
	uint8_t* unpacked = lz(mem, address, maxPacked, &size);
	if (!unpacked) {
		return false;
	}
	if (size < atLeast) {
		free(unpacked);
		return false;
	}
	PartyArt_colors(unpacked, size, count, out);
	free(unpacked);
	return true;
}

/* An lz(...)?.takeIf { it.size >= atLeast }: false for null (the bytes allocated into out). */
static bool lzBytes(const struct Gen3Mem* mem, int64_t address, int32_t maxPacked, int32_t atLeast, struct ByteArray* out) {
	int32_t size = 0;
	uint8_t* unpacked = lz(mem, address, maxPacked, &size);
	if (!unpacked) {
		return false;
	}
	if (size < atLeast) {
		free(unpacked);
		return false;
	}
	*out = (struct ByteArray) { unpacked, size };
	return true;
}

/* A rom(address, 2 * count)?.let { colors(it, count) }: false for null. */
static bool romColors(const struct Gen3Mem* mem, int64_t address, int32_t length, int32_t count, int32_t* out) {
	const uint8_t* b = gen3_rom_bytes(mem, address, length);
	if (!b) {
		return false;
	}
	PartyArt_colors(b, length, count, out);
	return true;
}

/* The icons' and items' centres on Ruby / Sapphire's screen (gUnknown_08376678, the standard layout), as
 * sPartyMenuSpriteCoords would give them (icon, item, status, ball: R / S draw no ball or status sprite). */
static const int32_t RS_ICON_CENTRES[6][2] = { { 16, 40 }, { 104, 18 }, { 104, 42 }, { 104, 66 }, { 104, 90 }, { 104, 114 } };

static struct PartyArt* loadRs(const struct PartyRelease* release, const struct Gen3Assets* assets,
                               const struct Gen3Mem* mem) {
	const struct PartyReleaseRs* rs = release->rs;
	struct PartyArt* a = calloc(1, sizeof(*a));
	if (!a || !(a->rs = calloc(1, sizeof(*a->rs)))) {
		free(a);
		return NULL;
	}
	const uint8_t* b = NULL;
	a->release = release;
	a->rom = *mem;
	a->assets = assets;
	if (!lzBytes(mem, release->bgGfx, 0x400, 0xE80, &a->bgTiles) ||
	    !lzColors(mem, release->bgPal, 0x200, 11 * 32, 11 * 16, a->bgPalette) ||
	    !lzColors(mem, release->bgTilemap, 0x800, 0x800, 0x400, a->bgMap) ||
	    !lzBytes(mem, release->statusGfx, 0x400, 0x380, &a->status) ||
	    !lzColors(mem, release->statusPal, 0x40, 0x20, 16, a->statusPalette)) {
		goto null;
	}
	a->bgPalette[0] = 0x7FFF; // party_menu.c sets the backdrop white after loading the palettes
	if (!(b = gen3_rom_bytes(mem, release->heldItemGfx, 0x40))) {
		goto null;
	}
	a->heldItem = (struct ByteArray) { b, 0x40 };
	if (!romColors(mem, release->heldItemPal, 0x20, 16, a->heldItemPalette) ||
	    !string(mem, release->eggNickname, 64, &a->eggNickname)) {
		goto null;
	}
	for (int32_t it = 0; it < 6; ++it) {
		a->spriteCoords[it][0] = RS_ICON_CENTRES[it][0];
		a->spriteCoords[it][1] = RS_ICON_CENTRES[it][1];
		a->spriteCoords[it][2] = RS_ICON_CENTRES[it][0] + 4; // the held item at (centre x, centre y + 6): its own centre
		a->spriteCoords[it][3] = RS_ICON_CENTRES[it][1] + 10;
	}
	struct PartyArtRs* r = a->rs;
	if (!bytes(mem, rs->slotMain, PartyArtRs_SLOT_MAIN, r->slotMain) ||
	    !bytes(mem, rs->slotWide, PartyArtRs_SLOT_WIDE, r->slotWide) ||
	    !bytes(mem, rs->slotWideEmpty, PartyArtRs_SLOT_WIDE, r->slotWideEmpty) ||
	    !lzBytes(mem, rs->hpBarGfx, 0x200, 12 * 32, &r->hpBar) ||
	    !lzBytes(mem, rs->orderTextGfx, 0x1000, 0x1000, &r->orderText) ||
	    !romColors(mem, rs->fontPalette, 0x20, 16, r->fontPalette)) {
		goto null;
	}
	if (!(b = gen3_rom_bytes(mem, rs->font4Glyphs, PartyArtRs_FONT4_TILES * 32))) {
		goto null;
	}
	r->font4Glyphs = (struct ByteArray) { b, PartyArtRs_FONT4_TILES * 32 };
	if (!(b = gen3_rom_bytes(mem, rs->font4Map, PartyArtRs_FONT4_CHARS * 2))) {
		goto null;
	}
	r->font4Map = (struct ByteArray) { b, PartyArtRs_FONT4_CHARS * 2 };
	if (!(b = gen3_rom_bytes(mem, rs->font4Widths, PartyArtRs_FONT4_TILES))) {
		goto null;
	}
	r->font4Widths = (struct ByteArray) { b, PartyArtRs_FONT4_TILES };
	return a;

null:
	PartyArt_free(a);
	return NULL;
}

struct PartyArt* PartyArt_load(const struct PartyRelease* release, const struct Gen3UiAddresses* ui,
                               const struct Gen3Assets* assets, const struct Gen3Mem* mem) {
	if (release->rs) {
		return loadRs(release, assets, mem);
	}
	struct PartyArt* a = calloc(1, sizeof(*a));
	if (!a) {
		return NULL;
	}
	const uint8_t* b = NULL;

	if (!lzBytes(mem, release->bgGfx, 0x400, 0, &a->bgTiles)) {
		goto null;
	}
	if (!lzColors(mem, release->bgPal, 0x200, 11 * 32, 11 * 16, a->bgPalette)) {
		goto null;
	}
	if (!lzColors(mem, release->bgTilemap, 0x400, 0x800, 0x400, a->bgMap)) {
		goto null;
	}
	if (!lzBytes(mem, release->pokeballGfx, 0x400, 0x400, &a->pokeball)) {
		goto null;
	}
	if (!lzColors(mem, release->pokeballPal, 0x40, 0, 16, a->pokeballPalette)) {
		goto null;
	}
	if (!lzBytes(mem, release->statusGfx, 0x400, 0x380, &a->status)) {
		goto null;
	}
	if (!lzColors(mem, release->statusPal, 0x40, 0, 16, a->statusPalette)) {
		goto null;
	}
	if (!(b = gen3_rom_bytes(mem, release->heldItemGfx, 0x40))) { /* held */
		goto null;
	}
	a->heldItem = (struct ByteArray) { b, 0x40 };
	if (!romColors(mem, release->heldItemPal, 0x20, 16, a->heldItemPalette)) { /* heldPal */
		goto null;
	}
	if (!romColors(mem, release->cancelTilemap, 28, 14, a->cancelMap)) { /* cancel */
		goto null;
	}
	int32_t rects[64];
	if (!bytes(mem, release->infoRects, 64, rects)) {
		goto null;
	}
	int32_t coords[6 * 8];
	if (!bytes(mem, release->spriteCoords, 6 * 8, coords)) { // PARTY_LAYOUT_SINGLE comes first
		goto null;
	}
	const uint8_t* p = gen3_rom_bytes(mem, release->actionStrings, 27 * 4); /* actions */
	if (!p) {
		goto null;
	}
	for (int32_t i = 0; i < 27; ++i) {
		if (!string(mem, PartyArt_u32(p, i * 4), 128, &a->actionStrings[i])) {
			a->actionStrings[i] = (struct ByteArray) { NULL, 0 }; /* ?: emptyList<Int>() */
		}
	}
	const uint8_t* infos = gen3_rom_bytes(mem, ui->fontInfos, ui->fontInfoCount * 12);
	if (!infos) {
		goto null;
	}
	/* fun spacing(font) = if (release.letterSpacing && font < ui.fontInfoCount) infos[font * 12 + 6] and 0xFF else 0 */
#define spacing(font) (release->letterSpacing && (font) < ui->fontInfoCount ? infos[(font) * 12 + 6] & 0xFF : 0)
	int32_t normal = assets->normalFont;
	if (normal < 0 || normal >= ui->fontInfoCount) {
		goto null; /* Kotlin: infos[normal * 12 + 8] throws */
	}
	int32_t colorsByte8 = infos[normal * 12 + 8] & 0xFF;
	int32_t colorsByte9 = infos[normal * 12 + 9] & 0xFF;

	/* return PartyArt(...): the arguments in their order */
	a->release = release;
	a->rom = *mem;
	a->assets = assets;
	if (!bytes(mem, release->slotMain, 70, a->slotMain) || !bytes(mem, release->slotMainNoHp, 70, a->slotMainNoHp) ||
	    !bytes(mem, release->slotWide, 54, a->slotWide) || !bytes(mem, release->slotWideNoHp, 54, a->slotWideNoHp) ||
	    !bytes(mem, release->slotWideEmpty, 54, a->slotWideEmpty)) {
		goto null;
	}
	memcpy(a->infoRects[0], rects + 4, 28 * sizeof(int32_t));  /* rects.copyOfRange(4, 32) */
	memcpy(a->infoRects[1], rects + 36, 28 * sizeof(int32_t)); /* rects.copyOfRange(36, 64) */
	for (int32_t it = 0; it < 6; ++it) {
		memcpy(a->spriteCoords[it], coords + it * 8, 8 * sizeof(int32_t));
	}
	if (!string(mem, release->eggNickname, 64, &a->eggNickname) || !string(mem, release->levelText, 64, &a->levelText) ||
	    !string(mem, release->slashText, 64, &a->slashText) || !string(mem, release->maleText, 64, &a->maleText) ||
	    !string(mem, release->femaleText, 64, &a->femaleText) || !string(mem, release->cancelText, 64, &a->cancelText)) {
		goto null;
	}
	if (release->hasStdFrameGfx) { /* release.stdFrameGfx?.let { rom(it, 0x120) ?: return null } */
		if (!(b = gen3_rom_bytes(mem, release->stdFrameGfx, 0x120))) {
			goto null;
		}
		a->stdFrame = (struct ByteArray) { b, 0x120 };
		a->hasStdFrame = true;
	}
	if (!romColors(mem, release->messagePalette, 32, 16, a->messagePalette)) {
		goto null;
	}
	if (!(a->smallFont = Gen3Assets_fontsGet(assets, 0)) || !(a->normalFont = Gen3Assets_fontsGet(assets, normal))) {
		goto null;
	}
	a->smallSpacing = spacing(0);
	a->normalSpacing = spacing(normal);
#undef spacing
	a->normalColors[0] = colorsByte8 >> 4;
	a->normalColors[1] = colorsByte9 & 0xF;
	a->normalColors[2] = colorsByte9 >> 4;
	return a;

null:
	PartyArt_free(a);
	return NULL;
}
