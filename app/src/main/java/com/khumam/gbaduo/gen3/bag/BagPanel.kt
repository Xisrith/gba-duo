package com.khumam.gbaduo.gen3.bag

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.view.Surface
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import com.khumam.gbaduo.gen3.MenuFade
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
        shownAmount = -1
    }

    /** The rebuilt picture as built, and as shown (faded as the game is). */
    private val base = IntArray(BagScreen.WIDTH * BagScreen.HEIGHT)
    private val faded = IntArray(BagScreen.WIDTH * BagScreen.HEIGHT)
    private var shownAmount = -1
    private var shownColor = 0
    private var lastColor = 0

    /**
     * One new snapshot (null: none since the last call): whether the rebuilt Bag shows (see [BagShowing]). It shows
     * faded as the game's palettes are (gPaletteFade, [MenuFade]): fading in as the Bag opens, out as it closes. Once
     * the game has left the Bag's screen on its way out (a setup, the battle coming back) it stays fully faded: the
     * game left the Bag faded out, whatever its fade state says meanwhile.
     */
    fun update(battle: Gen3Battle, snapshot: ByteBuffer?): Boolean {
        if (forBattle !== battle) take(battle) ?: return false
        val reader = reader ?: return false
        if (snapshot == null) return decision.showing
        val phase = reader.phase(snapshot)
        val view = if (phase == BagReader.Phase.LIST) reader.view(snapshot) ?: return decision.showing else null
        val onBag = reader.onBagScreen(snapshot)
        if (decision.step(phase, onBag, battle.mirrorPadding(snapshot) >= 0)) {
            dirty = true // back from the mirror (the item menu closed): drawn again even if the list is as it was
            shownAmount = -1
        }
        if (view != null && view != shownView) {
            screen?.let { s -> s.build(view).copyInto(base) }
            shownView = view
            shownAmount = -1
        }
        val fade4 = reader.fade(snapshot)
        var amount = MenuFade.amount(fade4)
        var color = MenuFade.color(fade4)
        if (amount > 0) lastColor = color
        if (!onBag) {
            amount = 16
            color = lastColor
        }
        if (decision.showing && shownView != null && (amount != shownAmount || color != shownColor)) {
            if (shownAmount == -1 || amount == 0) {
                // For timing the Bag against the game (the game's frame counter: snapshot header).
                val frame = snapshot.duplicate().order(java.nio.ByteOrder.LITTLE_ENDIAN).getLong(com.khumam.gbaduo.gen3.Snapshot.OFF_FRAME)
                android.util.Log.d("Gen3Bag", "drawn: game frame $frame, fade $amount")
            }
            MenuFade.apply(base, amount, color, faded)
            bitmap.setPixels(faded, 0, BagScreen.WIDTH, 0, 0, BagScreen.WIDTH, BagScreen.HEIGHT)
            shownAmount = amount
            shownColor = color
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

    /** The art loaded for each battle (game) on its own thread, so the first Bag never waits for it ([prepare]). */
    private class Loaded(val battle: Gen3Battle, val reader: BagReader?, val screen: BagScreen?)

    @Volatile private var loaded: Loaded? = null
    @Volatile private var loadingFor: Gen3Battle? = null

    /**
     * Render thread, as soon as the game is known: loads the Bag's art from the ROM on a thread of its own (a few
     * hundred milliseconds), so it is there by the time the Bag first opens.
     */
    fun prepare(battle: Gen3Battle) {
        if (loadingFor === battle) return
        loadingFor = battle
        Thread({
            val game = battle.game
            val release = BagRelease.of(game.name)
            val ui = game.ui
            val art = if (release != null && ui != null) {
                BagArt.load(release, ui) { address, length -> Gen3Native.romBytes(address, length) }
            } else null
            loaded = if (art != null && release != null) {
                // One picture built here, so the first real one (on the render thread) is as quick as the rest.
                val screen = BagScreen(art).also { it.build(BagView(0, emptyList(), 0, 0, 0, false, 0)) }
                Loaded(battle, BagReader(release, game.gMain, game.menus?.paletteFade ?: 0), screen)
            } else Loaded(battle, null, null)
        }, "gen3-bag-art").start()
    }

    /** Takes the art loaded for [battle]; null while it is still loading (the mirror meanwhile). */
    private fun take(battle: Gen3Battle): Unit? {
        prepare(battle)
        val l = loaded?.takeIf { it.battle === battle } ?: return null
        forBattle = battle
        reader = l.reader
        screen = l.screen
        reset()
        return Unit
    }
}
