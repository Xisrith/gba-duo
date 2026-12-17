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
 * (render thread only): [update] reads each snapshot and decides with [BagShowing], [drawTo] puts it on the screen.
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

    private val decision = BagShowing()

    /** The picture changed since it was last drawn. */
    var dirty = false
        private set

    /** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
    fun reset() {
        decision.reset()
        shownView = null
    }

    /** One new snapshot (null: none since the last call): whether the rebuilt Bag shows (see [BagShowing]). */
    fun update(battle: Gen3Battle, snapshot: ByteBuffer?): Boolean {
        if (forBattle !== battle) load(battle)
        val reader = reader ?: return false
        if (snapshot == null) return decision.showing
        val phase = reader.phase(snapshot)
        val view = if (phase == BagReader.Phase.LIST) reader.view(snapshot) ?: return decision.showing else null
        if (decision.step(phase, reader.onBagScreen(snapshot), battle.mirrorPadding(snapshot) >= 0, reader.elsewhere(snapshot))) {
            dirty = true // back from the mirror (the item menu closed): drawn again even if the list is as it was
        }
        if (view != null && view != shownView) {
            screen?.let { s -> bitmap.setPixels(s.build(view), 0, BagScreen.WIDTH, 0, 0, BagScreen.WIDTH, BagScreen.HEIGHT) }
            shownView = view
            dirty = true
        }
        return decision.showing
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
        val menus = game.menus
        reader = BagReader(release, game.gMain, setOfNotNull(game.battleMainCb2, menus?.overworldCb2), menus?.paletteFade ?: 0)
        screen = BagScreen(art)
    }
}
