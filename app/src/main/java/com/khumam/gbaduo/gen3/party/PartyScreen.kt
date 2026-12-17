package com.khumam.gbaduo.gen3.party

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.Rect
import android.view.Surface
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import java.nio.ByteBuffer

/**
 * The party menu rebuilt on the bottom screen (render thread), in place of the mirrored frame while the game's party
 * menu is choosing a Pokémon: the game's art at one GBA pixel = 6 bottom pixels (213x160, centred), the cursor where the
 * game's cursor is, so the player's buttons drive it as in the game. From the menu's first (black) setup frame it shows
 * as it will come up. Anything else the menu opens (the action list, the summary, the slide of a switch, the other
 * layouts) is left to the mirror.
 * On the way out of the menu or one of its screens the bottom never shows the game's fade: see [PartyPolicy].
 */
class PartyScreen {

    private var art: PartyArt? = null
    private var artFor: Gen3Battle? = null
    private var reader: PartyReader? = null
    private var builder: PartyScreenBuilder? = null
    private val bitmap = Bitmap.createBitmap(PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT, Bitmap.Config.ARGB_8888)
    private val pixels = Paint().apply { isFilterBitmap = false }
    private val src = Rect(0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
    private val dst = Rect()
    private var shown: PartyView? = null
    /** The rebuilt menu is what the bottom screen shows now. */
    private var showing = false
    /** This mirror session has been on the party menu (so its way out is held, not mirrored). */
    private var involved = false
    private var lastFrame = -1L
    private var edge = 0

    /**
     * One snapshot while the mirror is on: true if the bottom screen shows (or keeps) the rebuilt menu, or keeps the
     * mirrored frame it has (drawn through [paint] when it changed, or [redraw]); false: the mirror draws as before.
     */
    fun render(battle: Gen3Battle, buffer: ByteBuffer?, redraw: Boolean, paint: ((Canvas) -> Unit) -> Unit): Boolean {
        val reader = readerFor(battle) ?: return false
        if (buffer == null) {
            if (showing && redraw) paint(::draw)
            return showing
        }
        // A new mirror session (the menu was closed for a while): nothing of the last one stays.
        val frame = reader.frame(buffer)
        if (lastFrame >= 0 && (frame - lastFrame > NEW_SESSION_FRAMES || frame < lastFrame)) {
            showing = false
            shown = null
            involved = false
        }
        lastFrame = frame
        val mode = reader.mode(buffer)
        val scene = reader.scene(buffer)
        if (mode != PartyMode.NONE || scene.inMenu) involved = true
        when (PartyPolicy.decide(mode, scene, showing, involved)) {
            PartyAction.DRAW -> {
                val view = reader.read(buffer) ?: return false
                if (view != shown || redraw || !showing) {
                    val b = builder ?: return false
                    bitmap.setPixels(b.build(view), 0, PartyScreenBuilder.WIDTH, 0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                    edge = b.pixels[0]
                    paint(::draw)
                    shown = view
                }
                showing = true
                return true
            }
            PartyAction.KEEP -> {
                if (showing) {
                    if (redraw) paint(::draw)
                    return true
                }
                return !redraw // the mirrored frame on screen stays (unless it has to be drawn again)
            }
            PartyAction.MIRROR -> {
                showing = false
                shown = null
                return false
            }
        }
    }

    /** The picture at the biggest whole scale that fits (6 on the 1280x960 screen), centred, the rest in its edge colour. */
    private fun draw(c: Canvas) {
        c.drawColor(edge, PorterDuff.Mode.SRC)
        val scale = maxOf(1, minOf(c.width / PartyScreenBuilder.WIDTH, c.height / PartyScreenBuilder.HEIGHT))
        val w = PartyScreenBuilder.WIDTH * scale
        val h = PartyScreenBuilder.HEIGHT * scale
        val x = (c.width - w) / 2
        val y = (c.height - h) / 2
        dst.set(x, y, x + w, y + h)
        c.drawBitmap(bitmap, src, dst, pixels)
    }

    private fun readerFor(battle: Gen3Battle): PartyReader? {
        if (artFor !== battle) {
            artFor = battle
            art = null
            reader = null
            builder = null
            showing = false
            shown = null
            val release = PartyRelease.of(battle.game.name) ?: return null
            val ui = battle.game.ui ?: return null
            val assets = battle.assets ?: return null
            art = PartyArt.load(release, ui, assets) { a, n -> Gen3Native.romBytes(a, n) }
            val a = art ?: return null
            reader = PartyReader(release, a, battle.game, ui.saveBlock2Ptr)
            builder = PartyScreenBuilder(a)
        }
        return reader
    }

    /** Draws on [surface] with a locked hardware canvas (nothing if it is gone or busy). */
    fun paint(surface: Surface, draw: (Canvas) -> Unit) {
        val canvas = try {
            surface.lockHardwareCanvas()
        } catch (e: IllegalStateException) {
            return
        } catch (e: IllegalArgumentException) {
            return
        }
        try {
            draw(canvas)
        } finally {
            surface.unlockCanvasAndPost(canvas)
        }
    }

    private companion object {
        /** Snapshots this far apart are two visits to the menu. */
        const val NEW_SESSION_FRAMES = 30
    }
}
