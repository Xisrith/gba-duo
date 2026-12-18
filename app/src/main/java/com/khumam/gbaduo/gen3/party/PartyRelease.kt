package com.khumam.gbaduo.gen3.party

/**
 * Where the party menu (pret party_menu.c) lives in one ROM release: its RAM state and its art, from the pret symbol
 * files of that exact release (pokefirered_rev1 / pokeleafgreen_rev1 / pokeemerald). Each value was checked in a
 * headless mGBA: the RAM by reading it while the menu is open from the research states, the art by rebuilding the
 * menu from it and comparing with the game's own frames (gba-duo-research coord/ui-party.md).
 */
data class PartyRelease(
    // ---- RAM ----
    /** gPlayerParty: 6 x 100 bytes (in battle the menu shows it in battle order, which is how it sits then). */
    val party: Long,
    /** gPlayerPartyCount (u8). */
    val partyCount: Long,
    /** gPartyMenu: menuType:4 layout:2 at +8, slotId +9, slotId2 +10, action +11. */
    val partyMenu: Long,
    /** sPartyMenuInternal (a pointer): chooseMultiple / lastSelectedSlot / messageId bits at +8, windowId[3] at +12. */
    val partyMenuInternal: Long,
    /** sPartyMenuBoxes (a pointer): 16 bytes a slot, the sprite ids (mon, item, ball, status) at +9..+12. */
    val partyMenuBoxes: Long,
    /** gSprites: 0x44 bytes each. */
    val sprites: Long,
    /** gTasks: 16 x 0x28 bytes, func at +0, isActive at +4. */
    val tasks: Long,
    /** gStringVar4: the party menu's message, expanded, once its window is up. */
    val stringVar4: Long,
    /** The party menu's task funcs (Thumb addresses): choosing a Pokémon, closing (fading out). */
    val chooseMonTask: Long,
    val closeTask: Long,
    /** CB2_InitPartyMenu (the setup, black) and CB2_UpdatePartyMenu (the menu running). */
    val initCb2: Long,
    val updateCb2: Long,

    // ---- ROM ----
    /** gPartyMenuBg_Gfx / _Pal / _Tilemap (LZ77): the background and the slot boxes' tiles, 11 palettes, a 32x32 map. */
    val bgGfx: Long,
    val bgPal: Long,
    val bgTilemap: Long,
    /** gPartyMenuPokeball_Gfx / _Pal (LZ77): the 32x32 Poké Ball (closed, then open). */
    val pokeballGfx: Long,
    val pokeballPal: Long,
    /** gStatusGfx_Icons / gStatusPal_Icons (LZ77): the 32x8 status icons (PSN PAR SLP FRZ BRN PKRS FNT). */
    val statusGfx: Long,
    val statusPal: Long,
    /** sHeldItemGfx / sHeldItemPalette: the 8x8 held item and mail marks. */
    val heldItemGfx: Long,
    val heldItemPal: Long,
    /** sSlotTilemap_Main (10x7), _MainNoHP, _Wide (18x3), _WideNoHP, _WideEmpty: tile numbers into bgGfx. */
    val slotMain: Long,
    val slotMainNoHp: Long,
    val slotWide: Long,
    val slotWideNoHp: Long,
    val slotWideEmpty: Long,
    /** sCancelButton_Tilemap: 7x2 BG entries. */
    val cancelTilemap: Long,
    /** sPartyBoxInfoRects: {blit func, 24 dimension bytes, 4 description bytes} for the left and the right column. */
    val infoRects: Long,
    /** sPartyMenuSpriteCoords: per layout, per slot: icon x y, held item x y, status x y, ball x y. */
    val spriteCoords: Long,
    /** gMonIconTable (pointers), gMonIconPaletteIndices (u8), gMonIconPaletteTable ({data, tag}). */
    val iconTable: Long,
    val iconPaletteIndices: Long,
    val iconPaletteTable: Long,
    /** gSpeciesNames (11 bytes each) and gSpeciesInfo / gBaseStats (28 bytes each, genderRatio at +0x10). */
    val speciesNames: Long,
    val speciesInfo: Long,
    /** Strings: the egg's name, "Lv" (FR / LG gText_Lv, Emerald gText_LevelSymbol), "/", the gender signs, CANCEL. */
    val eggNickname: Long,
    val levelText: Long,
    val slashText: Long,
    val maleText: Long,
    val femaleText: Long,
    val cancelText: Long,
    /** sActionStringTable: the party menu's messages by PARTY_MSG_* id. */
    val actionStrings: Long,
    /**
     * The message box's frame: FR / LG the standard frame (gStdTextWindow_Gfx, palette gTextWindowPalettes[3]);
     * Emerald the player's own frame (Options > FRAME, [userFrame]) with gStandardMenuPalette for the text.
     */
    val stdFrameGfx: Long?,
    val messagePalette: Long,
    val userFrame: Boolean,
    /** The text printer's y in the message window (FR / LG 2, Emerald 1). */
    val messageY: Int,
    /** What ConvertIntToDecimalStringN pads a right-aligned number with: FR / LG a space, Emerald CHAR_SPACER. */
    val numberPad: Int,
    /** The text printer adds the font's letter spacing (Emerald); FR / LG add it to Japanese text only. */
    val letterSpacing: Boolean,
    /** Emerald colours an empty slot's box (PARTY_PAL_NO_MON); FR / LG leave it as drawn. */
    val noMonPalette: Boolean,
    /**
     * gMain.callback2 of the screens before the game proper (the copyright screen at boot or after a soft reset, the
     * title screen, the CONTINUE / NEW GAME menu): the save in RAM is not yet the game being played (FR / LG load it
     * at boot, so its party is there through the intro). Checked in a headless mGBA: boot, intro, title, CONTINUE,
     * the field, a soft reset.
     */
    val preGameCb2s: Set<Long>,
) {
    companion object {
        val FIRERED_11 = PartyRelease(
            party = 0x02024284, partyCount = 0x02024029, partyMenu = 0x0203B0A0, partyMenuInternal = 0x0203B09C, partyMenuBoxes = 0x0203B0B4,
            sprites = 0x0202063C, tasks = 0x03005090, stringVar4 = 0x02021D18,
            chooseMonTask = 0x0811FBA1, closeTask = 0x0811FB2D, initCb2 = 0x0811EC49, updateCb2 = 0x0811EC19,
            bgGfx = 0x08E82700, bgPal = 0x08E829C8, bgTilemap = 0x08E82AB0,
            pokeballGfx = 0x08E82BE8, pokeballPal = 0x08E82E7C, statusGfx = 0x08E82EA0, statusPal = 0x08E830A4,
            heldItemGfx = 0x0845A40C, heldItemPal = 0x0845A44C,
            slotMain = 0x0845A1E0, slotMainNoHp = 0x0845A226, slotWide = 0x0845A26C, slotWideNoHp = 0x0845A2A2,
            slotWideEmpty = 0x0845A2D8, cancelTilemap = 0x0845A040, infoRects = 0x08459F24, spriteCoords = 0x08459F64,
            iconTable = 0x083D3810, iconPaletteIndices = 0x083D3EF0, iconPaletteTable = 0x083D40A8,
            speciesNames = 0x08245F50, speciesInfo = 0x082547F4,
            eggNickname = 0x08415AD2, levelText = 0x08416293, slashText = 0x0841627C, maleText = 0x0841628F,
            femaleText = 0x08416291, cancelText = 0x08416231, actionStrings = 0x0845A348,
            stdFrameGfx = 0x08471AAC, messagePalette = 0x08471E4C + 3 * 32, userFrame = false, messageY = 2,
            numberPad = 0x00, letterSpacing = false, noMonPalette = false,
            preGameCb2s = setOf(0x080EC835L, 0x080EC879L, 0x08078929L, 0x08078BB1L, 0x0800C315L, 0x0800C2E9L),
        )
        val LEAFGREEN_11 = PartyRelease(
            party = 0x02024284, partyCount = 0x02024029, partyMenu = 0x0203B0A0, partyMenuInternal = 0x0203B09C, partyMenuBoxes = 0x0203B0B4,
            sprites = 0x0202063C, tasks = 0x03005090, stringVar4 = 0x02021D18,
            chooseMonTask = 0x0811FB79, closeTask = 0x0811FB05, initCb2 = 0x0811EC21, updateCb2 = 0x0811EBF1,
            bgGfx = 0x08E82780, bgPal = 0x08E82A48, bgTilemap = 0x08E82B30,
            pokeballGfx = 0x08E82C68, pokeballPal = 0x08E82EFC, statusGfx = 0x08E82F20, statusPal = 0x08E83124,
            heldItemGfx = 0x08459E3C, heldItemPal = 0x08459E7C,
            slotMain = 0x08459C10, slotMainNoHp = 0x08459C56, slotWide = 0x08459C9C, slotWideNoHp = 0x08459CD2,
            slotWideEmpty = 0x08459D08, cancelTilemap = 0x08459A70, infoRects = 0x08459954, spriteCoords = 0x08459994,
            iconTable = 0x083D364C, iconPaletteIndices = 0x083D3D2C, iconPaletteTable = 0x083D3EE4,
            speciesNames = 0x08245F2C, speciesInfo = 0x082547D0,
            eggNickname = 0x0841590E, levelText = 0x084160CF, slashText = 0x084160B8, maleText = 0x084160CB,
            femaleText = 0x084160CD, cancelText = 0x0841606D, actionStrings = 0x08459D78,
            stdFrameGfx = 0x08471398, messagePalette = 0x08471738 + 3 * 32, userFrame = false, messageY = 2,
            numberPad = 0x00, letterSpacing = false, noMonPalette = false,
            preGameCb2s = setOf(0x080EC80DL, 0x080EC851L, 0x08078929L, 0x08078BB1L, 0x0800C315L, 0x0800C2E9L),
        )
        val EMERALD = PartyRelease(
            party = 0x020244EC, partyCount = 0x020244E9, partyMenu = 0x0203CEC8, partyMenuInternal = 0x0203CEC4, partyMenuBoxes = 0x0203CEDC,
            sprites = 0x02020630, tasks = 0x03005E00, stringVar4 = 0x02021FC4,
            chooseMonTask = 0x081B1371, closeTask = 0x081B12F9, initCb2 = 0x081B01E1, updateCb2 = 0x081B01B1,
            bgGfx = 0x08D967EC, bgPal = 0x08D96AB4, bgTilemap = 0x08D96BA0,
            pokeballGfx = 0x08D96CD8, pokeballPal = 0x08D96F6C, statusGfx = 0x08D96F90, statusPal = 0x08D97188,
            heldItemGfx = 0x08615E30, heldItemPal = 0x08615E70,
            slotMain = 0x08615988, slotMainNoHp = 0x086159CE, slotWide = 0x08615A14, slotWideNoHp = 0x08615A4A,
            slotWideEmpty = 0x08615A80, cancelTilemap = 0x086157E0, infoRects = 0x086156C4, spriteCoords = 0x08615704,
            iconTable = 0x0857BCA8, iconPaletteIndices = 0x0857C388, iconPaletteTable = 0x0857C540,
            speciesNames = 0x083185C8, speciesInfo = 0x083203CC,
            eggNickname = 0x085E8264, levelText = 0x085E8D4D, slashText = 0x085E8D3E, maleText = 0x085E8D49,
            femaleText = 0x085E8D4B, cancelText = 0x085E8CF0, actionStrings = 0x08615AF4,
            stdFrameGfx = null, messagePalette = 0x0860F074, userFrame = true, messageY = 1,
            numberPad = 0x77, letterSpacing = true, noMonPalette = true,
            preGameCb2s = setOf(0x0816CEADL, 0x0816CF0DL, 0x080AA7A5L, 0x080AAB2DL, 0x0802F6DDL, 0x0802F6B1L),
        )

        /** By the game's name in [com.khumam.gbaduo.gen3.Gen3Game.name]; null: no rebuilt party menu (the mirror). */
        fun of(gameName: String): PartyRelease? = when (gameName) {
            "FireRed 1.1" -> FIRERED_11
            "LeafGreen 1.1" -> LEAFGREEN_11
            "Emerald" -> EMERALD
            else -> null
        }
    }
}
