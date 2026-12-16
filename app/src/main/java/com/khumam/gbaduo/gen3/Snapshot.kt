package com.khumam.gbaduo.gen3

/** The snapshot slot layout written by snapshot.c (keep in step with snapshot.h). */
object Snapshot {
    const val OFF_FRAME = 0
    const val OFF_BAND_ROWS = 8
    const val OFF_FLAGS = 12

    /** In the flags: the band is the whole frame (160 rows), a full-screen menu mirrored to the bottom screen. */
    const val FLAG_MIRROR = 1

    /** In the flags: the top screen holds its picture (a menu opening or closing): the bottom keeps what it shows. */
    const val FLAG_HOLD = 2

    const val IWRAM_SIZE = 0x8000
    const val EWRAM_SIZE = 0x40000
    const val BAND_WIDTH = 240
    const val BAND_MAX_ROWS = 160
    const val VRAM_SIZE = 0x18000
    const val PALETTE_SIZE = 0x400
    const val OAM_SIZE = 0x400

    const val OFF_IWRAM = 16
    const val OFF_EWRAM = OFF_IWRAM + IWRAM_SIZE
    const val OFF_BAND = OFF_EWRAM + EWRAM_SIZE
    const val OFF_VRAM = OFF_BAND + BAND_WIDTH * BAND_MAX_ROWS * 4
    const val OFF_PALETTE = OFF_VRAM + VRAM_SIZE
    const val OFF_OAM = OFF_PALETTE + PALETTE_SIZE
    const val BYTES = OFF_OAM + OAM_SIZE

    /** The slot offset of a game RAM address (IWRAM 0x03000000.., EWRAM 0x02000000..), or -1 outside both. */
    fun ramOffset(address: Long): Int = when (address) {
        in 0x03000000L until 0x03000000L + IWRAM_SIZE -> OFF_IWRAM + (address - 0x03000000L).toInt()
        in 0x02000000L until 0x02000000L + EWRAM_SIZE -> OFF_EWRAM + (address - 0x02000000L).toInt()
        else -> -1
    }
}
