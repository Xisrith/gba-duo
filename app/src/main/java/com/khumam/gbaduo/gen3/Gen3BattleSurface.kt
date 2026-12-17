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
 * It shows the game's own art, never a redrawing of it: the text box and command menus are the pixels the game drew
 * (the band cut off the top screen), so the player's window frame choice, the font and every animation are the
 * game's. The player's normal buttons drive the real game. Sharp pixels at the biggest whole scale that fits.
 *
 * Transparent outside a battle: the companion screen beneath shows through.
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
    private val fillPaint = Paint()
    private val dimPaint = Paint()
    /** The band as it last showed the command menu this battle: the dimmed menu while the battle talks. */
    private var menuCopy: Bitmap? = null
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
        setZOrderOnTop(true)
        holder.setFormat(PixelFormat.TRANSLUCENT)
        holder.addCallback(this)
        handler.post { choreographer = Choreographer.getInstance() }
    }

    override fun surfaceCreated(holder: SurfaceHolder) = Unit

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        synchronized(lock) {
            surface = holder.surface
            surfaceWidth = width
            surfaceHeight = height
        }
        redraw = true
        if (!running) {
            running = true
            handler.post { choreographer?.postFrameCallback(frame) }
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
    private var mirrorPadding = Color.BLACK
    private val bagPanel = com.khumam.gbaduo.gen3.bag.BagPanel() // BAG v1

    /**
     * The game's whole frame at the biggest whole scale that fits, centred, the gap around it in one colour from the
     * game's palette RAM (the menu screen's own [MenuScreens.callbacks] entry, as the game shows it now, so it fades with
     * the frame); kept as it was while the game is on a screen that names none (a setup or the way back home).
     */
    private fun renderMirror(battle: Gen3Battle, buffer: ByteBuffer?) {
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
    private val assetBand = Bitmap.createBitmap(BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS, Bitmap.Config.ARGB_8888)
    private val assetMenu = Bitmap.createBitmap(BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS, Bitmap.Config.ARGB_8888)
    private var hasMenu = false
    /** The command screen's band, for the command box's frame around the level-up stats. */
    private val assetCommands = Bitmap.createBitmap(BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS, Bitmap.Config.ARGB_8888)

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
            hasMenu = false
            redraw = true
        }
        // On the way into or out of the Bag or the party screen: what shows stays (the commands going in, the menu's
        // last frame coming back), never the empty message box the battle has meanwhile.
        if (buffer != null && battle.inMenuTransition(buffer)) {
            if (!redraw) return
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
        if (next == null && holding) return // a menu's way in or out: what shows stays until the hold ends
        if (next == shown && !redraw) return
        if (next == null && shown == null && clear && !redraw) return
        drawState(next)
        shown = next
        redraw = false
        clear = next == null
    }

    private fun drawState(state: BandState?) {
        val builder = builder ?: return
        val game = battle?.game ?: return
        if (state != null) {
            assetBand.setPixels(builder.build(state), 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
            if (state.mode == BattleMode.ACTION) lastCommands = state
            val commands = lastCommands
            if (state.mode == BattleMode.MESSAGE && commands != null) {
                assetMenu.setPixels(builder.build(commands), 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
                hasMenu = true
            }
            if (state.mode == BattleMode.LEVEL_UP) {
                val frame = BandState(BattleMode.ACTION, state.frameType)
                assetCommands.setPixels(builder.build(frame), 0, BattleBandBuilder.WIDTH, 0, 0, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
            }
        } else {
            lastCommands = null
            hasMenu = false
        }
        shownState = state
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
                canvas.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR)
                if (state != null) {
                    val backdrop = builder.backdrop
                    canvas.drawColor(backdrop)
                    for (d in Gen3BattleLayout.layout(state.mode, game.windows, surfaceWidth, surfaceHeight)) {
                        if (d.content == WindowContent.LEVEL_UP) {
                            drawWindow(canvas, assetCommands, d)
                        } else if (!d.dimmedCopy) {
                            drawWindow(canvas, assetBand, d)
                        } else if (hasMenu) {
                            drawWindow(canvas, assetMenu, d)
                            dimPaint.color = Color.argb(DIM_ALPHA, Color.red(backdrop), Color.green(backdrop), Color.blue(backdrop))
                            canvas.drawRect(d.left.toFloat(), d.top.toFloat(), d.right.toFloat(), d.bottom.toFloat(), dimPaint)
                        }
                    }
                }
            } finally {
                s.unlockCanvasAndPost(canvas)
            }
        }
    }

    // ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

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
        val showing = bandRows > 0
        if (!fresh && !redraw) return
        if (!showing && clear && !redraw) return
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
                canvas.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR)
                val b = band
                val game = battle?.game
                if (showing && b != null && game != null && bandRows >= BandWindow.BAND_ROWS) {
                    val backdrop = b.getPixel(0, 0) // the band's own backdrop
                    canvas.drawColor(backdrop)
                    mode?.let { m ->
                        for (d in Gen3BattleLayout.layout(m, game.windows, surfaceWidth, surfaceHeight)) {
                            if (!d.dimmedCopy) {
                                drawWindow(canvas, b, d)
                                continue
                            }
                            val copy = menuCopy ?: continue // no command menu seen yet this battle
                            drawWindow(canvas, copy, d)
                            dimPaint.color = Color.argb(DIM_ALPHA, Color.red(backdrop), Color.green(backdrop), Color.blue(backdrop))
                            canvas.drawRect(d.left.toFloat(), d.top.toFloat(), d.right.toFloat(), d.bottom.toFloat(), dimPaint)
                        }
                    }
                }
            } finally {
                s.unlockCanvasAndPost(canvas)
            }
        }
        redraw = false
        clear = !showing
    }

    /**
     * One of the game's windows, rebuilt at [d]'s size from its pixels in the band: the frame's corners at the frame
     * scale, its edges stretched along the new sides, the inside filled with its own colour, and the text and cursor
     * the game drew placed inside at the content scale (left, vertically centred).
     */
    private fun drawWindow(c: android.graphics.Canvas, b: Bitmap, d: WindowDraw) {
        val w = d.source
        val fs = d.frameScale
        val bx = w.borderX * fs
        val bt = w.borderTop * fs
        val bb = w.borderBottom * fs
        val rows = BandWindow.BAND_ROWS
        val l = w.left
        val r = w.right
        // The edges are sampled mid-side (a frame is the same all along its sides, but corners can be rounded:
        // Emerald's and Ruby's message panel is).
        val edgeX = (w.interiorLeft + w.interiorRight) / 2
        val edgeY = rows / 2

        // Left side: corner, edge, corner.
        blit(c, b, l, 0, l + w.borderX, w.borderTop, d.left, d.top, d.left + bx, d.top + bt)
        blit(c, b, l, edgeY, l + w.borderX, edgeY + 1, d.left, d.top + bt, d.left + bx, d.bottom - bb)
        blit(c, b, l, rows - w.borderBottom, l + w.borderX, rows, d.left, d.bottom - bb, d.left + bx, d.bottom)
        // Right side: the band's own, or the left one mirrored where another window covers it.
        val rx = if (w.mirrorRight) l else r - w.borderX
        val mirror = w.mirrorRight
        blit(c, b, rx, 0, rx + w.borderX, w.borderTop, d.right - bx, d.top, d.right, d.top + bt, mirror)
        blit(c, b, rx, edgeY, rx + w.borderX, edgeY + 1, d.right - bx, d.top + bt, d.right, d.bottom - bb, mirror)
        blit(c, b, rx, rows - w.borderBottom, rx + w.borderX, rows, d.right - bx, d.bottom - bb, d.right, d.bottom, mirror)
        // Top and bottom edges.
        blit(c, b, edgeX, 0, edgeX + 1, w.borderTop, d.left + bx, d.top, d.right - bx, d.top + bt)
        blit(c, b, edgeX, rows - w.borderBottom, edgeX + 1, rows, d.left + bx, d.bottom - bb, d.right - bx, d.bottom)

        // The inside: its own colour, then the game's text and cursor.
        val insideL = d.left + bx
        val insideT = d.top + bt
        val insideR = d.right - bx
        val insideB = d.bottom - bb
        fillPaint.color = b.getPixel(edgeX, w.interiorTop + 1)
        c.drawRect(insideL.toFloat(), insideT.toFloat(), insideR.toFloat(), insideB.toFloat(), fillPaint)
        if (d.content != WindowContent.BAND) {
            drawOwnContent(c, d, insideL, insideT, insideR, insideB)
            return
        }
        // The game's text and cursor, less a thin rim (an inside's corners can be rounded into the frame).
        val sl = w.interiorLeft + CONTENT_RIM
        val st = w.interiorTop + CONTENT_RIM
        val sr = w.interiorRight - CONTENT_RIM
        val sb = w.interiorBottom - CONTENT_RIM
        val cw = (sr - sl) * d.contentScale
        val ch = (sb - st) * d.contentScale
        val cx = insideL + CONTENT_RIM * d.contentScale
        val cy = insideT + ((insideB - insideT) - ch) / 2
        c.save()
        c.clipRect(insideL, insideT, insideR, insideB)
        blit(c, b, sl, st, sr, sb, cx, cy, cx + cw, cy + ch)
        c.restore()
    }

    private var shownState: BandState? = null // the state drawOwnContent lays out (set by drawState)
    private var blockBitmap: Bitmap? = null

    /**
     * The bottom screen's own layout inside a window, in the game's font, scaled up whole: the top box's two lines
     * (at the frame's scale, a step smaller for a move description that needs it to fit), the move grid or the
     * level-up stats (as big as fits, up to the command menu's scale).
     */
    private fun drawOwnContent(c: android.graphics.Canvas, d: WindowDraw, l: Int, t: Int, r: Int, b: Int) {
        val state = shownState ?: return
        val builder = builder ?: return
        val w = r - l
        val h = b - t
        val (scale, block) = when (d.content) {
            WindowContent.TOP_TEXT -> {
                var s = d.contentScale
                if (state.mode == BattleMode.MOVES) {
                    while (s > MIN_TEXT_SCALE && builder.topLineCount(state, w / s) > BattleBandBuilder.TOP_LINES) s--
                }
                s to builder.topText(state, w / s, h / s)
            }
            WindowContent.MOVES -> {
                val (nw, nh) = builder.movesSize(state)
                val s = minOf(MAX_GRID_SCALE, w / nw.coerceAtLeast(1), h / nh.coerceAtLeast(1)).coerceAtLeast(1)
                s to builder.moves(state, w / s, h / s)
            }
            WindowContent.LEVEL_UP -> {
                val (nw, nh) = builder.levelUpSize()
                val s = minOf(MAX_GRID_SCALE, w / nw.coerceAtLeast(1), h / nh.coerceAtLeast(1)).coerceAtLeast(1)
                s to builder.levelUpPanel(state, w / s, h / s)
            }
            WindowContent.BAND -> return
        }
        var bitmap = blockBitmap
        if (bitmap == null || bitmap.width != block.width || bitmap.height != block.height) {
            bitmap?.recycle()
            bitmap = Bitmap.createBitmap(block.width.coerceAtLeast(1), block.height.coerceAtLeast(1), Bitmap.Config.ARGB_8888)
            blockBitmap = bitmap
        }
        bitmap.setPixels(block.pixels, 0, block.width, 0, 0, block.width, block.height)
        val x = l + (w - block.width * scale) / 2
        val y = t + (h - block.height * scale) / 2
        blit(c, bitmap, 0, 0, block.width, block.height, x, y, x + block.width * scale, y + block.height * scale)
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
        if (bandRows == 0 || b == null) {
            menuCopy?.recycle()
            menuCopy = null
            return
        }
        if (mode != BattleMode.ACTION) return
        val copy = menuCopy?.takeIf { it.height == b.height } ?: Bitmap.createBitmap(b.width, b.height, Bitmap.Config.ARGB_8888).also {
            menuCopy?.recycle()
            menuCopy = it
        }
        android.graphics.Canvas(copy).drawBitmap(b, 0f, 0f, null)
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

        /** Band pixels trimmed off each side of a window's inside before it is scaled up. */
        const val CONTENT_RIM = 2

        /** How much of the backdrop goes over the dimmed command menu (0..255). */
        const val DIM_ALPHA = 150

        /** Snapshots in a row a new screen (or the battle starting or ending) must hold before it shows. */
        const val SCREEN_CHANGE_SNAPSHOTS = 2

        /** The smallest scale a move description shrinks to so it fits two lines. */
        const val MIN_TEXT_SCALE = 3

        /** The move grid's biggest scale (the command menu's). */
        const val MAX_GRID_SCALE = 8
    }
}
