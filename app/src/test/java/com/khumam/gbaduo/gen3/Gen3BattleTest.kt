package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The Gen III battle reader against a hand-built snapshot and ROM (FireRed 1.1 addresses). */
class Gen3BattleTest {

    private val game = Gen3Game.detect("BPRE", 1)!!

    private fun encode(s: String): ByteArray = s.map { ch ->
        when (ch) {
            ' ' -> 0x00
            in 'A'..'Z' -> 0xBB + (ch - 'A')
            in 'a'..'z' -> 0xD5 + (ch - 'a')
            '?' -> 0xAC
            else -> error("no code for $ch")
        }.toByte()
    }.toByteArray() + 0xFF.toByte()

    // ---- a fake ROM with two moves: 33 TACKLE (normal, 35 PP, power 35) and 55 WATER GUN (water, 25 PP, power 40)
    private val rom = HashMap<Long, Int>().apply {
        fun name(id: Int, s: String) = encode(s).forEachIndexed { i, b -> put(game.moveNames + id * 13L + i, b.toInt() and 0xFF) }
        fun data(id: Int, power: Int, type: Int, pp: Int) {
            val base = game.battleMoves + id * 12L
            put(base + 1, power); put(base + 2, type); put(base + 4, pp)
        }
        name(33, "TACKLE"); data(33, 35, 0, 35)
        name(55, "WATER GUN"); data(55, 40, 11, 25)
    }
    private val battle = Gen3Battle.load(game, read8 = { rom[it] ?: 0xFF })

    // ---- a fake snapshot
    private val snap = ByteBuffer.allocate(16 + 0x8000 + 0x40000).order(ByteOrder.LITTLE_ENDIAN)

    private fun at(address: Long): Int =
        if (address >= 0x03000000) 16 + (address - 0x03000000).toInt() else 16 + 0x8000 + (address - 0x02000000).toInt()

    private fun put8(a: Long, v: Int) { snap.put(at(a), v.toByte()) }
    private fun put16(a: Long, v: Int) { snap.putShort(at(a), v.toShort()) }
    private fun put32(a: Long, v: Long) { snap.putInt(at(a), v.toInt()) }
    private fun putText(a: Long, s: String) = encode(s).forEachIndexed { i, b -> put8(a + i, b.toInt()) }

    private fun inBattle() {
        put8(game.gMain + game.inBattleOffset, 0x02)
        put32(game.gMain + 4, game.battleMainCb2)
        val player = game.battleMons
        put16(player + 0x0C, 33)
        put16(player + 0x0E, 55)
        put8(player + 0x24, 35)
        put8(player + 0x25, 3)
        put8(player + 0x3B, 0b0100) // one PP Up on the second move
        putText(player + 0x30, "SQUIRTLE")
        val foe = game.battleMons + 0x58
        put8(foe + 0x21, 10) // FIRE
        put8(foe + 0x22, 10)
        putText(game.battleText, "What will SQUIRTLE do?")
    }

    @Test
    fun nothingOutsideTheBattleScene() {
        assertNull(battle.read(snap))
        put8(game.gMain + game.inBattleOffset, 0x02) // in battle, but the Bag is open (another callback)
        put32(game.gMain + 4, 0x08123457)
        assertNull(battle.read(snap))
    }

    @Test
    fun theActionMenuWithItsCursor() {
        inBattle()
        put32(game.execFlags, 1)
        put8(game.bufferA, 18)
        put8(game.actionCursor, 3)
        val v = battle.read(snap)!!
        assertEquals(BattleMode.ACTION, v.mode)
        assertEquals(3, v.actionCursor)
        assertEquals("SQUIRTLE", v.monName)
        assertEquals("What will SQUIRTLE do?", v.message)
    }

    @Test
    fun theMoveListWithPpTypesAndEffectiveness() {
        inBattle()
        put32(game.execFlags, 1)
        put8(game.bufferA, 20)
        put8(game.moveCursor, 1)
        val v = battle.read(snap)!!
        assertEquals(BattleMode.MOVES, v.mode)
        assertEquals(1, v.moveCursor)
        assertEquals(2, v.moves.size)
        assertEquals(BattleMove("TACKLE", 0, 35, 35, 35, 4), v.moves[0])
        // 25 base PP with one PP Up is 30; water on fire is super effective (x2 = 8 in quarters)
        assertEquals(BattleMove("WATER GUN", 11, 3, 30, 40, 8), v.moves[1])
    }

    /** Pidgey's level-up: stats before (HP ATK DEF SPEED SPATK SPDEF) 30 17 16 18 15 14, after 33 19 17 20 16 15. */
    private fun levelUp(state: Int) {
        inBattle()
        val lu = game.levelUp!!
        putText(game.battleText, "PIDGEY grew to")
        put32(lu.scriptInstr, lu.drawBox)
        put8(lu.battleScripting + 0x1E, state)
        put32(lu.battleStruct, 0x02010000)
        put8(0x02010000L + 0x10, 2) // the third party Pokémon
        put32(lu.battleResources, 0x02011000)
        put32(0x02011000L + 0x10, 0x02012000)
        listOf(30, 17, 16, 18, 15, 14).forEachIndexed { i, v -> put16(0x02012000L + i * 2, v) }
        listOf(33, 19, 17, 20, 16, 15).forEachIndexed { i, v -> put16(lu.party + 200 + 0x58 + i * 2, v) }
    }

    @Test
    fun theLevelUpWindowsTwoPages() {
        for (state in 4..6) { // drawing page 1, waiting for it, waiting for A
            levelUp(state)
            val s = battle.bandState(snap)!!
            assertEquals(BattleMode.LEVEL_UP, s.mode)
            assertEquals(1, s.levelUpPage)
            // the window's order: MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED
            assertEquals(listOf(3, 2, 1, 1, 1, 2), s.levelUpStats)
            assertEquals(s.text.size, s.printed) // the message stays up whole
        }
        for (state in 7..8) {
            levelUp(state)
            val s = battle.bandState(snap)!!
            assertEquals(2, s.levelUpPage)
            assertEquals(listOf(33, 19, 17, 16, 15, 20), s.levelUpStats)
        }
    }

    @Test
    fun theLevelUpWindowOutsideItsPagesIsAMessage() {
        for (state in listOf(1, 2, 3, 9, 10)) {
            levelUp(state)
            assertEquals(BattleMode.MESSAGE, battle.mode(snap))
        }
        levelUp(8)
        put32(game.levelUp!!.scriptInstr, game.levelUp!!.drawBox + 1)
        assertEquals(BattleMode.MESSAGE, battle.mode(snap))
    }

    @Test
    fun aMessageWhileTheControllerIsBusyElsewhere() {
        inBattle()
        put32(game.execFlags, 0)
        assertEquals(BattleMode.MESSAGE, battle.read(snap)!!.mode)
    }

    @Test
    fun typeChartCombinesBothTypes() {
        assertEquals(16, TypeChart.multiplier(11, 10, 5)) // water on fire/rock: x4
        assertEquals(0, TypeChart.multiplier(0, 7, 7))    // normal on ghost: no effect
        assertEquals(4, TypeChart.multiplier(10, 11, 12)) // fire on water/grass: x1/2 * x2 = neutral
        assertEquals(1, TypeChart.multiplier(10, 10, 11)) // fire on fire/water: x1/4
    }

    @Test
    fun textSkipsControlCodesAndBreaksLines() {
        val bytes = intArrayOf(0xC1, 0xE3, 0xFE, 0xFC, 0x01, 0x02, 0xC1, 0xE3, 0xFF)
        assertEquals("Go\nGo", Gen3Text.decode(bytes.size) { bytes[it] })
    }
}
