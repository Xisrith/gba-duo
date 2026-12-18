package com.khumam.gbaduo.gen3.bag

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import com.khumam.gbaduo.frontend.BottomTarget
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import com.khumam.gbaduo.gen3.MenuFade
import com.khumam.gbaduo.gen3.popup.GameWindows
import com.khumam.gbaduo.gen3.popup.PopupParent
import com.khumam.gbaduo.gen3.popup.PopupParents
import com.khumam.gbaduo.gen3.popup.Popups
import com.khumam.gbaduo.gen3.popup.Steady
import com.khumam.gbaduo.gen3.popup.WindowRelease
import com.khumam.gbaduo.screens.BottomFit
import java.nio.ByteBuffer

/**
 * The rebuilt Bag on the bottom screen, in place of the mirrored frame while the game is on the Bag's item list, the
 * game's popups over it (the item menu, quantities, YES / NO, messages: gen3/popup) (render thread only): [update]
 * reads each snapshot and decides with [BagShowing], [drawTo] puts it on the screen.
 */
class BagPanel {

    private var forBattle: Gen3Battle? = null
    private var reader: BagReader? = null
    private var screen: BagScreen? = null
    private var shownView: BagView? = null
    private var popups: Popups? = null
    private var windows: WindowRelease? = null
    private var parent: PopupParent? = null
    private var shownPopups: Popups.Shown? = null
    /** Snapshots in a row on the Bag's screen with neither its list nor a popup nor a fade. */
    private var between = 0
    /** A popup opening or closing (the list, or the list with these popups) shows once it has held 2 snapshots. */
    private val steady = Steady<Any>()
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
        shownPopups = null
        steady.reset()
        shownAmount = -1
    }

    /** The rebuilt picture as built, and as shown (faded as the game is). */
    private val base = IntArray(BagScreen.WIDTH * BagScreen.HEIGHT)
    private val built = IntArray(BagScreen.WIDTH * BagScreen.HEIGHT)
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
        var phase = reader.phase(snapshot)
        // Over the list: the game's popups, drawn from its own windows. None left while the game fades out (an item
        // used: on to the party, the TM Case…): the list as it stays, faded with the game. Else the mirror.
        var shown: Popups.Shown? = null
        if (phase == BagReader.Phase.POPUP) {
            shown = popups?.let { p -> parent?.let { p.read(snapshot, it, BagScreen.WIDTH) } }
            val fade4 = reader.fade(snapshot)
            val fading = fade4 and FADE_ACTIVE != 0L || MenuFade.amount(fade4) > 0
            // The frames between the list and a popup (the game switching its tasks, nothing up yet): what shows stays,
            // for a while.
            between = if (shown != null && shown.isEmpty && !fading) between + 1 else 0
            if (between in 1..BETWEEN_SNAPSHOTS && decision.showing) return true
            if (shown == null || (shown.isEmpty && !fading)) phase = BagReader.Phase.OTHER
        } else {
            between = 0
        }
        if (phase == BagReader.Phase.LIST || phase == BagReader.Phase.POPUP) {
            if (!steady.step(shown?.key ?: LIST)) return decision.showing // opening or closing: what shows stays a snapshot
        } else {
            steady.reset()
        }
        val view = if (phase == BagReader.Phase.LIST || phase == BagReader.Phase.POPUP) {
            (reader.view(snapshot) ?: return decision.showing).let { v ->
                val release = windows
                val p = parent
                if (v.popup && release != null && p != null) v.copy(greyCursor = greyCursor(release, p, snapshot)) else v
            }
        } else null
        val onBag = reader.onBagScreen(snapshot)
        if (decision.step(phase, onBag, battle.mirrorPadding(snapshot) >= 0)) {
            dirty = true // back from the mirror (the item menu closed): drawn again even if the list is as it was
            shownAmount = -1
        }
        if (view != null && (view != shownView || shown != shownPopups)) {
            if (view != shownView) screen?.let { s -> s.build(view).copyInto(built) }
            built.copyInto(base)
            if (shown != null) popups?.draw(shown, base, BagScreen.WIDTH, BagScreen.HEIGHT)
            shownView = view
            shownPopups = shown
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

    /**
     * Draws the picture on [target] ([width] x [height]): at [scale] bottom pixels per GBA pixel (6 on 1280 x 960),
     * centred ([BottomFit]).
     */
    fun drawTo(target: BottomTarget, width: Int, height: Int, scale: Int) {
        if (target.draw { draw(it, width, height, scale) }) dirty = false
    }

    private fun draw(c: Canvas, width: Int, height: Int, scale: Int) {
        val at = BottomFit.place(BagScreen.WIDTH, BagScreen.HEIGHT, width, height, scale)
        c.drawColor(android.graphics.Color.BLACK)
        // The spare columns either side take the picture's own edge columns.
        blit(c, 0, 0, 1, BagScreen.HEIGHT, 0, at.top, at.left, at.bottom)
        blit(c, BagScreen.WIDTH - 1, 0, BagScreen.WIDTH, BagScreen.HEIGHT, at.right, at.top, width, at.bottom)
        blit(c, 0, 0, BagScreen.WIDTH, BagScreen.HEIGHT, at.left, at.top, at.right, at.bottom)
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
        windows = WindowRelease.of(battle.game.name)
        popups = windows?.let { Popups(it) }
        parent = when (BagRelease.of(battle.game.name)?.kind) {
            BagRelease.Kind.FRLG -> PopupParents.FRLG_BAG
            BagRelease.Kind.EMERALD -> PopupParents.EMERALD_BAG
            null -> null
        }
        reset()
        return Unit
    }

    companion object {
        /** The steadiness key of the list with nothing over it. */
        private const val LIST = "list"

        /** How long the frames between the list and a popup keep what shows (then the mirror: something unknown). */
        private const val BETWEEN_SNAPSHOTS = 30

        /** gPaletteFade's active bit (the u32 at +4). */
        private const val FADE_ACTIVE = 0x80000000L

        /** The list window's columns left of its text: the cursor's (FR / LG text from 9, Emerald from 8). */
        private const val CURSOR_COLUMNS = 8

        /**
         * Whether the game reprinted the list's cursor grey (its list window, the parent's first own window: the cursor
         * column's colours, FR / LG {3, 2} against the normal {2, 3}, Emerald {3, 6} against {1, 3}).
         */
        fun greyCursor(release: WindowRelease, parent: PopupParent, snapshot: ByteBuffer): Boolean {
            val g = GameWindows(release, snapshot)
            val list = g.all.firstOrNull { parent.own.first().matches(it) } ?: return false
            val count = IntArray(16)
            for (y in 0 until list.height * 8) for (x in 0 until CURSOR_COLUMNS) count[g.index(list, x, y)]++
            return if (parent === PopupParents.EMERALD_BAG) count[6] > 0 else count[3] > count[2]
        }
    }
}
