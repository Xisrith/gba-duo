package com.khumam.gbaduo.gen3.party

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.PorterDuff
import android.graphics.Rect
import android.view.Surface
import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Native
import com.khumam.gbaduo.gen3.MenuFade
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
        idleView = null // whatever the mirror session draws, the idle party is drawn afresh after it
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
                var view = if (mode == PartyMode.SHOW) reader.read(buffer, acceptTorn = torn >= TORN_SNAPSHOTS) else shown
                if (mode == PartyMode.SHOW) torn = if (view == null) torn + 1 else 0
                if (view == null) view = shown ?: return showing // a torn read: what shows stays
                if (view != shown || fade != shownFade || redraw || !showing) {
                    val b = builder ?: return false
                    if (view != shown || !showing) {
                        bitmap.setPixels(b.build(view), 0, PartyScreenBuilder.WIDTH, 0, 0, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
                        edge = b.pixels[0]
                    }
                    shownFade = fade
                    paint(::draw)
                    shown = view
                }
                showing = true
                return true
            }
            PartyAction.FILL -> {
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
                return false
            }
        }
    }

    private var idleView: PartyView? = null
    private var idleTorn = 0

    /** OVERWORLD PARTY: the bottom screen draws something else now; the idle party is drawn afresh when it is back. */
    fun idleHidden() {
        idleView = null
    }

    /**
     * OVERWORLD PARTY: one snapshot outside a battle (and outside the mirror): true if the bottom screen shows the idle
     * party (the six slots as the party menu draws them, no cursor, no message box, no CANCEL), faded as the game's
     * screen is, drawn through [paint] only when what it shows changed (or [redraw]); false: not now (in a battle, no
     * Pokémon yet, a release without the art), the bottom screen as before (the companion).
     */
    fun renderIdle(battle: Gen3Battle, buffer: ByteBuffer?, redraw: Boolean, paint: ((Canvas) -> Unit) -> Unit): Boolean {
        val reader = readerFor(battle) ?: return false
        if (buffer == null) {
            if (idleView != null && redraw) paint(::draw)
            return idleView != null
        }
        if (!reader.idle(buffer)) {
            idleView = null
            return false
        }
        // A battle setting up or ending (in a battle, not on its scene): what shows stays, this picture or the battle
        // UI as it faded out (the game's screen is black meanwhile, its palettes not always).
        if (reader.inBattle(buffer)) {
            if (idleView != null && redraw) paint(::draw)
            return true
        }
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

    /**
     * The picture at the biggest whole scale that fits (6 on the 1280x960 screen), centred, the rest in its edge colour,
     * faded as the game's screen is.
     */
    private fun draw(c: Canvas) {
        c.drawColor(edge, PorterDuff.Mode.SRC)
        val scale = maxOf(1, minOf(c.width / PartyScreenBuilder.WIDTH, c.height / PartyScreenBuilder.HEIGHT))
        val w = PartyScreenBuilder.WIDTH * scale
        val h = PartyScreenBuilder.HEIGHT * scale
        val x = (c.width - w) / 2
        val y = (c.height - h) / 2
        dst.set(x, y, x + w, y + h)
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

        /** A party that keeps failing its checksums is the game's own (a bad egg): drawn after this many snapshots. */
        const val TORN_SNAPSHOTS = 3
    }
}
