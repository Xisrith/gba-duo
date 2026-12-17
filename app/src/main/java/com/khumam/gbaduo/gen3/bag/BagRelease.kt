package com.khumam.gbaduo.gen3.bag

/**
 * Where the Bag lives in one ROM release: its state in RAM and its art in the ROM. From the pret symbol files of the
 * exact releases (pokefirered_rev1, pokeleafgreen_rev1, pokeemerald), each checked in a headless mGBA against the
 * game's own Bag screen (gba-duo-research/tools/bagui: the RAM while the Bag is open, its frames).
 */
class BagRelease(
    val kind: Kind,
    /** CB2_BagMenuRun (| 1): gMain.callback2 while the Bag screen runs (from a battle or the start menu). */
    val bagRun: Long,
    /** gTasks: 16 tasks of 0x28 bytes (func at +0, isActive at +4, data[16] at +8). */
    val tasks: Long,
    /**
     * FR / LG gBagMenuState (pocket u16 at +6, itemsAbove[3] = the cursor's row at +8, cursorPos[3] = the scroll at
     * +0xE); Emerald gBagPosition (location at +4, pocket at +5, cursorPosition[5] at +8, scrollPosition[5] at +0x12).
     * FR / LG: location at +4 too.
     */
    val state: Long,
    /** gBagPockets: {ItemSlot *itemSlots; u8 capacity} per pocket, the game's pocket order. */
    val pockets: Long,
    /** gSaveBlock1Ptr (registeredItem at [registeredOffset]) and gSaveBlock2Ptr (playerGender at +8, the key at [keyOffset]). */
    val saveBlock1Ptr: Long,
    val saveBlock2Ptr: Long,
    val registeredOffset: Int,
    val keyOffset: Int,
    /** Task_BagMenu_HandleInput (| 1): the item list taking the player's buttons. */
    val listTask: Long,
    /** FR / LG Task_AnimateSwitchPockets, Emerald Task_SwitchBagPocket (| 1): a pocket switch under way (direction in data[11]). */
    val switchTask: Long,
    /** The tasks that fade the Bag out once closed (| 1): whatever shows stays meanwhile. */
    val exitTasks: Set<Long>,
    /** gItems (0x2C bytes each: name[14], description pointer at +0x14, importance at +0x18). */
    val items: Long,
    /** The item icon table: {tiles, palette} pointers per item, the last entry the return arrow (CANCEL / CLOSE BAG). */
    val iconTable: Long,
    val iconCount: Int,
    /** The Bag's background: tiles, tilemap, palettes (LZ77), and the female player's palettes. */
    val bgTiles: Long,
    val bgMap: Long,
    val bgPalette: Long,
    val bgPaletteFemale: Long,
    /** The bag's sprite sheet (64x64 frames, LZ77) for each player, and its palette (LZ77). */
    val bagMale: Long,
    val bagFemale: Long,
    val bagPalette: Long,
    /** FR / LG sBagWindowPalF: BG palette 15, the windows' text colours (raw); 0 in Emerald (palette 1 of the background). */
    val windowPalette: Long,
    /** The red scroll / pocket arrows: a 16x16 sprite sheet (LZ77, left then up) and its palette (raw). */
    val arrowTiles: Long,
    val arrowPalette: Long,
    /** The pocket names (a pointer per pocket). */
    val pocketNames: Long,
    val pocketCount: Int,
    /** The list's last row (FR / LG "CANCEL", Emerald "CLOSE BAG") and its description (FR / LG "CLOSE BAG"). */
    val cancelLabel: Long,
    val cancelDescription: Long,
    /** "×{STR_VAR_1}" for the quantities, and the list cursor "▶". */
    val times: Long,
    val selector: Long,
    /** The SELECT button picture shown on the registered key item (24x16, 4bpp tiles, window palette). */
    val selectIcon: Long,
    /**
     * gSprites (0x44 bytes each: animNum at +0x2A, data[0] at +0x2E) and where the bag sprite's id is: FR / LG
     * sItemMenuIconSpriteIds[0]; Emerald gBagMenu->spriteIds[0] ([bagMenuPtr] points to gBagMenu, ids at +0x804).
     * During a pocket switch the bag sprite already shows the pocket it goes to (FR / LG its animNum, Emerald its
     * data[0] - 1), while the game moves its own pocket index some frames later.
     */
    val sprites: Long,
    val bagSpriteId: Long = 0,
    val bagMenuPtr: Long = 0,
    // Emerald only.
    /** gText_ReturnToVar1 and gBagMenu_ReturnToStrings: CLOSE BAG's description by where the Bag was opened. */
    val returnTo: Long = 0,
    val returnToPlaces: Long = 0,
    /** sTMHMMoves (u16 per TM / HM), gMoveNames (13 bytes each), the "No.xx" formats, the HM icon (16x16 4bpp). */
    val tmhmMoves: Long = 0,
    val moveNames: Long = 0,
    val tmFormat: Long = 0,
    val hmFormat: Long = 0,
    val hmIcon: Long = 0,
    /** The Poké Ball by the pocket name (16x16 4bpp, raw) and its palette. */
    val ballTiles: Long = 0,
    val ballPalette: Long = 0,
) {
    enum class Kind { FRLG, EMERALD }

    companion object {
        private fun frlg(
            bagRun: Long, listTask: Long, switchTask: Long, exits: Set<Long>, items: Long, icons: Long, bgTiles: Long, bgMap: Long,
            bgPal: Long, bgFemale: Long, bagMale: Long, bagFemale: Long, bagPal: Long, windowPal: Long, arrowTiles: Long,
            arrowPal: Long, pocketNames: Long, cancel: Long, closeBag: Long, times: Long, selector: Long, select: Long,
        ) = BagRelease(
            Kind.FRLG, bagRun = bagRun, tasks = 0x03005090, state = 0x0203ACFC, pockets = 0x0203988C,
            saveBlock1Ptr = 0x03005008, saveBlock2Ptr = 0x0300500C, registeredOffset = 0x296, keyOffset = 0xF20,
            listTask = listTask, switchTask = switchTask, exitTasks = exits, items = items, iconTable = icons, iconCount = 376,
            bgTiles = bgTiles, bgMap = bgMap, bgPalette = bgPal, bgPaletteFemale = bgFemale,
            bagMale = bagMale, bagFemale = bagFemale, bagPalette = bagPal, windowPalette = windowPal,
            arrowTiles = arrowTiles, arrowPalette = arrowPal, pocketNames = pocketNames, pocketCount = 3,
            cancelLabel = cancel, cancelDescription = closeBag, times = times, selector = selector, selectIcon = select,
            sprites = 0x0202063C, bagSpriteId = 0x02039878,
        )

        val FIRERED_11 = frlg(
            bagRun = 0x08107F59, listTask = 0x08108F85, switchTask = 0x08109311, exits = setOf(0x08108BC9L, 0x08108C05L),
            items = 0x083DB098, icons = 0x083D4304, bgTiles = 0x08E830CC, bgMap = 0x08E832C0, bgPal = 0x08E835B4,
            bgFemale = 0x08E83604, bagMale = 0x08E8362C, bagFemale = 0x08E83DBC, bagPal = 0x08E84560,
            windowPal = 0x084530F8, arrowTiles = 0x08463388, arrowPal = 0x08463368, pocketNames = 0x08452D5C,
            cancel = 0x08416231, closeBag = 0x08416365, times = 0x08416329, selector = 0x084162AB, select = 0x08452FDC,
        )

        val LEAFGREEN_11 = frlg(
            bagRun = 0x08107F31, listTask = 0x08108F5D, switchTask = 0x081092E9, exits = setOf(0x08108BA1L, 0x08108BDDL),
            items = 0x083DAED4, icons = 0x083D4140, bgTiles = 0x08E8314C, bgMap = 0x08E83340, bgPal = 0x08E83634,
            bgFemale = 0x08E83684, bagMale = 0x08E836AC, bagFemale = 0x08E83E3C, bagPal = 0x08E845E0,
            windowPal = 0x08452B28, arrowTiles = 0x08462DB8, arrowPal = 0x08462D98, pocketNames = 0x0845278C,
            cancel = 0x0841606D, closeBag = 0x084161A1, times = 0x08416165, selector = 0x084160E7, select = 0x08452A0C,
        )

        val EMERALD = BagRelease(
            Kind.EMERALD, bagRun = 0x081AAD5D, tasks = 0x03005E00, state = 0x0203CE58, pockets = 0x02039DD8,
            saveBlock1Ptr = 0x03005D8C, saveBlock2Ptr = 0x03005D90, registeredOffset = 0x496, keyOffset = 0xAC,
            listTask = 0x081ABD29, switchTask = 0x081AC10D, exitTasks = setOf(0x081AB8F9L, 0x081AB931L),
            items = 0x085839A0, iconTable = 0x08614410, iconCount = 378,
            bgTiles = 0x08D9A620, bgMap = 0x08D9A88C, bgPalette = 0x08D9A588, bgPaletteFemale = 0x08D9A5D4,
            bagMale = 0x08D98E84, bagFemale = 0x08D99A00, bagPalette = 0x08D9A560, windowPalette = 0,
            arrowTiles = 0x086142C8, arrowPalette = 0x086142A8, pocketNames = 0x085E91FC, pocketCount = 5,
            cancelLabel = 0x085E8DB4, cancelDescription = 0, times = 0x085E8DA0, selector = 0x085E8D60,
            selectIcon = 0x086140A4, sprites = 0x02020630, bagMenuPtr = 0x0203CE54, returnTo = 0x085E91C0, returnToPlaces = 0x085E9180,
            tmhmMoves = 0x08616040, moveNames = 0x0831977C, tmFormat = 0x085E9210, hmFormat = 0x085E921A,
            hmIcon = 0x08DC6378, ballTiles = 0x0857F584, ballPalette = 0x0857F564,
        )

        /** The Bag of a release by its name in [com.khumam.gbaduo.gen3.Gen3Game]; null: not rebuilt (the mirror then). */
        fun of(gameName: String): BagRelease? = when (gameName) {
            "FireRed 1.1" -> FIRERED_11
            "LeafGreen 1.1" -> LEAFGREEN_11
            "Emerald" -> EMERALD
            else -> null
        }
    }
}
