package com.khumam.gbaduo.screens

import android.content.Context

/**
 * Settings > Screens: whether games use the bottom screen at all, and the pixel size there.
 *
 * Off leaves the second display to Android while a game runs (other apps can use it); the game plays on the top
 * screen alone, as on a one-screen device. Before this group existed the same choice was Companion screen > Off, saved
 * as `mode = "off"` in the `companion` preferences: it is read once and moved here.
 */
object BottomScreenSettings {
    private const val PREFS = "screens"
    private const val KEY_BOTTOM = "bottom"
    private const val KEY_SCALE = "bottom_scale"

    private const val OLD_PREFS = "companion"
    private const val OLD_KEY_MODE = "mode"
    private const val OLD_MODE_OFF = "off"

    /** The whole-number pixel sizes the picker offers besides Auto. */
    val SCALES: List<Int> = (3..8).toList()

    /** On until the player turns it off (or turned the companion screen off before). */
    fun enabled(context: Context): Boolean {
        val prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        if (!prefs.contains(KEY_BOTTOM)) {
            val old = context.getSharedPreferences(OLD_PREFS, Context.MODE_PRIVATE)
            val enabled = enabledByOldMode(old.getString(OLD_KEY_MODE, null))
            prefs.edit().putBoolean(KEY_BOTTOM, enabled).apply()
            old.edit().clear().apply()
            return enabled
        }
        return prefs.getBoolean(KEY_BOTTOM, true)
    }

    fun setEnabled(context: Context, enabled: Boolean) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putBoolean(KEY_BOTTOM, enabled).apply()
    }

    /** The player's pixel size for the bottom screen, or null for Auto (measured from both screens). */
    fun scaleOverride(context: Context): Int? =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getInt(KEY_SCALE, 0).takeIf { it in SCALES }

    /** [scale] null: Auto. */
    fun setScaleOverride(context: Context, scale: Int?) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putInt(KEY_SCALE, scale ?: 0).apply()
    }

    /** The old Companion screen setting ("active", "blank_art", "off" or never set) as bottom screen on or off. */
    fun enabledByOldMode(mode: String?): Boolean = mode != OLD_MODE_OFF
}
