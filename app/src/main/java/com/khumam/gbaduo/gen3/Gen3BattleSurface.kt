package com.khumam.gbaduo.gen3

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Paint
import android.graphics.PixelFormat
import android.graphics.PorterDuff
import android.graphics.Rect
import android.os.Handler
import android.os.HandlerThread
import android.os.Process
import android.view.Choreographer
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The bottom screen's battle view for the Gen III games, drawn on its own thread from the snapshot channel: the app's
 * main thread (which also delivers the controller's buttons to the game) does nothing per frame.
 *
 * It shows the game's own art: the battle's windows rebuilt from the ROM's frames, fonts and colours ([BattleScreen]),
 * one GBA pixel as [Gen3BattleLayout.SCALE] bottom pixels, the top screen's own pixel size. The player's normal buttons
 * drive the real game.
 *
 * Opaque, the whole bottom screen: black where it has nothing of the game to show (outside a battle before the player
 * has a Pokémon, a release whose art is not mapped).
 */
class Gen3BattleSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback {

    /** The battle being shown; set by the emu thread once the game is known. Null: nothing drawn. */
    @Volatile var battle: Gen3Battle? = null

    private val thread = HandlerThread("gen3-bottom", Process.THREAD_PRIORITY_DISPLAY).apply { start() }
    private val handler = Handler(thread.looper)
    private val lock = Any()
    private var surface: Surface? = null // guarded by [lock]
    private var surfaceWidth = 0
    private var surfaceHeight = 0
    @Volatile private var running = false
    @Volatile private var redraw = true

    // Render thread only.
    private var choreographer: Choreographer? = null
    private val slots = arrayOfNulls<ByteBuffer>(3)
    private var band: Bitmap? = null
    private var bandRows = 0
    private var mode: BattleMode? = null
    private var clear = false
    private val pixels = Paint().apply { isFilterBitmap = false }
    private val src = Rect()
    private val dst = Rect()

    private val frame = object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
            if (!running) return
            renderOnce()
            choreographer?.postFrameCallback(this)
        }
    }

    init {
        holder.setFormat(PixelFormat.RGBX_8888)
        holder.addCallback(this)
        handler.post { choreographer = Choreographer.getInstance() }
    }

    /** A new surface has nothing on it yet: it is painted black before the first snapshot is drawn. */
    private var fresh = false

    override fun surfaceCreated(holder: SurfaceHolder) {
        fresh = true
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        synchronized(lock) {
            surface = holder.surface
            surfaceWidth = width
            surfaceHeight = height
            if (fresh) {
                fresh = false
                paintBlack(holder.surface)
            }
        }
        redraw = true
        if (!running) {
            running = true
            handler.post { choreographer?.postFrameCallback(frame) }
        }
    }

    /** Main thread, under [lock]: the whole surface black, once, as it appears. */
    private fun paintBlack(s: Surface) {
        val canvas = try {
            s.lockHardwareCanvas()
        } catch (e: IllegalStateException) {
            return
        } catch (e: IllegalArgumentException) {
            return
        }
        try {
            canvas.drawColor(Color.BLACK, PorterDuff.Mode.SRC)
        } finally {
            s.unlockCanvasAndPost(canvas)
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        running = false
        synchronized(lock) { surface = null } // waits for a draw in progress to finish
    }

    override fun onDetachedFromWindow() {
        super.onDetachedFromWindow()
        running = false
        thread.quitSafely()
    }

    /** Render thread, once a vsync: the newest snapshot, drawn when what it shows changed. */
    private fun renderOnce() {
        val b = battle
        var buffer: ByteBuffer? = null
        if (b != null) {
            bagPanel.prepare(b) // BAG v1: its art loads on its own thread before the Bag first opens
            val slot = Gen3Native.snapshotAcquire()
            if (slot >= 0) buffer = slots[slot] ?: Gen3Native.snapshotBuffer(slot)?.also { slots[slot] = it }
        }
        if (buffer != null) {
            val flags = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN).getInt(Snapshot.OFF_FLAGS)
            mirroring = flags and Snapshot.FLAG_MIRROR != 0
            holding = flags and Snapshot.FLAG_HOLD != 0
        } else if (b == null) {
            mirroring = false
            holding = false
        }
        if (mirroring && b != null) {
            renderMirror(b, buffer)
            return
        }
        if (mirrorShown) {
            bagPanel.reset() // BAG v1
            // Back from a menu: the last mirrored frame stays until the battle's next screen is steady (never the
            // screen from before the menu, never a cleared one in between).
            mirrorShown = false
            shown = null
            candidate = null
            candidateCount = 0
            afterMirror = true
            redraw = true
        }
        if (b?.assets != null) renderFromAssets(b, buffer) else renderLive(buffer)
    }

    // ---- A full-screen menu, mirrored whole (the game's own frame) --------------------------------------------------

    private var mirroring = false
    /** The top holds its picture (a menu opening or closing): the bottom is never cleared meanwhile. */
    private var holding = false
    private var mirrorShown = false
    private var afterMirror = false
    private val mirrorFrame = Bitmap.createBitmap(Snapshot.BAND_WIDTH, Snapshot.BAND_MAX_ROWS, Bitmap.Config.ARGB_8888)
    private val party = com.khumam.gbaduo.gen3.party.PartyScreen() // PARTY v1
    private var mirrorPadding = Color.BLACK
    private val bagPanel = com.khumam.gbaduo.gen3.bag.BagPanel() // BAG v1

    /**
     * The game's whole frame at the biggest whole scale that fits, centred, the gap around it in one colour from the
     * game's palette RAM (the menu screen's own [MenuScreens.callbacks] entry, as the game shows it now, so it fades with
     * the frame); kept as it was while the game is on a screen that names none (a setup or the way back home).
     */
    private fun renderMirror(battle: Gen3Battle, buffer: ByteBuffer?) {
        // ---- PARTY v1 (gen3/party/PartyScreen.kt): the party menu rebuilt at scale 6 while it chooses; else the mirror.
        if (party.render(battle, buffer, redraw) { draw -> synchronized(lock) { surface?.let { party.paint(it, draw) } } }) {
            mirrorShown = true
            redraw = false
            clear = false
            return
        }
        // BAG v1 (gen3/bag): the Bag's item list rebuilt at scale 6 instead of the mirrored frame.
        if (bagPanel.update(battle, buffer)) {
            if (bagPanel.dirty || redraw) synchronized(lock) { surface?.let { bagPanel.drawTo(it, surfaceWidth, surfaceHeight) } }
            mirrorShown = true
            redraw = false
            clear = false
            return
        }
        if (buffer != null) {
            val view = buffer.duplicate()
            view.position(Snapshot.OFF_BAND)
            view.limit(Snapshot.OFF_BAND + Snapshot.BAND_WIDTH * Snapshot.BAND_MAX_ROWS * 4)
            mirrorFrame.copyPixelsFromBuffer(view.slice())
            val index = battle.mirrorPadding(buffer)
            if (index in 0 until Snapshot.PALETTE_SIZE / 2) {
                val c = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN).getShort(Snapshot.OFF_PALETTE + index * 2).toInt()
                mirrorPadding = gbaColor(c)
            }
        } else if (!redraw) {
            return
        }
        synchronized(lock) {
            val s = surface ?: return
            val canvas = try {
                s.lockHardwareCanvas()
            } catch (e: IllegalStateException) {
                return
            } catch (e: IllegalArgumentException) {
                return
            }
            try {
                canvas.drawColor(mirrorPadding, PorterDuff.Mode.SRC)
                // As big as fits (not a whole-number scale): on the 4:3 screen it fills the width, the padding
                // only above and below.
                val scale = minOf(surfaceWidth.toFloat() / Snapshot.BAND_WIDTH, surfaceHeight.toFloat() / Snapshot.BAND_MAX_ROWS)
                val w = Math.round(Snapshot.BAND_WIDTH * scale)
                val h = Math.round(Snapshot.BAND_MAX_ROWS * scale)
                val x = (surfaceWidth - w) / 2
                val y = (surfaceHeight - h) / 2
                blit(canvas, mirrorFrame, 0, 0, Snapshot.BAND_WIDTH, Snapshot.BAND_MAX_ROWS, x, y, x + w, y + h)
            } finally {
                s.unlockCanvasAndPost(canvas)
            }
        }
        mirrorShown = true
        redraw = false
        clear = false
    }

    // ---- From the game's own art, preloaded (FR / LG / Emerald) ------------------------------------------------

    private var builder: BattleBandBuilder? = null
    private var builderFor: Gen3Battle? = null
    private var shown: BandState? = null
    private var candidate: BandState? = null
    private var candidateCount = 0
    private var lastCommands: BandState? = null
    private var screen: BattleScreen? = null
    private var screenFor: BattleWindows? = null
    /** The whole battle picture in GBA pixels, drawn at [Gen3BattleLayout.SCALE]. */
    private val screenBitmap = Bitmap.createBitmap(Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT, Bitmap.Config.ARGB_8888)
    private val stateBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)
    /** The command screen's band as the game last showed it: the dimmed commands, the level-up stats' frame. */
    private val commandsBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)

    /**
     * The battle's state from the newest snapshot, through a steadiness filter: a change of screen (message, commands,
     * moves, or the battle starting or ending) must hold for two snapshots, so a frame in between never shows; within
     * a screen (the message printing on, the cursor moving) a change shows at once. Drawn only when it changed.
     */
    private fun renderFromAssets(battle: Gen3Battle, buffer: ByteBuffer?) {
        if (builderFor !== battle) {
            builder = battle.newBandBuilder()
            builderFor = battle
            shown = null
            candidate = null
            lastCommands = null
            redraw = true
        }
        // MENU FADE (gen3/MenuFade.kt; the party and Bag screens fade their own pictures the same way): on the way into
        // or out of the Bag or the party screen the battle UI fades with the game frame by frame (the commands as the
        // player left them), never the empty message box the battle has meanwhile.
        if (buffer != null && battle.inMenuTransition(buffer)) {
            val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
            val picture = shown ?: lastCommands
            if (picture == null || (fade == fadeShown && !redraw)) return
            drawState(picture, fade)
            redraw = false
            clear = false
            return
        } else if (buffer != null) {
            val state = battle.bandState(buffer)
            if (!afterMirror && state?.mode == shown?.mode && (state == null) == (shown == null)) {
                candidate = state
                candidateCount = SCREEN_CHANGE_SNAPSHOTS
            } else if (state?.mode == candidate?.mode && (state == null) == (candidate == null) && candidateCount > 0) {
                candidate = state
                candidateCount++
            } else {
                candidate = state
                candidateCount = 1
            }
        }
        if (afterMirror) {
            if (candidateCount < SCREEN_CHANGE_SNAPSHOTS) return // the mirrored frame stays meanwhile
            afterMirror = false
        }
        val next = if (candidateCount >= SCREEN_CHANGE_SNAPSHOTS) candidate else shown
        // ---- OVERWORLD PARTY (gen3/party/PartyScreen.kt): outside the battle scene the idle party, faded with the game,
        // (false: no Pokémon yet, black).
        if (next == null && party.renderIdle(battle, buffer, redraw) { draw -> synchronized(lock) { surface?.let { party.paint(it, draw) } } }) {
            shown = null
            redraw = false
            clear = false
            fadeShown = MenuFade.CLEAR
            return
        } else {
            party.idleHidden() // OVERWORLD PARTY: the bottom screen shows something else from here
        }
        if (next == null && holding) {
            // A menu's way in or out. Outside a battle the black screen, under the game's fade (MENU FADE). In a
            // battle what shows stays until the hold ends.
            if (shown == null && buffer != null) {
                val fade = battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR
                if (fade != fadeShown || redraw) {
                    present(null, fade)
                    redraw = false
                    clear = fade.level == 0
                }
            }
            return
        }
        // Once in a fade (MENU FADE), the picture follows the game's fade until it is clear, whatever the battle's
        // controller says meanwhile.
        // OVERWORLD PARTY: and in a battle from its scene (its fade in and its fade out at the end, back to the idle party).
        var fade = if ((fadeShown.level > 0 || next != null) && buffer != null) {
            // (in a battle only a fade of all the palettes: not a move's animation)
            battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade, allPalettes = next != null) } ?: MenuFade.CLEAR
        } else {
            fadeShown
        }
        // Between two fades (FR's battle end: a fast fade out, then a normal one) the game's fade reads clear for a
        // snapshot or two while the screen stays dark: a black picture stays black that long.
        if (fadeShown.level >= MenuFade.FULL - 1 && fade.level == 0 && darkGap < DARK_GAP_SNAPSHOTS) {
            fade = fadeShown
            darkGap++
        } else {
            darkGap = 0
        }
        if (fade != fadeShown) redraw = true
        if (next == shown && !redraw) return
        if (next == null && shown == null && clear && !redraw) return
        drawState(next, fade)
        shown = next
        redraw = false
        clear = next == null && fade.level == 0
    }

    private fun screenFor(windows: BattleWindows): BattleScreen =
        screen?.takeIf { screenFor === windows } ?: BattleScreen(windows).also { screen = it; screenFor = windows }

    private fun drawState(state: BandState?, fade: MenuFade = MenuFade.CLEAR) {
        val builder = builder ?: return
        val game = battle?.game ?: return
        var backdrop = Color.TRANSPARENT
        if (state != null) {
            builder.build(state).copyInto(stateBand)
            if (state.mode == BattleMode.ACTION) lastCommands = state
            // The commands as the game last showed them (the cursor where the player left it); before the first
            // command screen of the battle, as it will show them.
            val commands = lastCommands?.takeIf { it.frameType == state.frameType } ?: BandState(BattleMode.ACTION, state.frameType)
            builder.build(commands).copyInto(commandsBand)
            val picture = screenFor(game.windows).compose(state.mode, builder.backdrop, stateBand, commandsBand, builder, state)
            screenBitmap.setPixels(picture, 0, Gen3BattleLayout.WIDTH, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT)
            backdrop = builder.backdrop
        } else {
            lastCommands = null
        }
        present(if (state != null) backdrop else null, fade)
    }

    /** The game's fade the bottom screen was last drawn with (MENU FADE). */
    private var fadeShown = MenuFade.CLEAR
    private var darkGap = 0

    /**
     * The battle picture at [Gen3BattleLayout.SCALE] (as big as fits elsewhere), centred on [backdrop]; null: black;
     * [fade] laid over it all.
     */
    private fun present(backdrop: Int?, fade: MenuFade = MenuFade.CLEAR) {
        fadeShown = fade
        synchronized(lock) {
            val s = surface ?: return
            val canvas = try {
                s.lockHardwareCanvas()
            } catch (e: IllegalStateException) {
                return
            } catch (e: IllegalArgumentException) {
                return
            }
            try {
                canvas.drawColor(Color.BLACK, PorterDuff.Mode.SRC)
                if (backdrop != null) {
                    canvas.drawColor(backdrop)
                    val scale = minOf(surfaceWidth / Gen3BattleLayout.WIDTH, surfaceHeight / Gen3BattleLayout.HEIGHT).coerceAtLeast(1)
                    val w = Gen3BattleLayout.WIDTH * scale
                    val h = Gen3BattleLayout.HEIGHT * scale
                    val x = (surfaceWidth - w) / 2
                    val y = (surfaceHeight - h) / 2
                    blit(canvas, screenBitmap, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT, x, y, x + w, y + h)
                }
                fade.paint(canvas)
            } finally {
                s.unlockCanvasAndPost(canvas)
            }
        }
    }

    // ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

    private val liveBand = IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS)
    /** The band as it last showed the command menu this battle: the dimmed menu while the battle talks. */
    private var menuCopy: IntArray? = null

    private fun renderLive(buffer: ByteBuffer?) {
        var fresh = false
        afterMirror = false
        if (battle != null) {
            if (buffer != null) {
                takeBand(buffer)
                mode = battle?.mode(buffer)
                keepMenuCopy()
                fresh = true
            }
        } else {
            bandRows = 0
        }
        val b = band
        val game = battle?.game
        val m = mode
        val showing = bandRows >= BandWindow.BAND_ROWS && b != null && game != null && m != null
        if (!fresh && !redraw) return
        if (!showing && clear && !redraw) return
        var backdrop: Int? = null
        if (showing) {
            b!!.getPixels(liveBand, 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
            backdrop = liveBand[0] // the band's own backdrop
            val picture = screenFor(game!!.windows).compose(m!!, backdrop, liveBand, menuCopy, null, null)
            screenBitmap.setPixels(picture, 0, Gen3BattleLayout.WIDTH, 0, 0, Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT)
        }
        present(backdrop)
        redraw = false
        clear = !showing
    }

    private fun blit(
        c: android.graphics.Canvas, b: Bitmap,
        sl: Int, st: Int, sr: Int, sb: Int, dl: Int, dt: Int, dr: Int, db: Int, mirror: Boolean = false,
    ) {
        if (sr <= sl || sb <= st || dr <= dl || db <= dt) return
        src.set(sl, st, sr, sb)
        dst.set(dl, dt, dr, db)
        if (mirror) {
            c.save()
            c.scale(-1f, 1f, (dl + dr) / 2f, 0f)
            c.drawBitmap(b, src, dst, pixels)
            c.restore()
        } else {
            c.drawBitmap(b, src, dst, pixels)
        }
    }

    /** Render thread: keeps the command menu as the game last drew it; forgets it when the battle ends. */
    private fun keepMenuCopy() {
        val b = band
        if (bandRows < BandWindow.BAND_ROWS || b == null) {
            menuCopy = null
            return
        }
        if (mode != BattleMode.ACTION) return
        val copy = menuCopy ?: IntArray(BattleBandBuilder.WIDTH * BattleBandBuilder.ROWS).also { menuCopy = it }
        b.getPixels(copy, 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
    }

    /** Copies the band (the game's own pixels of its text box and menus) out of a snapshot slot. */
    private fun takeBand(slot: ByteBuffer) {
        val rows = slot.duplicate().order(java.nio.ByteOrder.LITTLE_ENDIAN).getInt(Snapshot.OFF_BAND_ROWS)
            .coerceIn(0, Snapshot.BAND_MAX_ROWS)
        bandRows = rows
        if (rows == 0) return
        var b = band
        if (b == null || b.height != rows) {
            b?.recycle()
            b = Bitmap.createBitmap(Snapshot.BAND_WIDTH, rows, Bitmap.Config.ARGB_8888)
            band = b
        }
        val view = slot.duplicate()
        view.position(Snapshot.OFF_BAND)
        view.limit(Snapshot.OFF_BAND + Snapshot.BAND_WIDTH * rows * 4)
        b.copyPixelsFromBuffer(view.slice())
    }

    private companion object {
        /** A GBA colour (BGR555) as the frame shows it (mGBA widens each 5-bit channel as x << 3 | x >> 2). */
        fun gbaColor(c: Int): Int {
            fun wide(x: Int) = (x shl 3) or (x shr 2)
            return Color.rgb(wide(c and 0x1F), wide((c shr 5) and 0x1F), wide((c shr 10) and 0x1F))
        }

        /** Snapshots in a row a new screen (or the battle starting or ending) must hold before it shows. */
        const val SCREEN_CHANGE_SNAPSHOTS = 2

        /** How long a black picture stays black while the game's fade reads clear between two fades. */
        const val DARK_GAP_SNAPSHOTS = 20
    }
}
