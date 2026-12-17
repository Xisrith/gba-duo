package com.khumam.gbaduo.screens

import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.roundToInt

/** One display as Android reports it: real pixels, the OEM's dots per inch, refresh rate. */
data class ScreenInfo(
    val displayId: Int,
    val widthPx: Int,
    val heightPx: Int,
    val xdpi: Float,
    val ydpi: Float,
    val refreshHz: Float,
)

/** A size counted in GBA pixels. */
data class GbaSize(val width: Int, val height: Int)

/** Where [ScreenProfile.bottomScale] came from, for the log line. */
enum class BottomScaleSource {
    /** The user's pixel size setting. */
    OVERRIDE,

    /** Both screens' dpi, which say the screens differ in height by more than [ScreenProfile.SAME_HEIGHT_TOLERANCE]. */
    DPI,

    /** Both screens taken as the same physical height: a dpi is missing or wrong, or the two dpi values nearly agree. */
    SAME_HEIGHT,
}

/**
 * Sizes of the two screens, in GBA pixels, so that one GBA pixel has the same physical size on both.
 *
 * The top shows the game at its normal size: 240x160 as big as it fits, any fraction ([topScale], 6.75 on the
 * Retroid Pocket Duo Lite). The bottom draws whole-number pixels only, so [bottomScale] is the whole number whose
 * physical size is closest to the top's (6 there), and [bottomCanvas] is what fits the bottom at it (213x160).
 *
 * The physical sizes come from the OEM's xdpi/ydpi, which are often off. On the Duo Lite (GammaOS) both screens report
 * about 320 dpi, which makes the top 86 mm tall and the bottom 76 mm, while the panels are the same height. So the dpi
 * is used only when it is a plausible number and says the heights differ by more than [SAME_HEIGHT_TOLERANCE];
 * otherwise the screens are taken as the same height ([BottomScaleSource.SAME_HEIGHT]). [bottomScaleOverride] (the
 * user's setting) beats both.
 */
data class ScreenProfile(
    val top: ScreenInfo,
    val bottom: ScreenInfo?,
    val bottomScaleOverride: Int? = null,
) {
    /** Top pixels per GBA pixel: 240x160 fit inside the top screen, the same box as `ScreenFit` ORIGINAL. */
    val topScale: Float = minOf(top.widthPx / GBA_WIDTH.toFloat(), top.heightPx / GBA_HEIGHT.toFloat())

    /**
     * The top screen in GBA pixels at [topScale]: the picture an extended battle scene fills. Never smaller than
     * 240x160. 16:9 gives 284x160, 4:3 gives 240x180, 3:2 gives 240x160.
     */
    val topCanvas: GbaSize = GbaSize(
        maxOf(GBA_WIDTH, wholeGbaPixels(top.widthPx, topScale)),
        maxOf(GBA_HEIGHT, wholeGbaPixels(top.heightPx, topScale)),
    )

    /** Bottom pixels per GBA pixel before rounding, from the dpi or the same-height rule. Null without a bottom. */
    val bottomScaleExact: Float?

    val bottomScaleSource: BottomScaleSource?

    /** Whole bottom pixels per GBA pixel, at least 1. Null without a bottom screen. */
    val bottomScale: Int?

    /** The bottom screen in whole GBA pixels at [bottomScale]; the leftover bottom pixels are the margin. */
    val bottomCanvas: GbaSize?

    init {
        if (bottom == null) {
            bottomScaleExact = null
            bottomScaleSource = null
            bottomScale = null
            bottomCanvas = null
        } else {
            val sameHeight = topScale * bottom.heightPx / top.heightPx
            val topDpi = dpi(top)
            val bottomDpi = dpi(bottom)
            val byDpi = if (topDpi != null && bottomDpi != null) topScale * bottomDpi / topDpi else null
            val dpiDiffers = byDpi != null && abs(byDpi / sameHeight - 1f) > SAME_HEIGHT_TOLERANCE
            bottomScaleExact = if (dpiDiffers) byDpi else sameHeight
            val largest = minOf(bottom.widthPx, bottom.heightPx)
            val override = bottomScaleOverride?.takeIf { it >= 1 }
            bottomScaleSource = when {
                override != null -> BottomScaleSource.OVERRIDE
                dpiDiffers -> BottomScaleSource.DPI
                else -> BottomScaleSource.SAME_HEIGHT
            }
            val scale = (override ?: bottomScaleExact!!.roundToInt()).coerceIn(1, maxOf(1, largest))
            bottomScale = scale
            bottomCanvas = GbaSize(bottom.widthPx / scale, bottom.heightPx / scale)
        }
    }

    /** One line for the log. */
    fun describe(): String = buildString {
        append("top ${top.widthPx}x${top.heightPx} (${top.xdpi}x${top.ydpi} dpi) scale $topScale canvas ")
        append("${topCanvas.width}x${topCanvas.height}")
        if (bottom == null) {
            append(", no bottom")
        } else {
            append("; bottom ${bottom.widthPx}x${bottom.heightPx} (${bottom.xdpi}x${bottom.ydpi} dpi) scale ")
            append("$bottomScale ($bottomScaleSource, exact $bottomScaleExact) canvas ")
            append("${bottomCanvas!!.width}x${bottomCanvas.height}")
        }
    }

    companion object {
        const val GBA_WIDTH = 240
        const val GBA_HEIGHT = 160

        /**
         * How far the dpi may put the two screens' heights apart and still be read as "the same height". OEM dpi on a
         * dual-screen handheld is off by this much (the Duo Lite reports 13%); a real difference is bigger.
         */
        const val SAME_HEIGHT_TOLERANCE = 0.15f

        /** Outside this a reported dpi is a placeholder, not a measurement. */
        private const val MIN_DPI = 72f
        private const val MAX_DPI = 1200f

        /** Pixels are square, so x and y dpi that disagree by more than this mean neither is right. */
        private const val MAX_XY_DPI_GAP = 0.1f

        /** The screen's dpi for heights, or null when the reported values can't be trusted. */
        private fun dpi(screen: ScreenInfo): Float? {
            val x = screen.xdpi
            val y = screen.ydpi
            if (!plausible(y)) return null
            if (plausible(x) && abs(x / y - 1f) > MAX_XY_DPI_GAP) return null
            return y
        }

        private fun plausible(dpi: Float) = dpi.isFinite() && dpi in MIN_DPI..MAX_DPI

        /** Whole GBA pixels in [px] screen pixels; the small epsilon keeps 1080 / 6.75 at 160, not 159. */
        private fun wholeGbaPixels(px: Int, scale: Float) = floor(px / scale + 1e-3f).toInt()
    }
}
