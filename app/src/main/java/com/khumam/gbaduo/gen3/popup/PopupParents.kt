package com.khumam.gbaduo.gen3.popup

/**
 * The rebuilt screens the popups go over, per release family: which of the game's windows each screen draws itself
 * (pret InitWindows of the Bag and the party menu; checked in a headless mGBA, tools/popups/winlist.py), and which
 * print into one of its boxes.
 */
object PopupParents {

    /**
     * FR / LG Bag (sDefaultBagWindowsStd): the list, the description (hidden while a popup is up), the pocket name. Its
     * popups have windows of their own, messages too; the quantity's arrows are sprites that go with it.
     */
    val FRLG_BAG = PopupParent(
        own = listOf(WindowKey(0, 11, 1, 18, 12), WindowKey(0, 5, 14, 25, 6), WindowKey(0, 1, 1, 9, 2)),
        messages = mapOf(WindowKey(0, 2, 15, 26, 4) to MessageBox(side = 2)),
        carrySprites = true,
    )

    /**
     * Emerald Bag (sDefaultBagWindows): the list, the pocket name. The description window takes the Bag's messages
     * ("X is selected.", "Toss out how many…"), printed into the rebuilt description box (its text at the box's 3, 3 as
     * the rebuilt description's: the window prints at 3, 1). A TM's item menu shows TYPE / POWER / ACCURACY / PP (the
     * WIN_TMHM_INFO_ICONS and WIN_TMHM_INFO pair, 48 rows: more than the description box holds) in place of the
     * description: a box of its own where the game has it, over the icon box.
     */
    val EMERALD_BAG = PopupParent(
        own = listOf(WindowKey(0, 14, 2, 15, 16), WindowKey(0, 4, 1, 8, 2)),
        slots = mapOf(WindowKey(0, 0, 13, 14, 6) to Slot(x = 0, y = 122, room = 205, lines = 2, reflow = true)),
        panels = listOf(Panel(listOf(WindowKey(0, 1, 13, 5, 6), WindowKey(0, 7, 13, 4, 6)), x = 8, y = 104)),
        messages = mapOf(WindowKey(1, 2, 15, 27, 4) to MessageBox(side = 2)),
    )

    /**
     * The party menu, single layout (both families): the six slots, CANCEL; the one-line prompt (its width by the
     * message) prints into the rebuilt prompt box (17 tiles at 1, 17: inside 8..144).
     */
    val PARTY = PopupParent(
        own = listOf(WindowKey(0, 1, 3, 10, 7), WindowKey(0, 12, -1, 18, 3), WindowKey(0, 24, 17, 6, 2)),
        slots = mapOf(WindowKey(2, 1, 17, -1, 2) to Slot(x = 8, y = 136, room = 136, lines = 1)),
        messages = mapOf(WindowKey(2, 1, 15, 28, 4) to MessageBox(side = 1)),
    )
}
