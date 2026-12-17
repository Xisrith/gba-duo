package com.khumam.gbaduo.gen3

import android.graphics.Canvas
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * How far the game has faded its screen right now, for the bottom screen's own pictures (the battle UI, the rebuilt
 * party menu and Bag) to fade with the top frame by frame on the way into and out of the full-screen menus: [level]
 * 0 (clear) .. 16 (all the fade colour), toward black or, with [white], toward white.
 *
 * From the game's palette fade (gPaletteFade: the u32 at +4 holds delayCounter in bits 0..5, y — the blend toward its
 * colour — in bits 6..10, targetY in 11..15, the colour (BGR555) in 16..30, active in 31), and, where the game has reset
 * its fade but left the screen black (the setups between screens), from palette RAM being all black. The fade's y runs a
 * frame ahead of the colours on screen; close enough.
 *
 * Shared by the party (gen3/party), the Bag (gen3/bag, which blends its own pixels with [apply]) and Gen3BattleSurface.
 */
data class MenuFade(val level: Int, val white: Boolean = false) {

    /** The fade as a colour to lay over a clear picture (alpha level / 16). */
    val overlay: Int get() = (level * 255 / FULL shl 24) or (if (white) 0xFFFFFF else 0)

    /** Lays the fade over everything on [canvas] (nothing when clear). */
    fun paint(canvas: Canvas) {
        if (level > 0) canvas.drawColor(overlay)
    }

    companion object {
        const val FULL = 16
        private const val FAST_FADE = 1
        val CLEAR = MenuFade(0)

        /** The game's fade in [snapshot] (a Gen3Native slot) for a release whose gPaletteFade is [paletteFade]. */
        fun of(snapshot: ByteBuffer, paletteFade: Long, allPalettes: Boolean = false): MenuFade {
            val at = Snapshot.ramOffset(paletteFade)
            if (at < 0) return CLEAR
            val b = snapshot.duplicate().order(ByteOrder.LITTLE_ENDIAN)
            // selectedPalettes (the u32 at +0): the palettes a running fade blends (a screen's: all, or all of BG; a
            // move's animation in a battle: some, [allPalettes] leaves those out). Once a fade has run its course the
            // field is 0 and y stays as it ended (white after a move's flash, too): then only a black palette RAM says
            // the screen is dark.
            val selected = b.getInt(at)
            val word = b.getInt(at + 4).toLong() and 0xFFFFFFFFL
            val active = word and 0x80000000L != 0L
            // A fast fade (mode 1 in the u32 at +8, bits 8..9; BeginFastPaletteFade) steps every palette's colours
            // toward or from white or black, its kind in bits 0..5 (0 in from white, 1 out to white, 2 in from black,
            // 3 out to black), y counting 31 down to 0 and its colour field unused: on the 0..16 scale, half of y for
            // a fade in, half of 31 - y for a fade out.
            val word8 = b.getInt(at + 8)
            if (active && (word8 shr 8) and 3 == FAST_FADE) {
                val y = (word shr 6) and 0x1F
                val kind = word8 and 0x3F
                val level = ((if (kind == 1 || kind == 3) 31 - y else y) + 1) / 2
                val white = if (kind <= 1) 0x7FFFL else 0L
                return of(0x80000000L or (white shl 16) or (level shl 6)) { 1 }
            }
            val counts = when {
                selected == -1 -> true
                // the fade's last frames (it clears the field a little before it stops); in a battle a move's fade of some
                // palettes ends this way too
                selected == 0 -> active && !allPalettes
                else -> !allPalettes
            }
            val fade4 = if (counts) word else 0L
            return of(fade4) { i -> b.getShort(Snapshot.OFF_PALETTE + i * 2).toInt() and 0x7FFF }
        }

        /** From gPaletteFade's second word [fade] and palette RAM's colours ([palette] of 0..511). */
        fun of(fade: Long, palette: (Int) -> Int): MenuFade {
            val y = amount(fade)
            if (y > 0) return MenuFade(y, white = color(fade) == 0x7FFF)
            for (i in 0 until Snapshot.PALETTE_SIZE / 2) if (palette(i) != 0) return CLEAR
            return MenuFade(FULL)
        }

        /** The fade's amount (0..16) from the u32 at gPaletteFade + 4. */
        fun amount(fade4: Long): Int = ((fade4 shr 6) and 0x1F).toInt().coerceAtMost(FULL)

        /** The fade's colour (BGR555) from the u32 at gPaletteFade + 4. */
        fun color(fade4: Long): Int = ((fade4 shr 16) and 0x7FFF).toInt()

        /**
         * [pixels] (ARGB, each channel a widened 5-bit value as mGBA shows it) faded [amount] / 16 of the way to [color]
         * (BGR555) as the game blends its palettes (BlendPalette: c + (((target - c) * y) >> 4)), into [out].
         */
        fun apply(pixels: IntArray, amount: Int, color: Int, out: IntArray) {
            if (amount <= 0) {
                pixels.copyInto(out)
                return
            }
            val tr = color and 31
            val tg = (color shr 5) and 31
            val tb = (color shr 10) and 31
            fun wide(v: Int) = (v shl 3) or (v shr 2)
            for (i in pixels.indices) {
                val p = pixels[i]
                val r = (p shr 19) and 31
                val g = (p shr 11) and 31
                val b = (p shr 3) and 31
                val nr = r + (((tr - r) * amount) shr 4)
                val ng = g + (((tg - g) * amount) shr 4)
                val nb = b + (((tb - b) * amount) shr 4)
                out[i] = (p and 0xFF000000.toInt()) or (wide(nr) shl 16) or (wide(ng) shl 8) or wide(nb)
            }
        }
    }
}
