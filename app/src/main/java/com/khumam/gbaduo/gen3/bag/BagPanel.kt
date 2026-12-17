package com.khumam.gbaduo.gen3.bag

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.view.Surface
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import java.nio.ByteBuffer

/**
 * The rebuilt Bag on the bottom screen, in place of the mirrored frame while the game is on the Bag's item list
 * (render thread only). [update] decides from each snapshot whether it shows: the item list (or a pocket switch) is
 * rebuilt; anything the rebuild doesn't draw on the Bag's screen (the USE / GIVE / TOSS menu, a quantity, a message)
 * or another mirrored screen (the party picked to use an item on) goes back to the mirror; on the way out (the Bag
 * fading, the black screens after it) the rebuilt picture stays, so neither the fade nor the black ever shows.
 */
class BagPanel {

    private var forBattle: Gen3Battle? = null
    private var reader: BagReader? = null
    private var screen: BagScreen? = null
    private var shownView: BagView? = null
    private val bitmap = Bitmap.createBitmap(BagScreen.WIDTH, BagScreen.HEIGHT, Bitmap.Config.ARGB_8888)
    private val pixels = Paint().apply { isFilterBitmap = false }
    private val src = Rect()
    private val dst = Rect()

    /** The rebuilt Bag is what the bottom screen shows (else the mirror). */
    var showing = false
        private set

    /** The picture changed since it was last drawn. */
    var dirty = false
        private set

    /** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
    fun reset() {
        showing = false
        shownView = null
    }

    /** One new snapshot (null: none since the last call): whether the rebuilt Bag shows. */
    fun update(battle: Gen3Battle, snapshot: ByteBuffer?): Boolean {
        if (forBattle !== battle) load(battle)
        val reader = reader ?: return false
        if (snapshot == null) return showing
        when (reader.phase(snapshot)) {
            BagReader.Phase.LIST -> reader.view(snapshot)?.let { v ->
                // Back from the mirror (the item menu closed): drawn again even if the list is as it was.
                if (!showing) dirty = true
                showing = true
                if (v != shownView) {
                    screen?.let { s -> bitmap.setPixels(s.build(v), 0, BagScreen.WIDTH, 0, 0, BagScreen.WIDTH, BagScreen.HEIGHT) }
                    shownView = v
                    dirty = true
                }
            }
            BagReader.Phase.KEEP -> Unit
            // On the Bag's screen (a menu over the list) or another mirrored screen: the mirror. On a screen in between
            // (a setup, the black between, the battle coming back): what shows stays.
            BagReader.Phase.OTHER -> if (reader.onBagScreen(snapshot) || battle.mirrorPadding(snapshot) >= 0) showing = false
        }
        return showing
    }

    /** Draws the picture on [surface] ([width] x [height]): the biggest whole scale that fits (6 on 1280 x 960), centred. */
    fun drawTo(surface: Surface, width: Int, height: Int) {
        val canvas = try {
            surface.lockHardwareCanvas()
        } catch (e: IllegalStateException) {
            return
        } catch (e: IllegalArgumentException) {
            return
        }
        try {
            draw(canvas, width, height)
        } finally {
            surface.unlockCanvasAndPost(canvas)
        }
        dirty = false
    }

    private fun draw(c: Canvas, width: Int, height: Int) {
        val scale = minOf(width / BagScreen.WIDTH, height / BagScreen.HEIGHT).coerceAtLeast(1)
        val w = BagScreen.WIDTH * scale
        val h = BagScreen.HEIGHT * scale
        val x = (width - w) / 2
        val y = (height - h) / 2
        c.drawColor(android.graphics.Color.BLACK)
        // The spare columns either side take the picture's own edge columns.
        blit(c, 0, 0, 1, BagScreen.HEIGHT, 0, y, x, y + h)
        blit(c, BagScreen.WIDTH - 1, 0, BagScreen.WIDTH, BagScreen.HEIGHT, x + w, y, width, y + h)
        blit(c, 0, 0, BagScreen.WIDTH, BagScreen.HEIGHT, x, y, x + w, y + h)
    }

    private fun blit(c: Canvas, sl: Int, st: Int, sr: Int, sb: Int, dl: Int, dt: Int, dr: Int, db: Int) {
        if (dr <= dl || db <= dt) return
        src.set(sl, st, sr, sb)
        dst.set(dl, dt, dr, db)
        c.drawBitmap(bitmap, src, dst, pixels)
    }

    private fun load(battle: Gen3Battle) {
        forBattle = battle
        reader = null
        screen = null
        reset()
        val game = battle.game
        val release = BagRelease.of(game.name) ?: return
        val ui = game.ui ?: return
        val art = BagArt.load(release, ui) { address, length -> Gen3Native.romBytes(address, length) } ?: return
        reader = BagReader(release, game.gMain)
        screen = BagScreen(art)
    }
}
