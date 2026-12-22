/* Gen3Assets.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Assets.kt. */
#ifndef GEN3_ASSETS_H
#define GEN3_ASSETS_H

#include "gen3_mem.h"
#include "kotlin.h"

#include <stdbool.h>
#include <stdint.h>

/** How a font's glyphs are stored in the ROM. */
enum FontFormat {
	/** FR / LG / Emerald: [glyphBytes] per glyph (64 = 16x16, 32 = 8x16), 2 bits a pixel. */
	FontFormat_2BPP = 0,
	/**
	 * Ruby / Sapphire's battle font (gFont3LatinGlyphs): 8x16, 4 bits a pixel, 64 bytes a glyph (the top tile, then the
	 * bottom one); 0xF the letter, 0xE its shadow, 0 the background. Converted at load to the 2bpp 8x16 form
	 * (glyphBytes 32), so Gen3Font draws it as it draws the others.
	 */
	FontFormat_RS_4BPP = 1,
};

/** A font in the ROM: [glyphBytes] per glyph (64 = 16x16, 32 = 8x16), 2 bits a pixel; one width byte per glyph. */
struct FontAddress {
	int32_t id;
	int64_t glyphs;
	int64_t widths;
	int32_t glyphBytes;
	int32_t count; /* default 0x200 */
	enum FontFormat format; /* default FontFormat_2BPP */
};

struct WindowTemplate;
struct WindowText;

/** How the game tracks how far the battle message has printed. */
enum TextProgress {
	/** FR / LG / Emerald: sTextPrinters (0x24 bytes each, by window): currentChar (+0) and active (+0x1B). */
	TextProgress_PRINTERS = 0,
	/**
	 * Ruby / Sapphire: one struct Window for all battle text (gWindowTemplate_Contest_MoveDescription): its state
	 * (u16 +0x16, 0 once done), the bytes it has taken from its text (u16 textIndex +0x1E) and the text (+0x20).
	 */
	TextProgress_RS_WINDOW = 1,
};

/* The most fonts a release lists (every one lists 3). */
#define Gen3UiAddresses_MAX_FONTS 3

/**
 * Where the battle UI's art lives in one ROM release (pret's symbol files for that exact release, each checked by
 * rebuilding the game's battle windows and comparing them with its own frames in a headless mGBA: identical pixels).
 */
struct Gen3UiAddresses {
	/** gBattleInterface_Textbox_Gfx / _Pal / _Tilemap (LZ77): the battle text box's tiles, 2 palettes, 32x64 map. */
	int64_t textboxTiles;
	int64_t textboxPalette;
	int64_t textboxTilemap;
	/** The map is stored as it is, not LZ77 (Ruby / Sapphire's gBattleTextboxTilemap, 0x1000 bytes). */
	bool textboxTilemapRaw;
	/** sStandardBattleWindowTemplates (8 bytes each) and sTextOnWindowsInfo_Normal (12 bytes each). */
	int64_t windowTemplates;
	int64_t windowTexts;
	/**
	 * Ruby / Sapphire have no window tables: their battle prints through one window at places set in code
	 * (battle_controller_player.c). Those windows, as the tables would have them (Gen3Assets_WINDOWS each); NULL where
	 * the ROM has the tables ([windowTemplates], [windowTexts]).
	 */
	const struct WindowTemplate* fixedTemplates;
	const struct WindowText* fixedTexts;
	/** gFontInfos: 12 bytes each, maxLetterHeight at +5. */
	int64_t fontInfos;
	int32_t fontInfoCount;
	struct FontAddress fonts[Gen3UiAddresses_MAX_FONTS];
	int32_t fontsSize;
	int64_t battleMenuText;
	int64_t yesNoText;
	int64_t ppText;
	/** [ppText] goes on to a second line the label leaves out (Ruby / Sapphire's "PP\nTYPE/"): its first line only. */
	bool ppTextFirstLine;
	int64_t typeText;
	int64_t dynamicColorsText;
	/** gTypeNames: 7 bytes each. */
	int64_t typeNames;
	/** gPPTextPalette: the PP colours by how much is left (4 states x 2 colours). */
	int64_t ppPalette;
	/** False where the game has no PP colours (Ruby / Sapphire print PP in the menu's colours always). */
	bool hasPpPalette;
	/** The player's window frames (Options > FRAME): {tiles (9 of them), palette} pointers, [userFrameCount] of them. */
	int64_t userFrames;
	int32_t userFrameCount;
	/** gBattleWindowTextPalette (LZ77) for palette 5; null where the game sets it in code (FR/LG: battle_bg.c). */
	int64_t windowTextPalette;
	bool hasWindowTextPalette;
	/**
	 * Palette 5's colours 12..15 where the game sets them in code (no [windowTextPalette]): FR / LG battle_bg.c
	 * RGB(9,9,9) RGB(9,9,9) RGB(31,31,31) RGB(26,26,25); Ruby / Sapphire ApplyPlayerChosenFrameToBattleMenu the same
	 * but colour 12, 0x7FE0.
	 */
	int32_t codeTextColors[4];
	/**
	 * The message's printing progress: sTextPrinters (RAM, 0x24 bytes each, indexed by window), or Ruby / Sapphire's
	 * battle window (see [textProgress]).
	 */
	int64_t textPrinters;
	enum TextProgress textProgress;
	/** gSaveBlock2Ptr (RAM): the options, with the window frame type, at +0x14. */
	int64_t saveBlock2Ptr;
	/** [saveBlock2Ptr] is SaveBlock2 itself, at a fixed address (Ruby / Sapphire's gSaveBlock2), not a pointer to it. */
	bool saveBlock2Fixed;
	/** The window the move's type is printed in (B_WIN_MOVE_TYPE: 8 in FR/LG, 10 in Emerald). */
	int32_t typeWindow;
	/**
	 * The level-up window's stat names (FR / LG sLevelUpWindowStatNames, Emerald sLvlUpStatStrings: six pointers in the
	 * window's order, MAX. HP .. SPEED) and its plus and minus signs.
	 */
	int64_t levelUpStatNames;
	/**
	 * Ruby / Sapphire's names (gUnknown_0840165C) are in their 2-column window's order (HP, SP. ATK, ATTACK, SP. DEF,
	 * DEFENSE, SPEED) and padded with spaces: the pointers to take for the window's order, the padding left out.
	 * NULL: in the window's order already, as they are.
	 */
	const int32_t* levelUpStatOrder;
	int64_t levelUpPlus;
	int64_t levelUpMinus;
	/** FONT_NORMAL's id: what the level-up window prints in (FR / LG 2, Emerald 1). */
	int32_t normalFont;
	/** FR / LG print a gain as " n" from 12 after the sign (6 for two digits), Emerald as "n" from 18 (12). */
	bool levelUpGainSpaced;
	/**
	 * The battle buttons' art: the party menu's slot boxes (gPartyMenuBg_Gfx / _Pal, LZ77, and sSlotTilemap_WideNoHP,
	 * 18x3 tile numbers) and the summary screen's type icons.
	 * - FireRed / LeafGreen: gMenuInfoElements_Gfx (128-pixel-wide 4bpp sheet), gMenuInfoElements2_Pal (single 16-color
	 *   palette), and sMenuInfoIcons (width, height, first tile per icon; a type's at type + 1). FR/LG's ROM and
	 *   summary screen only have this single-palette sheet (no gMoveTypes_Gfx / _Pal).
	 * - Emerald: gMoveTypes_Gfx and gMoveTypes_Pal (LZ77, 3 16-color palettes) with gTypeIconPaletteNums (13..15 per
	 *   type), matching Emerald's summary screen.
	 */
	int64_t partyBgTiles;
	int64_t partyBgPalette;
	int64_t slotWideNoHp;
	/**
	 * The wide slot box's columns: 18 (FR / LG / Emerald), 19 (Ruby / Sapphire's gUnknown_08376A25, plain in the
	 * middle: one of its middle columns is left out at load, so every release has 18).
	 */
	int32_t slotColumns;
	/**
	 * Ruby / Sapphire colour a slot box by its whole palette bank (party_menu.c: 3 the box, 7 the box chosen); FR / LG /
	 * Emerald load a few palBuffer colours into bank 3.
	 */
	bool slotBankSwap;
	int64_t menuInfoTiles;
	int64_t menuInfoPalette;
	int64_t menuInfoIcons;
	int64_t moveTypesTiles;
	int64_t moveTypesPalette;
	int64_t moveTypesPalNums;
	bool hasMoveTypes;
	/** What a right-aligned number is padded with: FR / LG / Emerald CHAR_SPACER (0x77), Ruby / Sapphire a space. */
	int32_t numberPad;
};

/* ---- Gen3UiAddresses' companion object ---- */

extern const struct Gen3UiAddresses Gen3UiAddresses_FIRERED_11;
extern const struct Gen3UiAddresses Gen3UiAddresses_LEAFGREEN_11;
extern const struct Gen3UiAddresses Gen3UiAddresses_EMERALD;
extern const struct Gen3UiAddresses Gen3UiAddresses_RUBY_12;
extern const struct Gen3UiAddresses Gen3UiAddresses_SAPPHIRE_12;

struct WindowTemplate {
	int32_t left;
	int32_t top;
	int32_t width;
	int32_t height;
	int32_t palette;
};

struct WindowText {
	int32_t fill;
	int32_t font;
	int32_t x;
	int32_t y;
	int32_t letterSpacing;
	int32_t lineSpacing;
	int32_t fg;
	int32_t bg;
	int32_t shadow;
};

struct Gen3Font {
	struct ByteArray glyphs;
	struct ByteArray widths;
	int32_t glyphBytes;
	int32_t height;
};

int32_t Gen3Font_width(const struct Gen3Font* font, int32_t glyph);

/** 0 empty, 1 the letter, 2 its shadow, 3 the glyph's background; [x] 0..15, [y] 0..15. */
int32_t Gen3Font_pixel(const struct Gen3Font* font, int32_t glyph, int32_t x, int32_t y);

/* Sizes the Kotlin lists have (the C arrays' bounds). */
#define Gen3Assets_WINDOWS 24
#define Gen3Assets_TYPES 18
#define Gen3Assets_MAX_FRAMES 20 /* userFrameCount: FR / LG 10, Emerald 20 */
#define Gen3Assets_STAT_NAMES 6
#define Gen3Assets_PARTY_PALETTES 11
#define Gen3Assets_SLOT_TILES (18 * 3)
#define Gen3Assets_MENU_INFO_ICONS 24
#define Gen3Assets_MOVE_TYPE_PALETTES 3

/* An entry of fonts (a Map<Int, Gen3Font>, in its order). */
struct Gen3AssetsFont {
	int32_t key;
	struct Gen3Font value;
};

/**
 * The battle UI's art for one game, read from its ROM once at game start and never again: the text box's tiles,
 * palettes and map, the window layouts and text styles, the fonts, the menu strings, type names, PP colours and every
 * window frame the Options menu offers. Immutable, so the bottom screen can build its pictures from it on any thread.
 *
 * C: the decompressed arrays (tiles, partyBgTiles) are allocated and freed with Gen3Assets_free; every other
 * ByteArray and List<Int> of bytes points into the ROM (the Kotlin's copies of it).
 */
struct Gen3Assets {
	struct ByteArray tiles;
	int32_t textboxPalette[32];
	int32_t tilemap[0x800];
	struct WindowTemplate templates[Gen3Assets_WINDOWS];
	struct WindowText texts[Gen3Assets_WINDOWS];
	struct Gen3AssetsFont fonts[Gen3UiAddresses_MAX_FONTS];
	int32_t fontsSize;
	struct ByteArray battleMenu;
	struct ByteArray yesNoChoice;
	struct ByteArray ppLabel;
	struct ByteArray typeLabel;
	struct ByteArray dynamicColors;
	struct ByteArray typeNames[Gen3Assets_TYPES];
	int32_t ppPalette[16];
	/** False: no PP colours (Ruby / Sapphire), the PP printed in the menu's colours whatever is left. */
	bool hasPpPalette;
	struct ByteArray frameTiles[Gen3Assets_MAX_FRAMES];
	int32_t frameTilesSize;
	int32_t framePalettes[Gen3Assets_MAX_FRAMES][16];
	int32_t framePalettesSize;
	int32_t windowTextPalette[16];
	int32_t typeWindow;
	/** The level-up window's six stat names in its order (MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED), its signs. */
	struct ByteArray levelUpStatNames[Gen3Assets_STAT_NAMES];
	struct ByteArray levelUpPlus;
	struct ByteArray levelUpMinus;
	int32_t normalFont;
	bool levelUpGainSpaced;
	/** The party menu's background tiles (4bpp) and its 11 palettes (BGR555): the slot boxes' art and colours. */
	struct ByteArray partyBgTiles;
	int32_t partyBgPalette[Gen3Assets_PARTY_PALETTES * 16];
	/** The wide slot box without an HP bar: 18 x 3 tile numbers into [partyBgTiles]. */
	int32_t slotWideNoHp[Gen3Assets_SLOT_TILES];
	/** Gen3UiAddresses.slotBankSwap: the boxes in banks 3 and 7 of [partyBgPalette] as they are. */
	bool slotBankSwap;
	/** Gen3UiAddresses.numberPad. */
	int32_t numberPad;
	/** The summary screen's icon sheet (4bpp tiles, 16 a row), its palette, and each icon's width, height and first tile. */
	struct ByteArray menuInfoTiles;
	int32_t menuInfoPalette[16];
	int32_t menuInfoIcons[Gen3Assets_MENU_INFO_ICONS][3];
	/** Emerald's 3-palette summary-screen type icons (4bpp, 4x2 tiles per type), 3 palettes (BGR555), and per-type
	 * palette bank (0..2). False on FR/LG, which use menuInfoTiles / menuInfoPalette. */
	struct ByteArray moveTypesTiles;
	int32_t moveTypesPalette[Gen3Assets_MOVE_TYPE_PALETTES * 16];
	int32_t moveTypesPalBank[Gen3Assets_TYPES];
	bool hasMoveTypes;
	/** The glyphs of the fonts converted at load (FontFormat_RS_4BPP), by [fonts]' place; NULL for one kept in the ROM. */
	uint8_t* convertedGlyphs[Gen3UiAddresses_MAX_FONTS];
};

/* fonts[id]: NULL when the map has no such key. */
const struct Gen3Font* Gen3Assets_fontsGet(const struct Gen3Assets* assets, int32_t id);

/** Reads everything from the ROM through [rom] (bus address, length); null if any piece is missing or bad.
 * C: the ROM is mem's (gen3_rom_bytes); the result is allocated (Gen3Assets_free), NULL for null. */
struct Gen3Assets* Gen3Assets_load(const struct Gen3UiAddresses* a, const struct Gen3Mem* mem);

void Gen3Assets_free(struct Gen3Assets* assets);

#endif
