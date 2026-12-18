package com.khumam.gbaduo.screens

/** Where a picture goes on a surface, in surface pixels: [left]..[right) x [top]..[bottom). */
data class Placement(val left: Int, val top: Int, val right: Int, val bottom: Int) {
    val width: Int get() = right - left
    val height: Int get() = bottom - top
}

/**
 * Where a bottom-screen picture of a fixed size in GBA pixels goes: at the profile's [ScreenProfile.bottomScale],
 * centred, so it has the top screen's pixel size. A picture laid out for another canvas never goes off the surface:
 * when it doesn't fit at that scale it takes the biggest whole scale that fits, and when it doesn't fit even at 1 it
 * is shrunk to fit (not whole pixels, the one way out left). A smaller one is centred, the rest left to the painter.
 */
object BottomFit {
    fun place(pictureWidth: Int, pictureHeight: Int, surfaceWidth: Int, surfaceHeight: Int, scale: Int): Placement {
        if (pictureWidth <= 0 || pictureHeight <= 0 || surfaceWidth <= 0 || surfaceHeight <= 0) return Placement(0, 0, 0, 0)
        val fits = minOf(surfaceWidth / pictureWidth, surfaceHeight / pictureHeight)
        val (w, h) = if (fits >= 1) {
            val s = scale.coerceIn(1, fits)
            pictureWidth * s to pictureHeight * s
        } else {
            val shrink = minOf(surfaceWidth.toFloat() / pictureWidth, surfaceHeight.toFloat() / pictureHeight)
            minOf(surfaceWidth, Math.round(pictureWidth * shrink)) to minOf(surfaceHeight, Math.round(pictureHeight * shrink))
        }
        val x = (surfaceWidth - w) / 2
        val y = (surfaceHeight - h) / 2
        return Placement(x, y, x + w, y + h)
    }
}
