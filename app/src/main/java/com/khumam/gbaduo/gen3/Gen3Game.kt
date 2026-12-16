package com.khumam.gbaduo.gen3

/**
 * Where the battle lives in one Gen III ROM release. RAM addresses from the pret decompilations and the GBADuo packs;
 * every value here was checked against the release's own ROM and battle save states in a headless mGBA
 * (gba-duo-research/README.md). A release not listed gets no Gen III frontend (the stock companion then).
 */
data class Gen3Game(
    val name: String,
    /** gMain: callback2 at +4, the inBattle flag (bit 1) at [inBattleOffset]. */
    val gMain: Long,
    val inBattleOffset: Int,
    /** BattleMainCB2: gMain.callback2 while the battle scene runs (not the Bag or party opened from it). */
    val battleMainCb2: Long,
    /** gBattleMons: 0x58 bytes per battler. */
    val battleMons: Long,
    /** gBattleBufferA[0][0]: the command the player's controller is on. */
    val bufferA: Long,
    /** gBattleControllerExecFlags: bit 0 = the player's controller is busy with that command. */
    val execFlags: Long,
    val actionCursor: Long,
    val moveCursor: Long,
    /** gDisplayedStringBattle: the battle message being printed, placeholders already filled in. */
    val battleText: Long,
    /** ROM: gMoveNames (13 bytes each) and gBattleMoves (12 bytes each). */
    val moveNames: Long,
    val battleMoves: Long,
    /** Where the battle's windows sit in the frame's bottom 48 rows (measured from the game's own pixels). */
    val windows: BattleWindows = BattleWindows.FRLG,
    /** The battle UI's art in the ROM, for drawing it from the game's own assets; null: not mapped yet (R/S). */
    val ui: Gen3UiAddresses? = null,
    /** The full-screen menus the bottom screen mirrors (the Bag, the party); null: none. */
    val menus: Gen3Menus? = null,
) {
    companion object {
        /** The release, from the header's game code and version byte; null for one not supported. */
        fun detect(gameCode: String, revision: Int): Gen3Game? = KNOWN["$gameCode/$revision"]

        private fun frlg(name: String, moveNames: Long, battleMoves: Long, ui: Gen3UiAddresses, menus: Gen3Menus) = Gen3Game(
            name, gMain = 0x030030F0, inBattleOffset = 0x439, battleMainCb2 = 0x08011115, battleMons = 0x02023BE4,
            bufferA = 0x02022BC4, execFlags = 0x02023BC8, actionCursor = 0x02023FF8, moveCursor = 0x02023FFC,
            battleText = 0x0202298C, moveNames = moveNames, battleMoves = battleMoves, ui = ui, menus = menus,
        )

        private fun rs(name: String, moveNames: Long, battleMoves: Long) = Gen3Game(
            name, gMain = 0x03001770, inBattleOffset = 0x43D, battleMainCb2 = 0x0800F809, battleMons = 0x02024A80,
            bufferA = 0x02023A60, execFlags = 0x02024A64, actionCursor = 0x02024E60, moveCursor = 0x02024E64,
            battleText = 0x020238CC, moveNames = moveNames, battleMoves = battleMoves, windows = BattleWindows.RS,
        )

        private val KNOWN = mapOf(
            "BPRE/1" to frlg("FireRed 1.1", moveNames = 0x08247104, battleMoves = 0x08250C74, ui = Gen3UiAddresses.FIRERED_11, menus = Gen3Menus.FIRERED_11),
            "BPGE/1" to frlg("LeafGreen 1.1", moveNames = 0x082470E0, battleMoves = 0x08250C50, ui = Gen3UiAddresses.LEAFGREEN_11, menus = Gen3Menus.LEAFGREEN_11),
            "BPEE/0" to Gen3Game(
                "Emerald", gMain = 0x030022C0, inBattleOffset = 0x439, battleMainCb2 = 0x08038421, battleMons = 0x02024084,
                bufferA = 0x02023064, execFlags = 0x02024068, actionCursor = 0x020244AC, moveCursor = 0x020244B0,
                battleText = 0x02022E2C, moveNames = 0x0831977C, battleMoves = 0x0831C898, windows = BattleWindows.EMERALD,
                ui = Gen3UiAddresses.EMERALD,
                menus = Gen3Menus.EMERALD,
            ),
            "AXVE/2" to rs("Ruby 1.2", moveNames = 0x081F8338, battleMoves = 0x081FB144),
            "AXPE/2" to rs("Sapphire 1.2", moveNames = 0x081F82C8, battleMoves = 0x081FB0D4),
        )
    }
}
