package com.khumam.gbaduo.emu

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.view.View
import java.nio.ByteBuffer

/**
 * The band game.lua's `split()` cuts off the bottom of the game's frame (a battle's text box), shown live on the
 * companion screen, above the pack's own layout. Sharp pixels at the biggest whole scale that fits the width.
 *
 * [show] and [offer] are called on the emu thread; drawing happens on the UI thread. While no band is shown the view
 * takes no room.
 */
class SplitBandView(context: Context) : View(context) {

    private val lock = Any()
    private var bitmap: Bitmap? = null // guarded by [lock]
    private val paint = Paint().apply { isFilterBitmap = false }
    private val src = Rect()
    private val dst = Rect()

    /** Rows of the band now shown; 0 = none. Read on the UI thread for the layout. */
    @Volatile private var bandRows = 0

    init {
        setBackgroundColor(Color.BLACK)
        visibility = GONE
    }

    /** Emu thread: a band of [rows] rows from now on (0: none). */
    fun show(rows: Int) {
        if (rows == bandRows) return
        bandRows = rows
        post {
            visibility = if (bandRows > 0) VISIBLE else GONE
            requestLayout()
            invalidate()
        }
    }

    /** Emu thread: a new band, the first [rows] rows of [band] (240 px wide, RGBA bytes). */
    fun offer(band: ByteBuffer, rows: Int) {
        if (rows <= 0) return
        synchronized(lock) {
            var b = bitmap
            if (b == null || b.height != rows) {
                b?.recycle()
                b = Bitmap.createBitmap(BAND_WIDTH, rows, Bitmap.Config.ARGB_8888)
                bitmap = b
            }
            val view = band.duplicate()
            view.position(0)
            view.limit(BAND_WIDTH * rows * 4)
            b.copyPixelsFromBuffer(view)
        }
        postInvalidateOnAnimation()
    }

    /** The whole scale the band is drawn at in a view [width] px wide, at most [maxHeight] px tall. */
    private fun scaleFor(width: Int, maxHeight: Int, rows: Int): Int {
        if (rows <= 0) return 0
        val byWidth = width / BAND_WIDTH
        val byHeight = if (maxHeight > 0) maxHeight / rows else byWidth
        return minOf(byWidth, byHeight).coerceAtLeast(1)
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val width = MeasureSpec.getSize(widthMeasureSpec)
        val rows = bandRows
        val parentHeight = (parent as? View)?.height ?: 0
        val maxHeight = (parentHeight * MAX_SHARE).toInt()
        val height = rows * scaleFor(width, maxHeight, rows)
        setMeasuredDimension(width, height)
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        synchronized(lock) {
            val b = bitmap ?: return
            val scale = scaleFor(width, height, b.height)
            val w = BAND_WIDTH * scale
            val h = b.height * scale
            val left = (width - w) / 2
            val top = (height - h) / 2
            src.set(0, 0, b.width, b.height)
            dst.set(left, top, left + w, top + h)
            canvas.drawBitmap(b, src, dst, paint)
        }
    }

    private companion object {
        const val BAND_WIDTH = 240
        /** The band never takes more than this share of the companion screen's height. */
        const val MAX_SHARE = 0.45f
    }
}
