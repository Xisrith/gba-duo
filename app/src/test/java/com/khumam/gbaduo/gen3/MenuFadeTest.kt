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
