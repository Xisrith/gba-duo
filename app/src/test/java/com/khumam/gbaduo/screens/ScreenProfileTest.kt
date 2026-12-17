package com.khumam.gbaduo.screens

import com.khumam.gbaduo.emu.AspectRatio
import com.khumam.gbaduo.emu.ScreenFit
import com.khumam.gbaduo.emu.ViewportSize
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import kotlin.math.roundToInt

class ScreenProfileTest {

    private fun screen(id: Int, w: Int, h: Int, xdpi: Float, ydpi: Float = xdpi) = ScreenInfo(id, w, h, xdpi, ydpi, 60f)

    // As `adb shell dumpsys display` reports them on the Retroid Pocket Duo Lite (GammaOS Next Lite).
    private val duoTop = screen(0, 1920, 1080, 320.842f, 318.976f)
    private val duoBottom = screen(1, 1280, 960, 318.745f, 320.842f)

    @Test
    fun retroidPocketDuoLite() {
        val p = ScreenProfile(duoTop, duoBottom)
        assertEquals(6.75f, p.topScale, 0f)
        assertEquals(GbaSize(284, 160), p.topCanvas)
        assertEquals(6, p.bottomScale)
        assertEquals(GbaSize(213, 160), p.bottomCanvas)
        // Its dpi says the top is 13% taller (6.79), inside the tolerance: the panels are the same height.
        assertEquals(BottomScaleSource.SAME_HEIGHT, p.bottomScaleSource)
        assertEquals(6.0f, p.bottomScaleExact!!, 1e-4f)
    }

    @Test
    fun retroidPocketDuoLiteWithOverride() {
        val p = ScreenProfile(duoTop, duoBottom, bottomScaleOverride = 7)
        assertEquals(7, p.bottomScale)
        assertEquals(GbaSize(182, 137), p.bottomCanvas)
        assertEquals(BottomScaleSource.OVERRIDE, p.bottomScaleSource)
        assertEquals(6.75f, p.topScale, 0f)
    }

    @Test
    fun dsStyleTwoSameFourThreeScreens() {
        val p = ScreenProfile(screen(0, 640, 480, 200f), screen(1, 640, 480, 200f))
        // 240 wide limits it: 640 / 240.
        assertEquals(640f / 240f, p.topScale, 1e-5f)
        assertEquals(GbaSize(240, 180), p.topCanvas)
        assertEquals(3, p.bottomScale)
        assertEquals(GbaSize(213, 160), p.bottomCanvas)
    }

    @Test
    fun threeTwoTop() {
        val p = ScreenProfile(screen(0, 720, 480, 250f), screen(1, 640, 480, 250f))
        assertEquals(3f, p.topScale, 0f)
        assertEquals(GbaSize(240, 160), p.topCanvas)
        assertEquals(3, p.bottomScale)
        assertEquals(GbaSize(213, 160), p.bottomCanvas)
    }

    @Test
    fun fourThreeTopAtHighResolution() {
        val p = ScreenProfile(screen(0, 1440, 1080, 400f), null)
        assertEquals(6f, p.topScale, 0f)
        assertEquals(GbaSize(240, 180), p.topCanvas)
    }

    @Test
    fun dpiThatClearlyDiffersIsUsed() {
        // A small bottom panel: same pixels as the Duo's, half again as dense, so 6.75 * 1.5 = 10.1.
        val p = ScreenProfile(screen(0, 1920, 1080, 400f), screen(1, 1280, 960, 600f))
        assertEquals(BottomScaleSource.DPI, p.bottomScaleSource)
        assertEquals(10, p.bottomScale)
        assertEquals(GbaSize(128, 96), p.bottomCanvas)
    }

    @Test
    fun badDpiFallsBackToSameHeight() {
        val bad = listOf(
            0f to 0f,
            Float.NaN to Float.NaN,
            Float.POSITIVE_INFINITY to Float.POSITIVE_INFINITY,
            160f to 0f, // y missing
            30f to 30f, // a placeholder, too low
            5000f to 5000f, // too high
            200f to 600f, // x and y disagree: not square pixels, neither is right
        )
        for ((x, y) in bad) {
            for (p in listOf(
                ScreenProfile(screen(0, 1920, 1080, x, y), screen(1, 1280, 960, 600f)),
                ScreenProfile(screen(0, 1920, 1080, 400f), screen(1, 1280, 960, x, y)),
            )) {
                assertEquals("dpi $x x $y", BottomScaleSource.SAME_HEIGHT, p.bottomScaleSource)
                assertEquals("dpi $x x $y", 6, p.bottomScale)
                assertEquals("dpi $x x $y", GbaSize(213, 160), p.bottomCanvas)
            }
        }
    }

    @Test
    fun onlyXdpiBadStillUsesYdpi() {
        val p = ScreenProfile(screen(0, 1920, 1080, 0f, 400f), screen(1, 1280, 960, 0f, 600f))
        assertEquals(BottomScaleSource.DPI, p.bottomScaleSource)
        assertEquals(10, p.bottomScale)
    }

    @Test
    fun overrideOutOfRange() {
        // 0 or less means Auto.
        assertEquals(6, ScreenProfile(duoTop, duoBottom, bottomScaleOverride = 0).bottomScale)
        assertEquals(BottomScaleSource.SAME_HEIGHT, ScreenProfile(duoTop, duoBottom, 0).bottomScaleSource)
        // Larger than the screen: one GBA pixel fills it.
        val huge = ScreenProfile(duoTop, duoBottom, bottomScaleOverride = 5000)
        assertEquals(960, huge.bottomScale)
        assertEquals(GbaSize(1, 1), huge.bottomCanvas)
    }

    @Test
    fun tinyBottomNeverGoesBelowOne() {
        val p = ScreenProfile(duoTop, screen(1, 100, 40, 0f)) // same height: 40 / 160 = 0.25
        assertEquals(1, p.bottomScale)
        assertEquals(GbaSize(100, 40), p.bottomCanvas)
    }

    @Test
    fun noBottomScreen() {
        val p = ScreenProfile(duoTop, null)
        assertEquals(6.75f, p.topScale, 0f)
        assertNull(p.bottomScale)
        assertNull(p.bottomCanvas)
        assertNull(p.bottomScaleSource)
        assertEquals(true, p.describe().endsWith("no bottom"))
    }

    @Test
    fun topScaleAgreesWithScreenFit() {
        for ((w, h) in listOf(1920 to 1080, 640 to 480, 720 to 480, 1440 to 1080, 1280 to 960, 2400 to 1080)) {
            val p = ScreenProfile(screen(0, w, h, 300f), null)
            val fit = ScreenFit.viewport(w, h, 240, 160, AspectRatio.ORIGINAL, integer = false)
            val ours = ViewportSize((240 * p.topScale).roundToInt(), (160 * p.topScale).roundToInt())
            assertEquals("${w}x$h", fit, ours)
        }
    }

    @Test
    fun describeNamesTheNumbers() {
        val line = ScreenProfile(duoTop, duoBottom).describe()
        assertEquals(true, line.contains("scale 6.75 canvas 284x160"))
        assertEquals(true, line.contains("scale 6 (SAME_HEIGHT"))
        assertEquals(true, line.contains("canvas 213x160"))
    }
}
