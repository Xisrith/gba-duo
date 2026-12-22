/* PartyRelease.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyRelease.kt. */
#ifndef GEN3_PARTY_PARTY_RELEASE_H
#define GEN3_PARTY_PARTY_RELEASE_H

#include <stdbool.h>
#include <stdint.h>

struct PartyReleaseRs;

/**
 * Where the party menu (pret party_menu.c) lives in one ROM release: its RAM state and its art, from the pret symbol
 * files of that exact release (pokefirered_rev1 / pokeleafgreen_rev1 / pokeemerald). Each value was checked in a
 * headless mGBA: the RAM by reading it while the menu is open from the research states, the art by rebuilding the
 * menu from it and comparing with the game's own frames (gba-duo-research coord/ui-party.md).
 */
struct PartyRelease {
	// ---- RAM ----
	/** gPlayerParty: 6 x 100 bytes (in battle the menu shows it in battle order, which is how it sits then). */
	int64_t party;
	/** gPlayerPartyCount (u8). */
	int64_t partyCount;
	/** gPartyMenu: menuType:4 layout:2 at +8, slotId +9, slotId2 +10, action +11. */
	int64_t partyMenu;
	/** sPartyMenuInternal (a pointer): chooseMultiple / lastSelectedSlot / messageId bits at +8, windowId[3] at +12. */
	int64_t partyMenuInternal;
	/** sPartyMenuBoxes (a pointer): 16 bytes a slot, the sprite ids (mon, item, ball, status) at +9..+12. */
	int64_t partyMenuBoxes;
	/** gSprites: 0x44 bytes each. */
	int64_t sprites;
	/** gTasks: 16 x 0x28 bytes, func at +0, isActive at +4. */
	int64_t tasks;
	/** gStringVar4: the party menu's message, expanded, once its window is up. */
	int64_t stringVar4;
	/** The party menu's task funcs (Thumb addresses): choosing a Pokémon, closing (fading out). */
	int64_t chooseMonTask;
	int64_t closeTask;
	/** CB2_InitPartyMenu (the setup, black) and CB2_UpdatePartyMenu (the menu running). */
	int64_t initCb2;
	int64_t updateCb2;

	// ---- ROM ----
	/** gPartyMenuBg_Gfx / _Pal / _Tilemap (LZ77): the background and the slot boxes' tiles, 11 palettes, a 32x32 map. */
	int64_t bgGfx;
	int64_t bgPal;
	int64_t bgTilemap;
	/** gPartyMenuPokeball_Gfx / _Pal (LZ77): the 32x32 Poké Ball (closed, then open). */
	int64_t pokeballGfx;
	int64_t pokeballPal;
	/** gStatusGfx_Icons / gStatusPal_Icons (LZ77): the 32x8 status icons (PSN PAR SLP FRZ BRN PKRS FNT). */
	int64_t statusGfx;
	int64_t statusPal;
	/** sHeldItemGfx / sHeldItemPalette: the 8x8 held item and mail marks. */
	int64_t heldItemGfx;
	int64_t heldItemPal;
	/** sSlotTilemap_Main (10x7), _MainNoHP, _Wide (18x3), _WideNoHP, _WideEmpty: tile numbers into bgGfx. */
	int64_t slotMain;
	int64_t slotMainNoHp;
	int64_t slotWide;
	int64_t slotWideNoHp;
	int64_t slotWideEmpty;
	/** sCancelButton_Tilemap: 7x2 BG entries. */
	int64_t cancelTilemap;
	/** sPartyBoxInfoRects: {blit func, 24 dimension bytes, 4 description bytes} for the left and the right column. */
	int64_t infoRects;
	/** sPartyMenuSpriteCoords: per layout, per slot: icon x y, held item x y, status x y, ball x y. */
	int64_t spriteCoords;
	/** gMonIconTable (pointers), gMonIconPaletteIndices (u8), gMonIconPaletteTable ({data, tag}). */
	int64_t iconTable;
	int64_t iconPaletteIndices;
	int64_t iconPaletteTable;
	/** gSpeciesNames (11 bytes each) and gSpeciesInfo / gBaseStats (28 bytes each, genderRatio at +0x10). */
	int64_t speciesNames;
	int64_t speciesInfo;
	/** Strings: the egg's name, "Lv" (FR / LG gText_Lv, Emerald gText_LevelSymbol), "/", the gender signs, CANCEL. */
	int64_t eggNickname;
	int64_t levelText;
	int64_t slashText;
	int64_t maleText;
	int64_t femaleText;
	int64_t cancelText;
	/** sActionStringTable: the party menu's messages by PARTY_MSG_* id. */
	int64_t actionStrings;
	/**
	 * The message box's frame: FR / LG the standard frame (gStdTextWindow_Gfx, palette gTextWindowPalettes[3]);
	 * Emerald the player's own frame (Options > FRAME, [userFrame]) with gStandardMenuPalette for the text.
	 * C: stdFrameGfx is Long?: hasStdFrameGfx false for null (the value 0).
	 */
	int64_t stdFrameGfx;
	bool hasStdFrameGfx;
	int64_t messagePalette;
	bool userFrame;
	/** The text printer's y in the message window (FR / LG 2, Emerald 1). */
	int32_t messageY;
	/** What ConvertIntToDecimalStringN pads a right-aligned number with: FR / LG a space, Emerald CHAR_SPACER. */
	int32_t numberPad;
	/** The text printer adds the font's letter spacing (Emerald); FR / LG add it to Japanese text only. */
	bool letterSpacing;
	/** Emerald colours an empty slot's box (PARTY_PAL_NO_MON); FR / LG leave it as drawn. */
	bool noMonPalette;
	/**
	 * gMain.callback2 of the screens before the game proper (the copyright screen at boot or after a soft reset, the
	 * title screen, the CONTINUE / NEW GAME menu): the save in RAM is not yet the game being played (FR / LG load it
	 * at boot, so its party is there through the intro). Checked in a headless mGBA: boot, intro, title, CONTINUE,
	 * the field, a soft reset.
	 * C: the Set's items in its order, and their count.
	 */
	const int64_t* preGameCb2s;
	int32_t preGameCb2sSize;
	/**
	 * Ruby / Sapphire's party menu, an older design drawn another way (party/PartyScreenRs.h); NULL for FR / LG /
	 * Emerald. Of the fields above, Ruby and Sapphire have the RAM ones, bgGfx / bgPal / bgTilemap (gPartyMenuMisc_*),
	 * status*, heldItem*, the icon and species tables, eggNickname and preGameCb2s; the rest are 0.
	 */
	const struct PartyReleaseRs* rs;
};

/**
 * What Ruby / Sapphire's party menu draws from besides (gba-duo-research pret/rs-party-menus.md D): its slot boxes are
 * tile maps on BG3 coloured by their whole palette bank, "Lv", the gender signs, the status and the HP bar BG0 tiles,
 * the name, level and HP sprites in the small font (font 4).
 */
struct PartyReleaseRs {
	/** The first (big) slot's box, 11 x 7 tile numbers into bgGfx; the other slots' (19 x 3), filled and empty. */
	int64_t slotMain;
	int64_t slotWide;
	int64_t slotWideEmpty;
	/** gPartyMenuHpBar_Gfx (LZ77, 12 tiles at BG0 tile 0x100): the bar 0..8 pixels full, "HP", its end. */
	int64_t hpBarGfx;
	/** gPartyMenuOrderText_Gfx (LZ77, 128 tiles at BG0 tile 0x10C): "Lv" at 0x14C, the male sign 0x14E, female 0x150. */
	int64_t orderTextGfx;
	/** Font 4: gFont4LatinGlyphs (4bpp 8x8 tiles), sFontType1Map (a character's upper and lower tile), sFont4Widths. */
	int64_t font4Glyphs;
	int64_t font4Map;
	int64_t font4Widths;
	/** gFontDefaultPalette: the sprites' text, white (15) with a dark shadow (1). */
	int64_t fontPalette;
};

/* ---- companion object ---- */

extern const struct PartyRelease PartyRelease_FIRERED_11;
extern const struct PartyRelease PartyRelease_LEAFGREEN_11;
extern const struct PartyRelease PartyRelease_EMERALD;
extern const struct PartyRelease PartyRelease_RUBY_12;
extern const struct PartyRelease PartyRelease_SAPPHIRE_12;

/** By the game's name in [com.khumam.gbaduo.gen3.Gen3Game.name]; null: no rebuilt party menu (the mirror).
 * C: NULL for null. */
const struct PartyRelease* PartyRelease_of(const char* gameName);

#endif
