package com.khumam.gbaduo.screens

import android.app.Presentation
import android.content.Context
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.os.Bundle
import android.util.Log
import android.view.Display
import android.view.KeyEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager

/**
 * The bottom screen while a game runs: a window on that display, black, holding at most one opaque view ([content],
 * the Gen III games' [com.khumam.gbaduo.gen3.Gen3BattleSurface]); every other game leaves it black.
 *
 * Not focusable: touching it never takes the controller away from the game on the top screen, and nothing on it takes
 * touch. A key that reaches it anyway goes to [onKey], so the game still gets it.
 */
class BottomScreen private constructor(
    context: Context,
    display: Display,
    private val content: View?,
    private val onKey: (KeyEvent) -> Boolean,
) : Presentation(context, display) {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val window = window ?: return
        // Black from the window's first frame, before the content has drawn anything.
        window.setBackgroundDrawable(ColorDrawable(Color.BLACK))
        window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
        window.attributes = window.attributes.apply {
            layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        }
        // The whole display: no status bar, no navigation bar or gesture handle (a swipe from an edge still shows them
        // briefly). Window.decorView creates the decor, which Window.insetsController would not (NPE on Android 13).
        window.setDecorFitsSystemWindows(false)
        window.decorView.windowInsetsController?.apply {
            systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsets.Type.systemBars())
        }
        setContentView(content ?: View(context).apply { setBackgroundColor(Color.BLACK) })
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean = onKey(event) || super.dispatchKeyEvent(event)

    /** Back after [hide] (the game came back to the foreground); false when the display went away meanwhile. */
    fun reshow(): Boolean = showOrLog("Bottom screen unavailable after returning")

    private fun showOrLog(failure: String): Boolean = try {
        show()
        true
    } catch (e: WindowManager.InvalidDisplayException) {
        Log.w(TAG, failure, e)
        false
    } catch (e: WindowManager.BadTokenException) {
        Log.w(TAG, failure, e)
        false
    }

    companion object {
        private const val TAG = "BottomScreen"

        /** Opens the bottom screen on [display] with [content]; null when the display went away before the window opened. */
        fun open(context: Context, display: Display, content: View?, onKey: (KeyEvent) -> Boolean): BottomScreen? {
            return BottomScreen(context, display, content, onKey).takeIf { it.showOrLog("Bottom screen unavailable") }
        }
    }
}
