package com.khumam.gbaduo.frontend

import android.util.Log
import com.khumam.gbaduo.emu.AspectRatio
import com.khumam.gbaduo.emu.NativeCore
import com.khumam.gbaduo.emu.SplitGate
import com.khumam.gbaduo.gen3.BattleTop

/**
 * Applies the frontend's [TopRequest]s to the core and the top screen's view, emu thread only. Each loop:
 * [apply] before the frames (the menu's mirror and hold first, then the split), [step] after them with what the frontend
 * asks for next. The split goes through a [SplitGate] (a band must be asked for 2 loops in a row, and dropped for 3);
 * hold and mirror come already steadied by the frontend. While the top holds, the split waits; while mirrored, the core
 * refuses it and it is asked again next loop. This order is what keeps every screen change free of a flash.
 */
class TopScreenController(private val core: TopScreenCore, private val view: TopScreenView) {

    private val splitGate = SplitGate()
    private var splitApplied = SplitGate.NONE
    private var hold = false
    private var mirror = false
    private var holdApplied = false
    private var mirrorApplied = false

    /** The widened picture asked for with [widenBand], the last band asked for. */
    private var widen: BattleTop? = null
    private var widenBand = SplitGate.NONE

    /** Between frames: what the last [step]s settled on, applied to the core and the view. */
    fun apply() {
        applyMirror()
        applySplit()
    }

    /** After the frames of one loop: the frontend's [request] for the next loops. */
    fun step(request: TopRequest) {
        if (request.band != SplitGate.NONE) {
            widenBand = request.band
            widen = request.widen
        }
        splitGate.step(request.band)
        hold = request.hold
        mirror = request.mirror
        if (request.keepTop) core.keepTop()
    }

    /** Between frames: the split [splitGate] settled on, applied to the core and both screens. */
    private fun applySplit() {
        if (holdApplied) return // the picture keeps its size (and the split its state) while a menu holds it
        val wanted = splitGate.band
        if (wanted == splitApplied) return
        // A Gen III battle's scene is widened with its own background to fill the screen (native battle_top.c).
        val top = if (wanted != SplitGate.NONE && wanted == widenBand) widen else null
        core.setBattleTop(top?.period ?: 0, top?.dx ?: 0, top?.dy ?: 0)
        core.setSplit(SplitGate.y(wanted), SplitGate.rows(wanted))
        // Refused (the core is mirroring): asked again next loop.
        splitApplied = if (wanted != SplitGate.NONE && !core.splitOn()) SplitGate.NONE else wanted
        val on = splitApplied != SplitGate.NONE
        view.setVideoSize(core.videoWidth(), core.videoHeight())
        view.setAspectOverride(if (on) AspectRatio.ORIGINAL else null)
        Log.i(TAG, if (on) "split: rows ${SplitGate.y(splitApplied)}+${SplitGate.rows(splitApplied)} to the bottom screen, picture ${core.videoWidth()}x${core.videoHeight()}" else "split: off")
    }

    /**
     * Between frames, before the split: the menu's mirror and hold, applied to the core. While it holds, the top
     * picture stays as it is (split or not, at its size) and the split waits; while it mirrors, the bottom screen draws
     * the game's whole frame from the snapshot channel. Mirroring wins over the battle split.
     */
    private fun applyMirror() {
        val hold = hold
        val mirror = mirror
        if (hold == holdApplied && mirror == mirrorApplied) return
        if (hold && !holdApplied) core.holdTop(true)
        if (mirror != mirrorApplied) core.setMirror(mirror)
        if (!hold && holdApplied) core.holdTop(false)
        holdApplied = hold
        mirrorApplied = mirror
        Log.i(TAG, "menu: mirror=$mirror hold=$hold")
    }

    private companion object {
        const val TAG = "EmuThread"
    }
}

/** The core's calls [TopScreenController] makes ([NativeCore] on the device). */
interface TopScreenCore {
    fun setBattleTop(period: Int, dx: Int, dy: Int)
    fun setSplit(y: Int, h: Int)
    fun splitOn(): Boolean
    fun setMirror(on: Boolean)
    fun holdTop(on: Boolean)
    fun keepTop()
    fun videoWidth(): Int
    fun videoHeight(): Int
}

/** The top screen's view ([com.khumam.gbaduo.emu.GameView] on the device). */
interface TopScreenView {
    fun setVideoSize(width: Int, height: Int)
    fun setAspectOverride(aspect: AspectRatio?)
}

/** [TopScreenCore] on the loaded core. */
object NativeTopScreenCore : TopScreenCore {
    override fun setBattleTop(period: Int, dx: Int, dy: Int) = NativeCore.setBattleTop(period, dx, dy)
    override fun setSplit(y: Int, h: Int) {
        NativeCore.setSplit(y, h)
    }
    override fun splitOn(): Boolean = NativeCore.splitOn()
    override fun setMirror(on: Boolean) = NativeCore.setMirror(on)
    override fun holdTop(on: Boolean) = NativeCore.holdTop(on)
    override fun keepTop() = NativeCore.keepTop()
    override fun videoWidth(): Int = NativeCore.videoWidth()
    override fun videoHeight(): Int = NativeCore.videoHeight()
}
