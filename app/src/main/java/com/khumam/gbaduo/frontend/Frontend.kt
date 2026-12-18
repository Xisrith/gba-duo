package com.khumam.gbaduo.frontend

import android.graphics.Canvas
import com.khumam.gbaduo.emu.SplitGate
import com.khumam.gbaduo.gen3.BattleTop
import com.khumam.gbaduo.screens.ScreenProfile

/** The game as the core loaded it, for picking and starting a frontend. Emu thread. */
class LoadedGame(
    /** The GBA header's game code ("BPRE"); empty for GB / GBC. */
    val gameCode: String,
    /** The GBA header's version byte (which release of a game). */
    val revision: Int,
    /** Live game memory, any bus address. */
    val read8: (Long) -> Int,
    val read32: (Long) -> Long,
)

/** What draws the two screens for a game beyond the game's own picture on the top: see [Frontends]. */
interface Frontend {
    /**
     * Emu thread, after the game is loaded and before its first frame; one-time heavy work (ROM art) belongs here.
     * [screens]: both screens' sizes in GBA pixels; without a bottom screen ([ScreenProfile.bottom] null) the game
     * stays whole on the top.
     */
    fun start(game: LoadedGame, screens: ScreenProfile): FrontendSession
}

/** One game's frontend while it runs. */
interface FrontendSession {
    /** How the top screen fits the game's picture while this session runs. */
    val topFit: TopFit

    /**
     * Emu thread, after the frames of each loop: what the top screen should show from the next loop on, before
     * [TopScreenController]'s gates. Cheap: a few reads of game memory, nothing allocated.
     */
    fun afterFrames(): TopRequest

    /** Bottom render thread, once for each bottom screen opened: what draws it; null leaves it black. */
    fun newBottomPainter(): BottomPainter?

    /**
     * Emu thread, between loops: the bottom screen appeared, went away or was switched off; [screens] is how both are
     * now. Without a bottom screen the game goes whole on the top (nothing may be cut to a screen that isn't there).
     */
    fun screensChanged(screens: ScreenProfile)

    /** Emu thread, after the last frame. */
    fun stop()
}

/** How the top screen fits the picture. */
enum class TopFit {
    /** The player's aspect and whole-number scaling settings. */
    USER_SETTINGS,

    /**
     * The game's own shape as big as it fits, any fraction ([ScreenProfile.topScale]): one GBA pixel the same size on
     * both screens, whatever the aspect and integer settings say. On a wide screen that is the full height.
     */
    FIT_HEIGHT,
}

/** What the top screen should show; [TopScreenController] gates it and applies it in a fixed order. */
data class TopRequest(
    /** Rows of the frame cut to the bottom screen ([SplitGate.pack]); [SplitGate.NONE]: the whole frame on the top. */
    val band: Int = SplitGate.NONE,
    /** While [band] is cut: the battle scene widened with its background (native battle_top.c); null: not widened. */
    val widen: BattleTop? = null,
    /** The top keeps its picture as it is (a menu on its way in or out, a popup the top shouldn't show). */
    val hold: Boolean = false,
    /** The whole frame goes to the bottom screen (a full-screen menu); the top keeps its picture meanwhile. */
    val mirror: Boolean = false,
    /** Copy the top's picture now, for a later [hold] (one from before a fade to black). */
    val keepTop: Boolean = false,
)

/** Draws the bottom screen. Bottom render thread only. */
interface BottomPainter {
    /**
     * A new surface, or a new size: everything is drawn again on the next [frame]. [scale]: bottom pixels per GBA
     * pixel ([ScreenProfile.bottomScale]); the surface is [widthPx] / [scale] x [heightPx] / [scale] GBA pixels.
     */
    fun resize(widthPx: Int, heightPx: Int, scale: Int)

    /** Once a vsync. Draws only when the picture changed, and never a picture that mixes two of the game's states. */
    fun frame(target: BottomTarget)
}

/** The bottom screen's surface. */
fun interface BottomTarget {
    /** Draws [block] on the whole surface and shows it; false (nothing drawn) when the surface is gone or busy. */
    fun draw(block: (Canvas) -> Unit): Boolean
}
