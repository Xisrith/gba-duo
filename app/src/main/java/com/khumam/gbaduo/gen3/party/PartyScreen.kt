package com.khumam.gbaduo.gen3.party

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.Rect
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import com.khumam.gbaduo.gen3.MenuFade
import com.khumam.gbaduo.gen3.popup.PopupParents
import com.khumam.gbaduo.gen3.popup.Popups
import com.khumam.gbaduo.gen3.popup.Steady
import com.khumam.gbaduo.gen3.popup.WindowRelease
import com.khumam.gbaduo.screens.BottomFit
import java.nio.ByteBuffer

/**
 * The party menu rebuilt on the bottom screen (render thread), in place of the mirrored frame while the game's party
 * menu is choosing a Pokémon: the game's art at one GBA pixel = [scale] bottom pixels (213x160, centred), the cursor
 * where the game's cursor is, so the player's buttons drive it as in the game. From the menu's first (black) setup
 * frame it shows as it will come up. Its popups (the action list, its item list, YES / NO, messages) are the game's
 * own windows drawn over it (gen3/popup); the summary and the other layouts are left to the mirror.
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
    private var popups: Popups? = null
    private var shownPopups: Popups.Shown? = null
    /** A popup opening or closing (the menu, or the menu with these popups) shows once it has held 2 snapshots. */
    private val steady = Steady<Any>()
    /** The menu as built, before its popups. */
    private val base = IntArray(PartyScreenBuilder.WIDTH * PartyScreenBuilder.HEIGHT)
    private val composed = IntArray(PartyScreenBuilder.WIDTH * PartyScreenBuilder.HEIGHT)
    /** The rebuilt menu is what the bottom screen shows now. */
    private var showing = false
    /** This mirror session has been on the party menu. */
    private var involved = false
    private var lastFrame = -1L
    /** The game's fade the picture on screen was drawn with; the fade colour last filled. */
    private var shownFade = MenuFade.CLEAR
    private var fillShown: MenuFade? = null
    private var filled = false
    /** Snapshots in a row whose party failed its checksums (caught mid-copy). */
    private var torn = 0
    private var edge = 0

    /**
     * One snapshot while the mirror is on: true if the bottom screen shows the rebuilt menu (or the game's fade colour
     * around it), drawn through [paint] when it changed (or [redraw]); false: the mirror draws as before.
     */
    fun render(battle: Gen3Battle, buffer: ByteBuffer?, redraw: Boolean, paint: ((Canvas) -> Unit) -> Unit): Boolean {
        val reader = readerFor(battle) ?: return false
        idleView = null // whatever the mirror session draws, the idle party (or the placeholder) is drawn afresh after it
        placeholderShown = false
        if (buffer == null) {
            if (showing && redraw) paint(::draw)
            return showing
        }
        // A new mirror session (the menu was closed for a while): nothing of the last one stays.
        val frame = reader.frame(buffer)
        if (lastFrame >= 0 && (frame - lastFrame > NEW_SESSION_FRAMES || frame < lastFrame)) {
            showing = false
            shown = null
            shownPopups = null
            steady.reset()
            involved = false
            torn = 0
        }
        lastFrame = frame
        val mode = reader.mode(buffer)
        val scene = reader.scene(buffer)
        if (mode != PartyMode.NONE || scene.inMenu) involved = true
        val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
        when (PartyPolicy.decide(mode, scene, showing, involved, fade.level)) {
            PartyAction.DRAW -> {
                filled = false
                // The party as the game has it now; while it closes, as it was last (the game no longer redraws it).
                val live = mode == PartyMode.SHOW || mode == PartyMode.POPUP
                // Over it the game's popups; a popup opening or closing shows once steady (what shows stays meanwhile).
                val pops = if (mode == PartyMode.POPUP) popups?.read(buffer, PopupParents.PARTY, PartyScreenBuilder.WIDTH) else null
                if (live && !steady.step(pops?.key ?: MENU)) return showing
                var view = if (live) reader.read(buffer, acceptTorn = torn >= TORN_SNAPSHOTS, popup = mode == PartyMode.POPUP) else shown
                if (live) torn = if (view == null) torn + 1 else 0
                if (view == null) view = shown ?: return showing // a torn read: what shows stays
                val over = if (live) pops else shownPopups
                if (view != shown || over != shownPopups || fade != shownFade || redraw || !showing) {
                    val b = builder ?: return false
                    if (view != shown || !showing) {
                        b.build(view).copyInto(base)
                        edge = b.pixels[0]
                    }
                    if (view != shown || over != shownPopups || !showing) {
                        base.copyInto(composed)
                        if (over != null) popups?.draw(over, composed, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                        bitmap.setPixels(composed, 0, PartyScreenBuilder.WIDTH, 0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                    }
                    shownFade = fade
                    paint(::draw)
                    shown = view
                    shownPopups = over
                }
                showing = true
                return true
            }
            PartyAction.FILL -> {
                steady.reset()
                shownPopups = null
                if (!filled || fillShown != fade || redraw) {
                    fillShown = fade
                    paint { c -> c.drawColor(if (fade.white) Color.WHITE else Color.BLACK, PorterDuff.Mode.SRC) }
                }
                filled = true
                showing = false
                shown = null
                return true
            }
            PartyAction.MIRROR -> {
                filled = false
                showing = false
                shown = null
                shownPopups = null
                steady.reset()
                return false
            }
        }
    }

    private var idleView: PartyView? = null
    private var idleTorn = 0

    /** OVERWORLD PARTY: the bottom screen draws something else now; the idle party is drawn afresh when it is back. */
    fun idleHidden() {
        idleView = null
        placeholderShown = false
    }

    /**
     * OVERWORLD PARTY: one snapshot outside a battle (and outside the mirror): true if the bottom screen shows the idle
     * party (the six slots as the party menu draws them, no cursor, no message box, no CANCEL), faded as the game's
     * screen is, drawn through [paint] only when what it shows changed (or [redraw]); before the game proper or the first
     * Pokémon the placeholder instead; false: a release without the art (the bottom screen black).
     */
    fun renderIdle(battle: Gen3Battle, buffer: ByteBuffer?, redraw: Boolean, paint: ((Canvas) -> Unit) -> Unit): Boolean {
        val reader = readerFor(battle) ?: return false
        if (buffer == null) {
            val any = idleView != null || placeholderShown
            if (any && redraw) paint(::draw)
            return any
        }
        loaded.step(reader.stage(buffer))
        // A battle setting up or ending (in a battle, not on its scene): what shows stays, this picture or the battle
        // UI as it faded out (the game's screen is black meanwhile, its palettes not always).
        if (reader.inBattle(buffer)) {
            if ((idleView != null || placeholderShown) && redraw) paint(::draw)
            return true
        }
        // Before the game proper (boot, intro, title, its menus; after a soft reset) or before the first Pokémon.
        if (!loaded.loaded || !reader.idle(buffer)) return renderPlaceholder(battle, buffer, redraw, paint)
        placeholderShown = false
        var view = reader.readIdle(buffer, acceptTorn = idleTorn >= TORN_SNAPSHOTS)
        idleTorn = if (view == null) idleTorn + 1 else 0
        if (view == null) view = idleView ?: return false // caught mid-copy: what shows stays
        val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
        val fresh = view != idleView
        if (fresh || fade != shownFade || redraw) {
            val b = builder ?: return false
            if (fresh) {
                bitmap.setPixels(b.build(view), 0, PartyScreenBuilder.WIDTH, 0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                edge = b.pixels[0]
            }
            shownFade = fade
            paint(::draw)
            idleView = view
        }
        // The picture is the idle party's now: the menu's next one is drawn afresh.
        shown = null
        showing = false
        return true
    }

    /** Whether the game being played is loaded (the idle party shows only then). */
    private val loaded = GameLoaded()
    private var placeholderShown = false

    /**
     * The placeholder (option B: the party menu's background with its closed Poké Ball in the middle), faded as the
     * game's screen is: the bottom screen is in use, with nothing to show yet. Built once; drawn again only when the
     * game's fade changes (or [redraw]).
     */
    private fun renderPlaceholder(battle: Gen3Battle, buffer: ByteBuffer, redraw: Boolean, paint: ((Canvas) -> Unit) -> Unit): Boolean {
        val b = builder ?: return false
        val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
            // The intro's flashes to white are its scenes' own: before the game proper only the fades to black.
            .let { if (it.white && !loaded.loaded) MenuFade.CLEAR else it }
        if (!placeholderShown || fade != shownFade || redraw) {
            if (!placeholderShown) {
                bitmap.setPixels(b.placeholder(ball = true), 0, PartyScreenBuilder.WIDTH, 0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                edge = b.pixels[0]
            }
            shownFade = fade
            paint(::draw)
        }
        placeholderShown = true
        idleView = null
        shown = null
        showing = false
        return true
    }

    /** Bottom pixels per GBA pixel (the screen profile's bottom scale, 6 on the 1280x960 screen). Render thread. */
    var scale = 1

    /**
     * The picture at [scale], centred ([BottomFit]), the rest in its edge colour, faded as the game's screen is.
     */
    private fun draw(c: Canvas) {
        c.drawColor(edge, PorterDuff.Mode.SRC)
        val at = BottomFit.place(PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT, c.width, c.height, scale)
        dst.set(at.left, at.top, at.right, at.bottom)
        c.drawBitmap(bitmap, src, dst, pixels)
        shownFade.paint(c)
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
            popups = WindowRelease.of(battle.game.name)?.let { Popups(it) }
        }
        return reader
    }

    private companion object {
        /** The steadiness key of the menu with nothing over it. */
        const val MENU = "menu"

        /** Snapshots this far apart are two visits to the menu. */
        const val NEW_SESSION_FRAMES = 30

        /** A party that keeps failing its checksums is the game's own (a bad egg): drawn after this many snapshots. */
        const val TORN_SNAPSHOTS = 3
    }
}
