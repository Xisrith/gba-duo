package com.khumam.gbaduo.library

import android.app.Activity
import android.app.Application
import android.app.Presentation
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.hardware.display.DisplayManager
import android.os.Bundle
import android.view.Display
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import com.khumam.gbaduo.player.PlayerActivity

/**
 * The second screen while the library (or a settings page opened from it) is in front: plain black, so nothing
 * else shows there. It opens when one of those screens starts while the library is on the main display, and closes
 * when a game starts, when the app leaves the foreground (Home), or when the library goes away.
 */
object LibrarySecondScreen {

    private var registered = false
    private var screen: Presentation? = null
    private var owner: Activity? = null
    /** The library, while it exists: the black screen belongs to it. */
    private var library: Activity? = null
    /** The app's screens in front, games aside. */
    private var started = 0
    /** Game screens in front: the second screen is the game's then. */
    private var playing = 0

    /** From the library's onCreate: it has already been created, so the callbacks below would miss it. */
    fun register(created: LibraryActivity) {
        library = created
        if (registered) return
        registered = true
        created.application.registerActivityLifecycleCallbacks(object : Application.ActivityLifecycleCallbacks {
            override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) {
                if (activity is LibraryActivity) library = activity
            }

            override fun onActivityStarted(activity: Activity) {
                if (isGame(activity)) {
                    playing++
                    close()
                    return
                }
                started++
                // Back from Home onto a settings page opens it too, not only the library itself.
                if (playing == 0) library?.let(::open)
            }

            override fun onActivityStopped(activity: Activity) {
                if (isGame(activity)) {
                    playing = (playing - 1).coerceAtLeast(0)
                    // A game quit to the library: the library started before the game stopped.
                    if (playing == 0 && started > 0) library?.let(::open)
                    return
                }
                started = (started - 1).coerceAtLeast(0)
                if (started == 0) close()
            }

            override fun onActivityDestroyed(activity: Activity) {
                if (activity === owner) close()
                if (activity === library) library = null
            }

            override fun onActivityResumed(activity: Activity) {}
            override fun onActivityPaused(activity: Activity) {}
            override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) {}
        })
    }

    private fun isGame(activity: Activity) = activity is PlayerActivity || activity is LaunchActivity

    private fun open(library: Activity) {
        if (screen?.isShowing == true && owner === library) return
        close()   // a new library (the language changed) takes over from the old one
        val display = secondDisplay(library) ?: return
        val black = BlackScreen(library, display)
        // The display can go away between the lookup and the show.
        if (runCatching { black.show() }.isFailure) return
        screen = black
        owner = library
    }

    private fun close() {
        screen?.let { runCatching { it.dismiss() } }
        screen = null
        owner = null
    }

    /** The other screen when the library is on the main one, else null (one screen, or the library is on the second). */
    private fun secondDisplay(library: Activity): Display? {
        // Robolectric has no display for an activity context; a real activity always does.
        val own = runCatching { library.display?.displayId }.getOrNull() ?: return null
        if (own != Display.DEFAULT_DISPLAY) return null
        val displays = library.getSystemService(DisplayManager::class.java) ?: return null
        return displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION).firstOrNull { it.displayId != own }
    }

    /** Black over the whole display, no system bars. Never focusable, so the controller stays with the library. */
    private class BlackScreen(library: Activity, display: Display) : Presentation(library, display) {
        override fun onCreate(savedInstanceState: Bundle?) {
            super.onCreate(savedInstanceState)
            val window = window ?: return
            window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
            window.attributes = window.attributes.apply {
                layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
            window.setBackgroundDrawable(ColorDrawable(Color.BLACK))
            window.setDecorFitsSystemWindows(false)
            // decorView, not insetsController: the latter reads the decor without creating it (null before setContentView).
            window.decorView.windowInsetsController?.apply {
                systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                hide(WindowInsets.Type.systemBars())
            }
            setContentView(View(context).apply { setBackgroundColor(Color.BLACK) })
        }
    }
}
