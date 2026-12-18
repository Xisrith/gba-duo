package com.khumam.gbaduo.screens

import android.app.ActivityOptions
import android.content.Context
import android.hardware.display.DisplayManager
import android.os.Bundle
import android.util.DisplayMetrics
import android.view.Display

/**
 * Which screen is which: the game always runs on the default display (the top screen); the bottom screen is the first
 * other display Android offers for presentations. One-screen devices have no bottom screen.
 */
object Screens {

    /** `Display.DEFAULT_DISPLAY`: the top screen. */
    const val TOP = Display.DEFAULT_DISPLAY

    /** The bottom screen as Android lists it now, or null when there is none or it is switched off. */
    fun bottom(context: Context): Display? {
        val displays = presentationDisplays(context)
        val id = bottomId(displays.map { it.displayId }, offIds(displays)) ?: return null
        return displays.first { it.displayId == id }
    }

    /** There is a bottom screen but it is switched off (or still on its way on). */
    fun bottomOff(context: Context): Boolean {
        val displays = presentationDisplays(context)
        val ids = displays.map { it.displayId }
        return bottomId(ids) != null && bottomId(ids, offIds(displays)) == null
    }

    private fun presentationDisplays(context: Context): List<Display> = context.getSystemService(DisplayManager::class.java)
        ?.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION).orEmpty().toList()

    private fun offIds(displays: List<Display>) = displays.filter { it.state == Display.STATE_OFF }.map { it.displayId }

    /**
     * [presentationDisplayIds]: `DisplayManager.DISPLAY_CATEGORY_PRESENTATION`, possibly including the top screen;
     * [offIds]: those switched off, which don't count.
     */
    fun bottomId(presentationDisplayIds: List<Int>, offIds: Collection<Int> = emptyList()): Int? =
        presentationDisplayIds.firstOrNull { it != TOP && it !in offIds }

    /**
     * Both screens as they are now: the top one and [bottom] (null: the game has no bottom screen).
     * [bottomScaleOverride] is the user's pixel size for the bottom screen, if any.
     */
    fun profile(context: Context, bottom: Display?, bottomScaleOverride: Int? = null): ScreenProfile {
        val top = context.getSystemService(DisplayManager::class.java).getDisplay(TOP)
        return ScreenProfile(info(top), bottom?.let(::info), bottomScaleOverride)
    }

    /** The display's real size in its current rotation (system bars included) and the OEM's dpi. */
    private fun info(display: Display): ScreenInfo {
        val metrics = DisplayMetrics()
        @Suppress("DEPRECATION") // the replacement (WindowMetrics) has no dpi and needs a window on that display
        display.getRealMetrics(metrics)
        return ScreenInfo(display.displayId, metrics.widthPixels, metrics.heightPixels, metrics.xdpi, metrics.ydpi, display.refreshRate)
    }

    /** Start options that open an activity on the top screen: the player runs there, wherever it was opened from. */
    fun onTop(): Bundle = ActivityOptions.makeBasic().setLaunchDisplayId(TOP).toBundle()
}
