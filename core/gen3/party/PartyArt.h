/* PartyArt.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyArt.kt. */
#ifndef GEN3_PARTY_PARTY_ART_H
#define GEN3_PARTY_PARTY_ART_H

#include "Gen3Assets.h"
#include "gen3_mem.h"
#include "kotlin.h"
#include "party/PartyRelease.h"

#include <stdbool.h>
#include <stdint.h>

/* C: the sizes of PartyArt's arrays, from load's reads. */
#define PartyArt_BG_PALETTE (11 * 16)
#define PartyArt_BG_MAP 0x400
#define PartyArt_SLOT_MAIN 70
#define PartyArt_SLOT_WIDE 54
#define PartyArt_CANCEL_MAP 14
#define PartyArt_INFO_RECT 28
#define PartyArt_SPRITE_COORDS 8
#define PartyArt_ACTION_STRINGS 27

struct PartyArtRs;

/* A species' icon: Pair<ByteArray, IntArray>, the tiles (a view on the ROM) and the palette. */
struct PartyArt_Icon {
	struct ByteArray first;
	int32_t second[16];
};

/* A species' name and gender ratio: Pair<List<Int>, Int> (the name a view on the ROM). */
struct PartyArt_Species {
	struct ByteArray first;
	int32_t second;
};

/**
 * The party menu's art for one game, read from its ROM (see [PartyRelease]): the background and slot box tiles with
 * their palettes, the Poké Ball, status, held item marks, the strings, the layout tables, and the Pokémon icons (read
 * the first time each species shows, then kept). Fonts and window frames come from the battle UI's [Gen3Assets].
 * Thread-confined to the render thread (the icon cache), immutable otherwise.
 *
 * C: allocated by PartyArt_load, freed with PartyArt_free. The decompressed sheets (bgTiles, pokeball, status) are
 * allocated there; every other ByteArray and List<Int> of bytes points into the ROM (the Kotlin's copies of it). The
 * two caches (icons, speciesBytes) are not kept: an icon and a species are pointers into the ROM and a few colours,
 * found again on each call (icon, species) from the same ROM bytes, so every call gives what the Kotlin's cache
 * gives, with nothing allocated and nothing decoded (an icon's tiles are not packed). rom is the reader the Kotlin
 * keeps for them: a copy of the load's Gen3Mem, of which only the ROM (rom, romSize) is read.
 */
struct PartyArt {
	const struct PartyRelease* release;
	struct Gen3Mem rom;
	const struct Gen3Assets* assets;
	/** 4bpp tiles of gPartyMenuBg_Gfx (32 bytes each). */
	struct ByteArray bgTiles;
	/** The 11 background palettes as BGR555 (the game's palBuffer: what the slot box colours are picked from). */
	int32_t bgPalette[PartyArt_BG_PALETTE];
	/** The background's 32x32 map (BG entries). */
	int32_t bgMap[PartyArt_BG_MAP];
	int32_t slotMain[PartyArt_SLOT_MAIN];
	int32_t slotMainNoHp[PartyArt_SLOT_MAIN];
	int32_t slotWide[PartyArt_SLOT_WIDE];
	int32_t slotWideNoHp[PartyArt_SLOT_WIDE];
	int32_t slotWideEmpty[PartyArt_SLOT_WIDE];
	int32_t cancelMap[PartyArt_CANCEL_MAP];
	struct ByteArray pokeball;
	int32_t pokeballPalette[16];
	struct ByteArray status;
	int32_t statusPalette[16];
	struct ByteArray heldItem;
	int32_t heldItemPalette[16];
	/** sPartyBoxInfoRects' dimensions: [0] the left column, [1] the right (x, y, w, h of name, level, gender, HP, max HP, bar). */
	int32_t infoRects[2][PartyArt_INFO_RECT];
	/** sPartyMenuSpriteCoords for the single layout: per slot icon x y, item x y, status x y, ball x y. */
	int32_t spriteCoords[6][PartyArt_SPRITE_COORDS];
	struct ByteArray eggNickname;
	struct ByteArray levelText;
	struct ByteArray slashText;
	struct ByteArray maleText;
	struct ByteArray femaleText;
	struct ByteArray cancelText;
	/** The party menu's messages by PARTY_MSG_* id. */
	struct ByteArray actionStrings[PartyArt_ACTION_STRINGS];
	/** The message box: frame tiles (9, 4bpp; null for the player's own frame, from [assets]) and the text palette.
	 * C: hasStdFrame false for null. */
	struct ByteArray stdFrame;
	bool hasStdFrame;
	int32_t messagePalette[16];
	/* C: the fonts are [assets]'s own. */
	const struct Gen3Font* smallFont;
	const struct Gen3Font* normalFont;
	int32_t smallSpacing;
	int32_t normalSpacing;
	/** FONT_NORMAL's own colours (fg, bg, shadow): what the message prints in. */
	int32_t normalColors[3];
	/** Ruby / Sapphire's own art (PartyRelease.rs); NULL for the other releases. */
	struct PartyArtRs* rs;
};

/* C: the sizes of PartyArtRs' arrays. */
#define PartyArtRs_SLOT_MAIN (11 * 7)
#define PartyArtRs_SLOT_WIDE (19 * 3)
#define PartyArtRs_FONT4_TILES 220
#define PartyArtRs_FONT4_CHARS 0xF7

/**
 * Ruby / Sapphire's party menu art besides what [PartyArt] holds (PartyReleaseRs): the slot boxes' tile numbers, the
 * HP bar's and the order text's BG0 tiles (4bpp, decompressed), the small font (its 4bpp tiles, each character's lower
 * tile, the tiles' widths: views on the ROM) and the sprites' text palette.
 */
struct PartyArtRs {
	int32_t slotMain[PartyArtRs_SLOT_MAIN];
	int32_t slotWide[PartyArtRs_SLOT_WIDE];
	int32_t slotWideEmpty[PartyArtRs_SLOT_WIDE];
	struct ByteArray hpBar;
	struct ByteArray orderText;
	struct ByteArray font4Glyphs;
	struct ByteArray font4Map;
	struct ByteArray font4Widths;
	int32_t fontPalette[16];
};

/** A species' icon (2 frames of 32x32, 4bpp) and its palette (BGR555); null if the ROM doesn't have it.
 * C: false for null, else true and the icon in out (PartyArt.h: no cache). */
bool PartyArt_icon(const struct PartyArt* art, int32_t iconSpecies, struct PartyArt_Icon* out);

/** A species' name (the game's bytes) and its gender ratio (0 male only, 254 female only, 255 genderless).
 * C: no cache (PartyArt.h). */
struct PartyArt_Species PartyArt_species(const struct PartyArt* art, int32_t id);

/** Reads an AnimCmd's image value (the frame) from the ROM: anim table [anims], animation [num], command [cmd]. */
int32_t PartyArt_animFrame(const struct PartyArt* art, int64_t anims, int32_t num, int32_t cmd);

/* ---- companion object ---- */

int64_t PartyArt_u32(const uint8_t* b, int32_t at);

/* colors(b, count): C: b is size bytes; into out. Kotlin: throws where b is shorter than count colours; C: 0 there. */
void PartyArt_colors(const uint8_t* b, int32_t size, int32_t count, int32_t* out);

/** Loads everything but the icons through [rom] (bus address, length); null if any piece is missing or bad.
 * C: rom is gen3_rom_bytes on mem (copied into the art: PartyArt.h); the result is allocated (PartyArt_free), NULL for
 * null. release, ui and assets stay the caller's; assets must outlive the art (its fonts and frames are drawn from). */
struct PartyArt* PartyArt_load(const struct PartyRelease* release, const struct Gen3UiAddresses* ui,
                               const struct Gen3Assets* assets, const struct Gen3Mem* mem);

void PartyArt_free(struct PartyArt* art);

#endif
