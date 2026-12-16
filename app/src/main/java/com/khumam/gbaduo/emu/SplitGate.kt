package com.khumam.gbaduo.emu

/**
 * Keeps game.lua's `split()` answer steady: a band is taken after [ON_FRAMES] loops in a row asking for the same one,
 * and dropped (or changed) after [OFF_FRAMES] loops in a row asking for something else, so a single odd frame (a fade,
 * a menu opening for a moment) never flips the screens back and forth. Emu thread only.
 *
 * A band is one Int: [pack]ed y and rows, [NONE] for no band.
 */
class SplitGate {

    /** The band in effect: [NONE] or a [pack]ed one. */
    var band = NONE
        private set

    private var candidate = NONE
    private var streak = 0

    /** One loop's answer: [asked] is [NONE] or a [pack]ed band. */
    fun step(asked: Int) {
        if (asked == band) {
            candidate = band
            streak = 0
            return
        }
        if (asked != candidate) {
            candidate = asked
            streak = 0
        }
        streak++
        val needed = if (band == NONE) ON_FRAMES else OFF_FRAMES
        if (streak >= needed) {
            band = candidate
            streak = 0
        }
    }

    fun reset() {
        band = NONE
        candidate = NONE
        streak = 0
    }

    companion object {
        const val NONE = 0
        const val ON_FRAMES = 2
        const val OFF_FRAMES = 3

        fun pack(y: Int, rows: Int): Int = (y shl 16) or (rows and 0xFFFF)

        fun y(band: Int): Int = band ushr 16

        fun rows(band: Int): Int = band and 0xFFFF
    }
}
