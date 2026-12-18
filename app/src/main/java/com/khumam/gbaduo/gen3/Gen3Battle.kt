package com.khumam.gbaduo.gen3

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * What the battle needs from the player right now, as the bottom screen draws it. LEVEL_UP: the level-up stat window
 * is up (the message stays above it).
 */
enum class BattleMode { MESSAGE, ACTION, MOVES, LEVEL_UP }

data class BattleMove(
    val name: String,
    /** Type id (0 NORMAL .. 17 DARK). */
    val type: Int,
    val pp: Int,
    val maxPp: Int,
    val power: Int,
    /** Damage multiplier against the foe, times 4 (8 super effective, 2 not very, 0 no effect); -1 for a status move. */
    val effect: Int,
)

/** One frame of the battle for the bottom screen; equal values draw the same picture. */
data class BattleView(
    val mode: BattleMode,
    val message: String,
    val monName: String,
    /** 0 FIGHT, 1 BAG, 2 POKéMON, 3 RUN: the game's own 2x2 order. */
    val actionCursor: Int,
    val moves: List<BattleMove>,
    val moveCursor: Int,
)

/**
 * Reads a battle from the game: [isBattleScene] from live memory on the emu thread (whether the top screen is cut),
 * [read] from a snapshot on the render thread (what the bottom screen draws). Move names and data are read from the
 * ROM once, in [load]. Singles only: the player's first battler and the foe across.
 */
class Gen3Battle private constructor(
    val game: Gen3Game,
    private val moveNames: Array<String>,
    /** The move names as the game encodes them (for drawing them in its own font). */
    private val moveNameBytes: Array<List<Int>>,
    /** Per move id: power | type << 8 | base PP << 16. */
    private val moveData: IntArray,
    /** The battle UI's art from the ROM; null for a release whose art isn't mapped (the live pixels then). */
    val assets: Gen3Assets?,
) {

    /** A builder for the game's battle strip from [assets] (one per render thread: it reuses its buffers). */
    fun newBandBuilder(): BattleBandBuilder? =
        assets?.let { a -> BattleBandBuilder(a, { id -> moveNameBytes.getOrElse(id) { moveNameBytes[0] } }, ::moveType) }

    /** A move's type id (0 NORMAL .. 17 DARK), from the ROM's move data. */
    fun moveType(id: Int): Int = if (id in moveData.indices) (moveData[id] shr 8) and 0xFF else 0

    /**
     * Render thread: the battle's windows in [snapshot] as a [BandState] (everything the bottom screen's picture depends
     * on), or null outside the battle scene or without [Gen3Game.ui].
     */
    fun bandState(snapshot: ByteBuffer): BandState? {
        val ui = game.ui ?: return null
        val s = RamView(snapshot)
        val mode = modeOf(s) ?: return null
        val saveBlock2 = s.u32(ui.saveBlock2Ptr)
        val frameType = (s.u16(saveBlock2 + OPTIONS) shr 3) and 0x1F
        fun string(address: Long, max: Int): List<Int> {
            val out = ArrayList<Int>()
            for (i in 0 until max) {
                val b = s.u8(address + i)
                if (b == 0xFF) break
                out.add(b)
            }
            return out
        }
        return when (mode) {
            BattleMode.ACTION -> BandState(mode, frameType, text = string(game.battleText, MESSAGE_MAX),
                actionCursor = s.u8(game.actionCursor) and 3)
            BattleMode.MOVES -> {
                // ChooseMoveStruct at gBattleBufferA[0][4]: what the game's own move menu shows.
                val info = game.bufferA + 4
                val cursor = s.u8(game.moveCursor) and 3
                val moves = List(4) { s.u16(info + it * 2) }
                val move = moves[cursor]
                BandState(mode, frameType, moves = moves, moveCursor = cursor,
                    pp = s.u8(info + 8 + cursor), maxPp = s.u8(info + 12 + cursor),
                    moveType = moveType(move),
                    pps = List(4) { s.u8(info + 8 + it) }, maxPps = List(4) { s.u8(info + 12 + it) })
            }
            BattleMode.LEVEL_UP -> {
                val (page, stats) = levelUpStats(s)
                val text = string(game.battleText, MESSAGE_MAX)
                BandState(mode, frameType, text = text, levelUpPage = page, levelUpStats = stats)
            }
            BattleMode.MESSAGE -> {
                // The whole message, and how far the game has printed it: its text printer's current character.
                val text = string(game.battleText, MESSAGE_MAX)
                // Done printing, the printer has stepped past the end mark: the whole message.
                val printed = (s.u32(ui.textPrinters) - game.battleText).toInt()
                BandState(mode, frameType, text = text, printed = if (printed in 0..text.size + 1) minOf(printed, text.size) else 0)
            }
        }
    }

    /**
     * The level-up window's page (1: the gains, 2: the new stats) and its six numbers in the window's order (MAX. HP,
     * ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED), as Cmd_drawlvlupbox draws them: the stats before the level from
     * gBattleResources->beforeLvlUp, the new ones from the party Pokémon gBattleStruct->expGetterMonId.
     */
    private fun levelUpStats(s: RamView): Pair<Int, List<Int>> {
        val lu = game.levelUp ?: return 1 to emptyList()
        val page = if (s.u8(lu.battleScripting + LVLBOX_STATE) >= LVLBOX_PAGE_2) 2 else 1
        val getter = s.u8(s.u32(lu.battleStruct) + EXP_GETTER).coerceIn(0, PARTY_SIZE - 1)
        val before = s.u32(s.u32(lu.battleResources) + BEFORE_LVL_UP)
        val mon = lu.party + getter * PARTY_MON_SIZE + PARTY_STATS
        val stats = LEVEL_UP_ORDER.map { stat ->
            val now = s.u16(mon + stat * 2)
            if (page == 2) now else now - s.u16(before + stat * 2)
        }
        return page to stats
    }

    /**
     * Emu thread, live memory: the level-up stat window is coming or up (the battle script from "X grew to LV. n!" to
     * the end of drawlvlupbox), so the top screen holds its picture: the window and its banner never show there.
     * The message prints and waits for A first, so the hold is on well before the window's first frame.
     */
    fun levelUpPopup(read32: (Long) -> Long): Boolean {
        val lu = game.levelUp ?: return false
        if (read32(game.gMain + 4) != game.battleMainCb2) return false
        return read32(lu.scriptInstr) in lu.script..lu.drawBox
    }

    /** Emu thread, live memory: the battle scene is running (not its Bag or party screens). */
    fun isBattleScene(read8: (Long) -> Int, read32: (Long) -> Long): Boolean =
        read8(game.gMain + game.inBattleOffset) and IN_BATTLE != 0 && read32(game.gMain + 4) == game.battleMainCb2

    /** Emu thread, live memory: one loop of [mirror] for the game's full-screen menus (nothing without [Gen3Game.menus]). */
    fun stepMenus(mirror: MenuMirror, read8: (Long) -> Int, read32: (Long) -> Long) {
        val menus = game.menus ?: return
        val screens = menus.screens
        val callback2 = read32(game.gMain + 4)
        val settled = Gen3Menus.fadeSettled(read32(menus.paletteFade + 4))
        val inBattle = read8(game.gMain + game.inBattleOffset) and IN_BATTLE != 0
        val fromBattle = inBattle && screens.battleCommands.isNotEmpty() &&
            read32(game.execFlags) and 1L != 0L && read8(game.bufferA) in screens.battleCommands
        val fromStartMenu = screens.startMenuCallbacks.isNotEmpty() && read32(menus.startMenuCallback) in screens.startMenuCallbacks
        // Only while a fade is under way: either can still be set for a moment once the game is back home.
        val opening = (fromBattle || fromStartMenu) && !settled
        val home = callback2 == game.battleMainCb2 || callback2 == menus.overworldCb2
        val popup = inBattle && levelUpPopup(read32)
        mirror.step(callback2 in screens.callbacks, opening, home, settled, popup, callback2 in menus.scenes)
    }

    /** Render thread: the padding colour's palette RAM index for the mirrored screen in [snapshot], or -1 on another. */
    fun mirrorPadding(snapshot: ByteBuffer): Int =
        game.menus?.screens?.callbacks?.get(RamView(snapshot).u32(game.gMain + 4)) ?: -1

    /**
     * Render thread: the battle in [snapshot] is on its way into or out of the Bag or the party screen (the battle
     * controller on CONTROLLER_OPENBAG or CONTROLLER_CHOOSEPOKEMON while the screen fades): no message prints meanwhile.
     */
    fun inMenuTransition(snapshot: ByteBuffer): Boolean {
        val s = RamView(snapshot)
        if (s.u8(game.gMain + game.inBattleOffset) and IN_BATTLE == 0) return false
        return s.u32(game.execFlags) and 1L != 0L && s.u8(game.bufferA) in MENU_COMMANDS
    }

    /** Render thread: which of its screens the battle in [snapshot] is on, or null outside the battle scene. Cheap. */
    fun mode(snapshot: ByteBuffer): BattleMode? = modeOf(RamView(snapshot))

    private fun modeOf(s: RamView): BattleMode? {
        if (s.u8(game.gMain + game.inBattleOffset) and IN_BATTLE == 0) return null
        if (s.u32(game.gMain + 4) != game.battleMainCb2) return null
        game.levelUp?.let { lu ->
            // drawlvlupbox from drawing page 1 until the window is closed (then the banner slides out).
            if (s.u32(lu.scriptInstr) == lu.drawBox && s.u8(lu.battleScripting + LVLBOX_STATE) in LVLBOX_SHOWN) return BattleMode.LEVEL_UP
        }
        val busy = s.u32(game.execFlags) and 1L != 0L
        return when {
            busy && s.u8(game.bufferA) == CHOOSE_ACTION -> BattleMode.ACTION
            busy && s.u8(game.bufferA) == CHOOSE_MOVE -> BattleMode.MOVES
            else -> BattleMode.MESSAGE
        }
    }

    /** Render thread: the battle in [snapshot] (a Gen3Native slot), or null outside the battle scene. */
    fun read(snapshot: ByteBuffer): BattleView? {
        val s = RamView(snapshot)
        val mode = modeOf(s) ?: return null
        val player = game.battleMons
        val foe = game.battleMons + BATTLE_MON_SIZE
        val foeType1 = s.u8(foe + TYPE1)
        val foeType2 = s.u8(foe + TYPE2)
        val ppBonuses = s.u8(player + PP_BONUSES)
        val moves = (0 until 4).mapNotNull { slot ->
            val id = s.u16(player + MOVES + slot * 2)
            if (id <= 0 || id >= moveNames.size) return@mapNotNull null
            val data = moveData[id]
            val power = data and 0xFF
            val type = (data shr 8) and 0xFF
            val basePp = (data shr 16) and 0xFF
            val bonus = (ppBonuses shr (slot * 2)) and 3
            BattleMove(
                name = moveNames[id],
                type = type,
                pp = s.u8(player + PP + slot),
                maxPp = basePp + basePp * 20 * bonus / 100,
                power = power,
                effect = if (power == 0) -1 else TypeChart.multiplier(type, foeType1, foeType2),
            )
        }
        return BattleView(
            mode = mode,
            message = Gen3Text.decode(MESSAGE_MAX) { s.u8(game.battleText + it) },
            monName = Gen3Text.decode(NAME_MAX) { s.u8(player + NICKNAME + it) },
            actionCursor = s.u8(game.actionCursor) and 3,
            moves = moves,
            moveCursor = s.u8(game.moveCursor) and 3,
        )
    }

    /** Little-endian reads of game addresses from a snapshot slot. */
    private class RamView(buffer: ByteBuffer) {
        private val b = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN)

        private fun offset(address: Long): Int = Snapshot.ramOffset(address)

        fun u8(address: Long): Int = offset(address).let { if (it < 0) 0 else b.get(it).toInt() and 0xFF }
        fun u16(address: Long): Int = offset(address).let { if (it < 0) 0 else b.getShort(it).toInt() and 0xFFFF }
        fun u32(address: Long): Long = offset(address).let { if (it < 0) 0 else b.getInt(it).toLong() and 0xFFFFFFFFL }
    }

    companion object {
        private const val IN_BATTLE = 0x02
        private const val CHOOSE_ACTION = 18
        private const val CHOOSE_MOVE = 20
        private val MENU_COMMANDS = setOf(21, 22) // CONTROLLER_OPENBAG, CONTROLLER_CHOOSEPOKEMON
        private const val BATTLE_MON_SIZE = 0x58
        private const val MOVES = 0x0C
        private const val TYPE1 = 0x21
        private const val TYPE2 = 0x22
        private const val PP = 0x24
        private const val NICKNAME = 0x30
        private const val PP_BONUSES = 0x3B
        private const val NAME_MAX = 10
        private const val MESSAGE_MAX = 300
        private const val MOVE_COUNT = 355
        private const val MOVE_NAME_SIZE = 13
        private const val BATTLE_MOVE_SIZE = 12

        private const val OPTIONS = 0x14 // SaveBlock2: optionsTextSpeed:3, optionsWindowFrameType:5, ...

        // The level-up window (see Gen3LevelUp).
        private const val LVLBOX_STATE = 0x1E // gBattleScripting.drawlvlupboxState
        /** 4 draws page 1, 5 waits for it, 6 waits for A; 7 page 2 drawn, 8 waits for A; 9 and 10 close it. */
        private val LVLBOX_SHOWN = 4..8
        private const val LVLBOX_PAGE_2 = 7
        private const val EXP_GETTER = 0x10 // gBattleStruct->expGetterMonId
        private const val BEFORE_LVL_UP = 0x10 // gBattleResources->beforeLvlUp
        private const val PARTY_SIZE = 6
        private const val PARTY_MON_SIZE = 100
        private const val PARTY_STATS = 0x58
        /** The window's order (HP, ATK, DEF, SP. ATK, SP. DEF, SPEED) in the game's stat order (HP ATK DEF SPEED SPATK SPDEF). */
        private val LEVEL_UP_ORDER = listOf(0, 1, 2, 4, 5, 3)

        /**
         * Emu thread, once the ROM is loaded: the move names and data for [game] from [read8] (bus reads), and the
         * battle UI's art through [rom] (bus address, length) when the release has it mapped.
         */
        fun load(game: Gen3Game, read8: (Long) -> Int, rom: ((Long, Int) -> ByteArray?)? = null): Gen3Battle {
            val raw = Array(MOVE_COUNT) { id ->
                val base = game.moveNames + id.toLong() * MOVE_NAME_SIZE
                (0 until MOVE_NAME_SIZE).map { read8(base + it) }.takeWhile { it != 0xFF }
            }
            val names = Array(MOVE_COUNT) { id -> Gen3Text.decode(raw[id].size) { raw[id][it] } }
            val data = IntArray(MOVE_COUNT) { id ->
                val base = game.battleMoves + id.toLong() * BATTLE_MOVE_SIZE
                read8(base + 1) or (read8(base + 2) shl 8) or (read8(base + 4) shl 16)
            }
            val assets = if (rom != null) game.ui?.let { Gen3Assets.load(it, rom) } else null
            return Gen3Battle(game, names, raw, data, assets)
        }
    }
}

/** The Gen III type chart (the game's own: no Fairy, Steel resists Ghost and Dark). */
object TypeChart {
    val NAMES = arrayOf(
        "NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL", "???",
        "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK",
    )

    private const val SUPER = 2
    private const val NOT_VERY = 1
    private const val IMMUNE = 0

    /** [attacking type] to { defending type to SUPER / NOT_VERY / IMMUNE }; anything missing is neutral. */
    private val CHART: Map<Int, Map<Int, Int>> = mapOf(
        0 to mapOf(5 to NOT_VERY, 8 to NOT_VERY, 7 to IMMUNE),
        1 to mapOf(0 to SUPER, 2 to NOT_VERY, 3 to NOT_VERY, 5 to SUPER, 6 to NOT_VERY, 7 to IMMUNE, 8 to SUPER, 14 to NOT_VERY, 15 to SUPER, 17 to SUPER),
        2 to mapOf(1 to SUPER, 5 to NOT_VERY, 6 to SUPER, 8 to NOT_VERY, 12 to SUPER, 13 to NOT_VERY),
        3 to mapOf(3 to NOT_VERY, 4 to NOT_VERY, 5 to NOT_VERY, 7 to NOT_VERY, 8 to IMMUNE, 12 to SUPER),
        4 to mapOf(2 to IMMUNE, 3 to SUPER, 5 to SUPER, 6 to NOT_VERY, 8 to SUPER, 10 to SUPER, 12 to NOT_VERY, 13 to SUPER),
        5 to mapOf(1 to NOT_VERY, 2 to SUPER, 4 to NOT_VERY, 6 to SUPER, 8 to NOT_VERY, 10 to SUPER, 15 to SUPER),
        6 to mapOf(1 to NOT_VERY, 2 to NOT_VERY, 3 to NOT_VERY, 7 to NOT_VERY, 8 to NOT_VERY, 10 to NOT_VERY, 12 to SUPER, 14 to SUPER, 17 to SUPER),
        7 to mapOf(0 to IMMUNE, 7 to SUPER, 8 to NOT_VERY, 14 to SUPER, 17 to NOT_VERY),
        8 to mapOf(5 to SUPER, 8 to NOT_VERY, 10 to NOT_VERY, 11 to NOT_VERY, 13 to NOT_VERY, 15 to SUPER),
        10 to mapOf(5 to NOT_VERY, 6 to SUPER, 8 to SUPER, 10 to NOT_VERY, 11 to NOT_VERY, 12 to SUPER, 15 to SUPER, 16 to NOT_VERY),
        11 to mapOf(4 to SUPER, 5 to SUPER, 10 to SUPER, 11 to NOT_VERY, 12 to NOT_VERY, 16 to NOT_VERY),
        12 to mapOf(2 to NOT_VERY, 3 to NOT_VERY, 4 to SUPER, 5 to SUPER, 6 to NOT_VERY, 8 to NOT_VERY, 10 to NOT_VERY, 11 to SUPER, 12 to NOT_VERY, 16 to NOT_VERY),
        13 to mapOf(2 to SUPER, 4 to IMMUNE, 11 to SUPER, 12 to NOT_VERY, 13 to NOT_VERY, 16 to NOT_VERY),
        14 to mapOf(1 to SUPER, 3 to SUPER, 8 to NOT_VERY, 14 to NOT_VERY, 17 to IMMUNE),
        15 to mapOf(2 to SUPER, 4 to SUPER, 8 to NOT_VERY, 10 to NOT_VERY, 11 to NOT_VERY, 12 to SUPER, 15 to NOT_VERY, 16 to SUPER),
        16 to mapOf(8 to NOT_VERY, 16 to SUPER),
        17 to mapOf(1 to NOT_VERY, 7 to SUPER, 8 to NOT_VERY, 14 to SUPER, 17 to NOT_VERY),
    )

    private fun factor(attack: Int, defend: Int): Int = when (CHART[attack]?.get(defend)) {
        SUPER -> 4
        NOT_VERY -> 1
        IMMUNE -> 0
        else -> 2
    }

    /** The damage multiplier times 4: 16 double super, 8 super, 4 neutral, 2 not very, 1 quarter, 0 none. */
    fun multiplier(attack: Int, type1: Int, type2: Int): Int {
        val a = factor(attack, type1)
        val b = if (type2 != type1) factor(attack, type2) else 2
        return a * b
    }
}
