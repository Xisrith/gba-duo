package com.khumam.gbaduo.gen3

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test

/**
 * The fade as pixels (docs/rewrite-spec.md 8.1: the other tests check it as a level only). [MenuFade.apply] is the
 * Bag's fade, the game's own palette blend on a built picture: checked here on every colour the game can show, at every
 * amount. The battle picture, the party menu and the black screen fade by [MenuFade.paint] instead, an Android drawing
 * call (Canvas.drawColor of [MenuFade.overlay]) no JVM test can run: only the colour it lays over the picture is
 * checked here. With GEN3_REFERENCE set, the inputs and every faded picture are written for the C translation
 * ([Reference]).
 */
class MenuFadePixelTest {

    private fun wide(v: Int) = (v shl 3) or (v shr 2)

    /** A BGR555 colour as mGBA shows it: each 5-bit channel widened to 8 bits, opaque. */
    private fun shown(c: Int): Int = (0xFF shl 24) or (wide(c and 31) shl 16) or (wide((c shr 5) and 31) shl 8) or wide((c shr 10) and 31)

    /** Every colour the game can show, 256 x 128: pixel i is the BGR555 colour i. */
    private val colours = IntArray(COLOURS_W * COLOURS_H) { shown(it) }

    /**
     * Pixels no game picture has, 64 x 64: any alpha, channels that are not widened 5-bit values (a fixed sequence:
     * x = x * 1664525 + 1013904223 from 0x2026, one value a pixel).
     */
    private val odd = IntArray(ODD_W * ODD_H).also { out ->
        var x = 0x2026
        for (i in out.indices) {
            x = x * 1664525 + 1013904223
            out[i] = x
        }
    }

    private fun channels(p: Int) = intArrayOf((p shr 16) and 255, (p shr 8) and 255, p and 255)

    /** assertTrue with a message built only when it is needed (millions of pixels are checked). */
    private inline fun must(ok: Boolean, what: () -> String) {
        if (!ok) fail(what())
    }

    private val targets = listOf("black" to 0, "white" to 0x7FFF, "colour_1234" to 0x1234)

    @Test
    fun everyColourFadesAsTheGameBlendsIt() {
        Reference.picture("MenuFadePixelTest/everyColourFadesAsTheGameBlendsIt/any/input", colours, COLOURS_W, COLOURS_H)
        for ((name, target) in targets) {
            val end = channels(shown(target))
            var before = colours
            for (amount in 0..MenuFade.FULL) {
                val out = IntArray(colours.size)
                MenuFade.apply(colours, amount, target, out)
                Reference.picture("MenuFadePixelTest/everyColourFadesAsTheGameBlendsIt/any/to_${name}_amount_%02d".format(amount), out, COLOURS_W, COLOURS_H)
                for (i in out.indices) {
                    must(out[i] ushr 24 == 0xFF) { "to $name, amount $amount, colour $i: alpha kept" }
                    val from = channels(colours[i])
                    val was = channels(before[i])
                    val now = channels(out[i])
                    for (k in 0 until 3) {
                        // a colour the game can show, between where it started and the fade's colour, no further from
                        // the fade's colour than one step earlier
                        must(now[k] == wide(now[k] shr 3)) { "to $name, amount $amount, colour $i: a 5-bit channel" }
                        must(now[k] in minOf(from[k], end[k])..maxOf(from[k], end[k])) { "to $name, amount $amount, colour $i: between" }
                        must(kotlin.math.abs(now[k] - end[k]) <= kotlin.math.abs(was[k] - end[k])) { "to $name, amount $amount, colour $i: nearer" }
                    }
                }
                if (amount == 0) assertArrayEquals("to $name: amount 0 is the picture", colours, out)
                if (amount == MenuFade.FULL) assertTrue("to $name: amount 16 is the colour", out.all { it == shown(target) })
                before = out
            }
        }
        // white, half way to black: 31 + ((0 - 31) * 8 >> 4) = 15 on each channel
        val half = IntArray(colours.size)
        MenuFade.apply(colours, 8, 0, half)
        assertEquals(0xFF7B7B7B.toInt(), half[0x7FFF])
    }

    @Test
    fun otherPixelsKeepTheirAlphaAndLandOnGameColours() {
        Reference.picture("MenuFadePixelTest/otherPixelsKeepTheirAlphaAndLandOnGameColours/any/input", odd, ODD_W, ODD_H)
        for ((name, target) in targets) for (amount in listOf(-1, 0, 1, 8, 15, 16)) {
            val out = IntArray(odd.size)
            MenuFade.apply(odd, amount, target, out)
            val case = if (amount < 0) "amount_minus1" else "amount_%02d".format(amount)
            Reference.picture("MenuFadePixelTest/otherPixelsKeepTheirAlphaAndLandOnGameColours/any/to_${name}_$case", out, ODD_W, ODD_H)
            if (amount <= 0) {
                assertArrayEquals("to $name, amount $amount: the picture as it is", odd, out)
                continue
            }
            for (i in out.indices) {
                must(out[i] ushr 24 == odd[i] ushr 24) { "to $name, amount $amount, pixel $i: alpha kept" }
                for (c in channels(out[i])) must(c == wide(c shr 3)) { "to $name, amount $amount, pixel $i: a 5-bit channel" }
            }
        }
    }

    @Test
    fun theOverlayIsBlackOrWhiteAtTheLevelsAlpha() {
        val lines = StringBuilder()
        for (white in listOf(false, true)) {
            var before = -1
            for (level in 0..MenuFade.FULL) {
                val overlay = MenuFade(level, white).overlay
                lines.append("$level ${if (white) 1 else 0} %08X\n".format(overlay))
                assertEquals(if (white) 0xFFFFFF else 0, overlay and 0xFFFFFF)
                val alpha = overlay ushr 24
                assertTrue("level $level: more than level ${level - 1}", alpha > before)
                before = alpha
            }
            assertEquals(0, MenuFade(0, white).overlay ushr 24)
            assertEquals(255, MenuFade(MenuFade.FULL, white).overlay ushr 24)
        }
        // "<level> <white> <overlay, ARGB hex>": the colour MenuFade.paint gives Canvas.drawColor
        Reference.text("MenuFadePixelTest/theOverlayIsBlackOrWhiteAtTheLevelsAlpha/any/overlays", lines.toString())
    }

    private companion object {
        const val COLOURS_W = 256
        const val COLOURS_H = 128
        const val ODD_W = 64
        const val ODD_H = 64
    }
}
