package com.khumam.gbaduo.gen3

import android.graphics.Canvas
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * How far the game has faded its screen right now, for the bottom screen's own pictures (the battle UI, the rebuilt
 * party menu and Bag) to fade with the top frame by frame on the way into and out of the full-screen menus: [level]
 * 0 (clear) .. 16 (all the fade colour), toward black or, with [white], toward white.
 *
 * From the game's palette fade (gPaletteFade: y, the blend toward its colour, in bits 6..10 of its second word, the
 * colour in bits 16..30), and, where the game has reset its fade but left the screen black (the setups between
 * screens), from palette RAM being all black. The fade's y runs a frame ahead of the colours on screen; close enough.
 *
 * Shared by the party (gen3/party) and Bag (gen3/bag) screens and Gen3BattleSurface; keep it small.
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
        val CLEAR = MenuFade(0)

        /** The game's fade in [snapshot] (a Gen3Native slot) for a release whose gPaletteFade is [paletteFade]. */
        fun of(snapshot: ByteBuffer, paletteFade: Long): MenuFade {
            val at = Snapshot.ramOffset(paletteFade + 4)
            if (at < 0) return CLEAR
            val b = snapshot.duplicate().order(ByteOrder.LITTLE_ENDIAN)
            return of(b.getInt(at).toLong() and 0xFFFFFFFFL) { i -> b.getShort(Snapshot.OFF_PALETTE + i * 2).toInt() and 0x7FFF }
        }

        /** From gPaletteFade's second word [fade] and palette RAM's colours ([color] of 0..511). */
        fun of(fade: Long, color: (Int) -> Int): MenuFade {
            val y = ((fade shr 6) and 0x1F).toInt()
            if (y > 0) return MenuFade(y.coerceAtMost(FULL), white = (fade shr 16) and 0x7FFF == 0x7FFFL)
            for (i in 0 until Snapshot.PALETTE_SIZE / 2) if (color(i) != 0) return CLEAR
            return MenuFade(FULL)
        }
    }
}
