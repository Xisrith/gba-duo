package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.gen3.Gen3BattleLayout.HEIGHT
import com.khumam.gbaduo.gen3.Gen3BattleLayout.WIDTH

/**
 * The bottom screen's battle picture, composed in GBA pixels ([Gen3BattleLayout.WIDTH] x [Gen3BattleLayout.HEIGHT])
 * and shown whole at the bottom scale: every frame, glyph and button at the top screen's own pixel size.
 * The text box wears the game's frame from the band (corners as they are, edges repeated tile by tile along the new
 * sides) around two lines in the game's font ([BattleBandBuilder.topText]); the buttons below are [BattleButtons].
 */
class BattleScreen(private val windows: BattleWindows) {

    /** ARGB, [Gen3BattleLayout.WIDTH] x [Gen3BattleLayout.HEIGHT] (a shared buffer: valid until the next call). */
    val pixels = IntArray(WIDTH * HEIGHT)

    private val top = Gen3BattleLayout.topBox(windows)
    private val lower = Gen3BattleLayout.lowerArea(windows)
    private val cells = Gen3BattleLayout.cells(windows)

    /**
     * The picture for [state] from the game's art: [band] the current screen's band (240 x 48, ARGB), [commands] the
     * command screen's band (the text box's frame on the move screen, the level-up stats' frame). [prompt]: what the
     * text box shows on the move screen (the command screen's state: the game's prompt).
     */
    fun compose(state: BandState, backdrop: Int, band: IntArray, commands: IntArray, builder: BattleBandBuilder,
                prompt: BandState?): IntArray {
        pixels.fill(backdrop)
        val (src, win) = when (state.mode) {
            BattleMode.ACTION -> band to windows.messageBeside
            BattleMode.MOVES -> commands to windows.messageBeside
            BattleMode.MESSAGE, BattleMode.LEVEL_UP -> band to windows.messageAlone
        }
        val box = WindowDraw(win, top.left, top.top, top.right, top.bottom)
        frame(src, box)
        val text = builder.topText(if (state.mode == BattleMode.MOVES) prompt ?: state else state,
            box.insideRight - box.insideLeft, box.insideBottom - box.insideTop)
        put(text.pixels, text.width, 0, 0, text.width, text.height, box.insideLeft, box.insideTop, box)
        val buttons = builder.buttons
        when (state.mode) {
            BattleMode.ACTION -> for (i in 0 until 4) buttons.command(pixels, WIDTH, cells[i], i, i == state.actionCursor)
            BattleMode.MOVES -> for (i in 0 until 4) buttons.move(pixels, WIDTH, cells[i], state, i, i == state.moveCursor)
            // The commands stay in place, dimmed, while the battle talks: the screen doesn't jump between turns.
            BattleMode.MESSAGE -> {
                for (i in 0 until 4) buttons.command(pixels, WIDTH, cells[i], i, false)
                dim(lower, backdrop)
            }
            // The level-up stats over the whole grid, in the command box's frame.
            BattleMode.LEVEL_UP -> {
                val d = WindowDraw(windows.actions, lower.left, lower.top, lower.right, lower.bottom)
                frame(commands, d)
                val panel = builder.levelUpPanel(state, d.insideRight - d.insideLeft, d.insideBottom - d.insideTop)
                put(panel.pixels, panel.width, 0, 0, panel.width, panel.height, d.insideLeft, d.insideTop, d)
            }
        }
        return pixels
    }

    /**
     * Ruby / Sapphire: the game's own windows from [band] ([commands]: the command screen's band as the game last drew
     * it, null when there is none: that window is left out), each inside as the game drew it.
     */
    fun composeLive(mode: BattleMode, backdrop: Int, band: IntArray, commands: IntArray?): IntArray {
        pixels.fill(backdrop)
        for (d in Gen3BattleLayout.live(mode, windows)) {
            val src = if (d.fromCommands) commands ?: continue else band
            frame(src, d)
            bandInside(src, d)
            if (d.dimmed) dim(Box(d.left, d.top, d.right, d.bottom), backdrop)
        }
        return pixels
    }

    /** [d]'s frame from its window in [src], and its inside filled with the window's own colour. */
    private fun frame(src: IntArray, d: WindowDraw) {
        val w = d.source
        val rows = BandWindow.BAND_ROWS
        val dw = d.right - d.left
        val dh = d.bottom - d.top
        // A whole tile of each edge, well inside the window (frames are tiles: their edges repeat every 8 pixels).
        val edgeX = (w.interiorLeft + w.interiorRight) / 2 / TILE * TILE
        val edgeY = rows / 2 / TILE * TILE
        for (y in 0 until dh) {
            val sy = when {
                y < w.borderTop -> y
                y >= dh - w.borderBottom -> rows - (dh - y)
                else -> -1
            }
            for (x in 0 until dw) {
                val sx = when {
                    x < w.borderX -> w.left + x
                    x >= dw - w.borderX -> if (w.mirrorRight) w.left + (dw - 1 - x) else w.right - (dw - x)
                    else -> -1
                }
                if (sx < 0 && sy < 0) continue
                val px = if (sx >= 0) sx else edgeX + (w.left + x) % TILE
                val py = if (sy >= 0) sy else edgeY + y % TILE
                pixels[(d.top + y) * WIDTH + d.left + x] = src[py * BattleBandBuilder.WIDTH + px]
            }
        }
        fill(d.insideLeft, d.insideTop, d.insideRight, d.insideBottom,
            src[(w.interiorTop + 1) * BattleBandBuilder.WIDTH + (w.interiorLeft + w.interiorRight) / 2])
    }

    /** The game's own inside of [d]'s window, left-aligned and vertically centred, cut to the box. */
    private fun bandInside(src: IntArray, d: WindowDraw) {
        val w = d.source
        val y = d.insideTop + ((d.insideBottom - d.insideTop) - w.interiorHeight) / 2
        put(src, BattleBandBuilder.WIDTH, w.interiorLeft, w.interiorTop, w.interiorRight, w.interiorBottom, d.insideLeft, y, d)
    }

    /** [src] ([sw] wide) [l]..[r) x [t]..[b) at ([x], [y]), cut to [d]'s inside. */
    private fun put(src: IntArray, sw: Int, l: Int, t: Int, r: Int, b: Int, x: Int, y: Int, d: WindowDraw) {
        for (sy in t until b) {
            val py = y + sy - t
            if (py < d.insideTop || py >= d.insideBottom) continue
            for (sx in l until r) {
                val px = x + sx - l
                if (px < d.insideLeft || px >= d.insideRight) continue
                pixels[py * WIDTH + px] = src[sy * sw + sx]
            }
        }
    }

    private fun fill(l: Int, t: Int, r: Int, b: Int, color: Int) {
        for (y in t until b) java.util.Arrays.fill(pixels, y * WIDTH + l, y * WIDTH + r, color)
    }

    /** [box] faded toward the backdrop the way the game's BlendPalette fades a colour: [DIM_COEFF] / 16 of the way. */
    private fun dim(box: Box, backdrop: Int) {
        for (y in box.top until box.bottom) for (x in box.left until box.right) {
            pixels[y * WIDTH + x] = blend(pixels[y * WIDTH + x], backdrop, DIM_COEFF)
        }
    }

    companion object {
        private const val TILE = 8

        /** How far the waiting commands fade toward the backdrop (0..16, BlendPalette's coefficient). */
        const val DIM_COEFF = 9

        /**
         * BlendPalette on one colour: each 5-bit channel of [c] moved [coeff] / 16 of the way to [target]'s (both ARGB
         * as mGBA shows the game's colours), the result a GBA colour again.
         */
        fun blend(c: Int, target: Int, coeff: Int): Int {
            fun ch(shift: Int): Int {
                val v = (c shr (shift + 3)) and 31
                val t = (target shr (shift + 3)) and 31
                val r = v + (((t - v) * coeff) shr 4)
                return (r shl 3) or (r shr 2)
            }
            return (0xFF shl 24) or (ch(16) shl 16) or (ch(8) shl 8) or ch(0)
        }
    }
}
