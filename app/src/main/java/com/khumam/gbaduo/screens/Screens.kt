package com.khumam.gbaduo.screens

import android.app.ActivityOptions
import android.content.Context
import android.hardware.display.DisplayManager
import android.os.Bundle
import android.view.Display

/**
 * Which screen is which: the game always runs on the default display (the top screen); the bottom screen is the first
 * other display Android offers for presentations. One-screen devices have no bottom screen.
 */
object Screens {

    /** `Display.DEFAULT_DISPLAY`: the top screen. */
    const val TOP = Display.DEFAULT_DISPLAY

    /** The bottom screen as Android lists it now, or null when there is none. */
    fun bottom(context: Context): Display? {
        val displays = context.getSystemService(DisplayManager::class.java)
            ?.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION).orEmpty()
        val id = bottomId(displays.map { it.displayId }) ?: return null
        return displays.first { it.displayId == id }
    }

    /** [presentationDisplayIds]: `DisplayManager.DISPLAY_CATEGORY_PRESENTATION`, possibly including the top screen. */
    fun bottomId(presentationDisplayIds: List<Int>): Int? = presentationDisplayIds.firstOrNull { it != TOP }

    /** Start options that open an activity on the top screen: the player runs there, wherever it was opened from. */
    fun onTop(): Bundle = ActivityOptions.makeBasic().setLaunchDisplayId(TOP).toBundle()
}
