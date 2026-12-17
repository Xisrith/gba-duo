package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer

/**
 * The game's fade (gPaletteFade, or palette RAM left black), against harness snapshots of the party menu's way
 * in and out (gba-duo-research partyui/snap.py; GEN3_CAPTURES).
 */
class MenuFadeTest {

    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")

    private fun level(name: String, fade: Long): Int? =
        File(captures, "$name.snap").takeIf { it.isFile }?.let { MenuFade.of(ByteBuffer.wrap(it.readBytes()), fade).level }

    /** gPaletteFade's three words in a snapshot; palette RAM all [color]. */
    private fun snap(selected: Int, word4: Long, word8: Int, color: Int = 0x1234, all: Boolean = false): MenuFade {
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(java.nio.ByteOrder.LITTLE_ENDIAN)
        val at = Snapshot.ramOffset(0x02037AB8L)
        b.putInt(at, selected).putInt(at + 4, word4.toInt()).putInt(at + 8, word8)
        for (i in 0 until Snapshot.PALETTE_SIZE / 2) b.putShort(Snapshot.OFF_PALETTE + i * 2, color.toShort())
        return MenuFade.of(b, 0x02037AB8L, allPalettes = all)
    }

    @Test
    fun fadesAsTheGameRunsThem() {
        assertEquals(MenuFade(8), snap(-1, 0x80000000L or (8L shl 6), 0)) // a normal fade of every palette
        assertEquals(MenuFade.CLEAR, snap(0xFF00, 0x80000000L or (8L shl 6), 0, all = true)) // some palettes: not in a battle
        assertEquals(MenuFade(16), snap(0, 0x80000000L or (16L shl 6), 0)) // its last frames, field cleared
        assertEquals(MenuFade.CLEAR, snap(0, 0xFFFF0000L or (16L shl 6), 0, all = true)) // in a battle: a move's white BG
        assertEquals(MenuFade.CLEAR, snap(0, 0x7FFF0000L or (16L shl 6), 0)) // finished, a white y left behind
        assertEquals(MenuFade(16), snap(0, 0, 0, 0)) // reset, palette RAM black
        // FR's battle end: a fast fade out to black (kind 3), y 29 of 31 left, the colour field stale white.
        assertEquals(MenuFade(1), snap(0, 0xFFFF0000L or (29L shl 6), 0x143))
        assertEquals(MenuFade(15), snap(0, 0xFFFF0000L or (1L shl 6), 0x143))
        assertEquals(MenuFade(15, white = true), snap(0, 0x80000000L or (29L shl 6), 0x100)) // in from white
    }

    @Test
    fun fromTheFadeAndPalette() {
        assertEquals(MenuFade(8), MenuFade.of(0x80008200L) { 1 }) // y 8 toward black, fading
        assertEquals(MenuFade(16), MenuFade.of(0x00008400L) { 1 }) // left black
        assertEquals(MenuFade(4, white = true), MenuFade.of(0xFFFF0100L) { 1 })
        assertEquals(MenuFade.CLEAR, MenuFade.of(0L) { if (it == 7) 0x1234 else 0 })
        assertEquals(MenuFade(16), MenuFade.of(0L) { 0 }) // reset, palette RAM black: a setup
    }

    @Test
    fun partyMenuSnapshots() {
        val fr = 0x02037AB8L
        val em = 0x02037FD4L
        assumeTrue(level("party_firered_b_slot0", fr) != null)
        for (n in listOf("b_slot0", "b_slot3", "b_cancel", "o_slot1")) {
            assertEquals("firered $n", 0, level("party_firered_$n", fr))
            assertEquals("emerald $n", 0, level("party_emerald_$n", em))
        }
        // The setup: palette RAM black while the game's fade is reset.
        assertEquals(16, level("party_firered_b_open02", fr))
        assertEquals(16, level("party_emerald_b_open02", em))
        // Each step of the way in from the battle and out with B, as the game's own frame shows it.
        for (seq in listOf("fin", "fout")) {
            val steps = (0 until 80 step 2).mapNotNull { f -> level("party_firered_%s%02d".format(seq, f), fr)?.let { "$f:$it" } }
            println("$seq $steps")
        }
    }
}
