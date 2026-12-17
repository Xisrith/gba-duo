package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.gen3.Gen3BattleLayout.HEIGHT
import com.khumam.gbaduo.gen3.Gen3BattleLayout.WIDTH

/**
 * The bottom screen's battle picture, composed in GBA pixels ([Gen3BattleLayout.WIDTH] x [Gen3BattleLayout.HEIGHT])
 * and shown whole at [Gen3BattleLayout.SCALE]: every frame, glyph and cursor at the top screen's own pixel size.
 * The windows wear the game's frames from the band (corners as they are, edges repeated tile by tile along the new
 * sides); their insides are the bottom screen's own layout in the game's fonts and colours ([BattleBandBuilder]).
 */
class BattleScreen(private val windows: BattleWindows) {

    /** ARGB, [Gen3BattleLayout.WIDTH] x [Gen3BattleLayout.HEIGHT] (a shared buffer: valid until the next call). */
    val pixels = IntArray(WIDTH * HEIGHT)

    /**
     * The picture for [mode]. [band]: the current screen's band (240 x 48, ARGB); [commands]: the command screen's band
     * (the dimmed commands while the battle talks, the level-up stats' frame), null when there is none (that window is
     * left out). With [builder] and [state] the insides are laid out anew; without (the games whose art isn't mapped)
     * each inside is the game's own, as it drew it.
     */
    fun compose(mode: BattleMode, backdrop: Int, band: IntArray, commands: IntArray?,
                builder: BattleBandBuilder?, state: BandState?): IntArray {
        pixels.fill(backdrop)
        for (d in Gen3BattleLayout.layout(mode, windows)) {
            val src = if (d.fromCommands) commands ?: continue else band
            frame(src, d)
            val own = if (builder != null && state != null) inside(builder, state, src, d) else false
            if (!own) bandInside(src, d)
            if (d.dimmed) dim(d, backdrop)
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

    /** The bottom screen's own inside for [d]; false where there is none (the game's own is drawn instead). */
    private fun inside(builder: BattleBandBuilder, state: BandState, src: IntArray, d: WindowDraw): Boolean {
        val iw = d.insideRight - d.insideLeft
        val ih = d.insideBottom - d.insideTop
        val block = when (d.content) {
            WindowContent.TOP_TEXT -> builder.topText(state, iw, ih)
            WindowContent.MOVES -> builder.moves(state, iw, ih)
            WindowContent.LEVEL_UP -> builder.levelUpPanel(state, iw, ih)
            WindowContent.COMMANDS -> {
                commands(src, d)
                return true
            }
        }
        put(block.pixels, block.width, 0, 0, block.width, block.height, d.insideLeft, d.insideTop, d)
        return true
    }

    /**
     * FIGHT / BAG / POKéMON / RUN as the game drew them (each with the game's cursor when it is on it), spread over
     * the box: the inside split in two columns and two rows, each command in the middle of its quarter.
     */
    private fun commands(src: IntArray, d: WindowDraw) {
        val colW = (d.insideRight - d.insideLeft) / 2
        val rowH = (d.insideBottom - d.insideTop) / 2
        for (c in 0 until 4) {
            val (l, t, r, b) = BattleBandBuilder.commandCell(c)
            val x = d.insideLeft + (c and 1) * colW + (colW - BattleBandBuilder.COMMAND_CELL_WIDTH) / 2
            val y = d.insideTop + (c shr 1) * rowH + (rowH - (b - t)) / 2
            put(src, BattleBandBuilder.WIDTH, l, t, r, b, x, y, d)
        }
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

    /** [d] under the backdrop at [DIM_ALPHA]. */
    private fun dim(d: WindowDraw, backdrop: Int) {
        for (y in d.top until d.bottom) for (x in d.left until d.right) {
            val c = pixels[y * WIDTH + x]
            fun mix(s: Int) = (((c shr s) and 255) * (255 - DIM_ALPHA) + ((backdrop shr s) and 255) * DIM_ALPHA) / 255
            pixels[y * WIDTH + x] = (0xFF shl 24) or (mix(16) shl 16) or (mix(8) shl 8) or mix(0)
        }
    }

    companion object {
        private const val TILE = 8

        /** How much of the backdrop goes over the dimmed command menu (0..255). */
        const val DIM_ALPHA = 150
    }
}
