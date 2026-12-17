package com.khumam.gbaduo.gen3

/**
 * The game's palette fade (gPaletteFade), for pictures rebuilt from the game's art to fade with the game (BAG; the
 * PARTY agent may add its own: reconcile at merge). Pure logic.
 *
 * The u32 at gPaletteFade + 4: delayCounter in bits 0..5, y (0 clear .. 16 the fade's colour) in bits 6..10, targetY
 * in 11..15, blendColor (BGR555) in 16..30, active in 31. BlendPalette makes each 5-bit channel
 * c + (((target - c) * y) >> 4).
 */
object MenuFade {

    /** The fade's amount (0..16) from the u32 at gPaletteFade + 4. */
    fun amount(fade4: Long): Int = ((fade4 shr 6) and 0x1F).toInt().coerceAtMost(16)

    /** The fade's colour (BGR555) from the u32 at gPaletteFade + 4. */
    fun color(fade4: Long): Int = ((fade4 shr 16) and 0x7FFF).toInt()

    /**
     * [pixels] (ARGB, each channel a widened 5-bit value as mGBA shows it) faded [amount] / 16 of the way to [color]
     * (BGR555) as the game blends its palettes, into [out].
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
