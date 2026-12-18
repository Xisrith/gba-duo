package com.khumam.gbaduo.screens

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.PixelFormat
import android.graphics.PorterDuff
import android.os.Handler
import android.os.HandlerThread
import android.os.Process
import android.view.Choreographer
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import com.khumam.gbaduo.frontend.BottomPainter
import com.khumam.gbaduo.frontend.BottomTarget
import com.khumam.gbaduo.frontend.FrontendSession

/**
 * The bottom screen's picture: one opaque surface, drawn on its own render thread once a vsync by the frontend's
 * [BottomPainter], so the app's main thread (which also delivers the controller's buttons to the game) does nothing per
 * frame. Black until the frontend has a painter, and for good when it has none. [scale]: bottom pixels per GBA pixel
 * ([ScreenProfile.bottomScale]), passed on to the painter.
 */
class BottomSurface(context: Context, private val scale: Int) : SurfaceView(context), SurfaceHolder.Callback {

    private val thread = HandlerThread("bottom-screen", Process.THREAD_PRIORITY_DISPLAY).apply { start() }
    private val handler = Handler(thread.looper)
    private val lock = Any()
    private var surface: Surface? = null // guarded by [lock]
    @Volatile private var surfaceWidth = 0
    @Volatile private var surfaceHeight = 0
    @Volatile private var running = false
    @Volatile private var resized = false
    @Volatile private var session: FrontendSession? = null

    // Render thread only.
    private var choreographer: Choreographer? = null
    private var painter: BottomPainter? = null
    private var painterFor: FrontendSession? = null

    private val target = BottomTarget { block ->
        synchronized(lock) {
            val s = surface ?: return@BottomTarget false
            draw(s, block)
        }
    }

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

    /** Any thread, once the game is loaded: [session] draws this screen from now on (its painter, if it has one). */
    fun show(session: FrontendSession) {
        this.session = session
        startDrawing()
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
                draw(holder.surface) { it.drawColor(Color.BLACK, PorterDuff.Mode.SRC) }
            }
        }
        resized = true
        startDrawing()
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

    /** Once there is both a surface and a session: the vsync loop, unless it already runs. */
    private fun startDrawing() {
        handler.post {
            if (running || session == null || synchronized(lock) { surface } == null) return@post
            running = true
            choreographer?.removeFrameCallback(frame) // one left from before the surface went away
            choreographer?.postFrameCallback(frame)
        }
    }

    /** Render thread, once a vsync. */
    private fun renderOnce() {
        val s = session ?: return
        if (painterFor !== s) {
            painterFor = s
            painter = s.newBottomPainter()
            resized = true
        }
        val p = painter ?: run {
            running = false // nothing to draw: the screen stays black
            return
        }
        if (resized) {
            resized = false
            p.resize(surfaceWidth, surfaceHeight, scale)
        }
        p.frame(target)
    }

    /** Under [lock]: [block] on the whole of [s], shown; false when the surface is gone or busy. */
    private fun draw(s: Surface, block: (Canvas) -> Unit): Boolean {
        val canvas = try {
            s.lockHardwareCanvas()
        } catch (e: IllegalStateException) {
            return false
        } catch (e: IllegalArgumentException) {
            return false
        }
        try {
            block(canvas)
        } finally {
            s.unlockCanvasAndPost(canvas)
        }
        return true
    }
}
