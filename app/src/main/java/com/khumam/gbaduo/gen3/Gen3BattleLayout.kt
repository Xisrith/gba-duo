package com.khumam.gbaduo.gen3

/**
 * A window of the game's battle UI inside the split band (the frame's bottom 48 rows), in band pixels: its frame is
 * [left]..[right) x 0..48 with borders [borderX] (left and right) and [borderTop] / [borderBottom]. With [mirrorRight]
 * the band has no right border here (another window covers it) and the left one, mirrored, stands in (the game's
 * frames are symmetric). [interiorRight] ends the inside (exclusive): the text and cursor the game drew.
 */
data class BandWindow(
    val left: Int,
    val right: Int,
    val borderX: Int,
    val borderTop: Int,
    val borderBottom: Int,
    val interiorRight: Int = right - borderX,
    val mirrorRight: Boolean = false,
) {
    val interiorLeft: Int get() = left + borderX
    val interiorTop: Int get() = borderTop
    val interiorBottom: Int get() = BAND_ROWS - borderBottom
    val interiorWidth: Int get() = interiorRight - interiorLeft
    val interiorHeight: Int get() = interiorBottom - interiorTop

    companion object {
        const val BAND_ROWS = 48
    }
}

/** The battle's windows for one engine, measured from its own pixels in a headless mGBA (FR/LG, Emerald, R/S). */
data class BattleWindows(
    /** The message box while the command menu covers its right part, and alone (both its borders showing). */
    val messageBeside: BandWindow,
    val messageAlone: BandWindow,
    val actions: BandWindow,
    val moves: BandWindow,
    val moveInfo: BandWindow,
) {
    companion object {
        private fun menus(split: Int, movesSplit: Int) = Triple(
            BandWindow(split, 240, borderX = 6, borderTop = 6, borderBottom = 6),
            BandWindow(0, movesSplit, borderX = 6, borderTop = 6, borderBottom = 6),
            BandWindow(movesSplit, 240, borderX = 6, borderTop = 6, borderBottom = 6),
        )

        private fun of(messageBorderY: Int, split: Int, movesSplit: Int): BattleWindows {
            val (actions, moves, info) = menus(split, movesSplit)
            return BattleWindows(
                messageBeside = BandWindow(0, 240, borderX = 8, borderTop = messageBorderY, borderBottom = messageBorderY,
                    interiorRight = split, mirrorRight = true),
                messageAlone = BandWindow(0, 240, borderX = 8, borderTop = messageBorderY, borderBottom = messageBorderY),
                actions = actions, moves = moves, moveInfo = info,
            )
        }

        val FRLG = of(messageBorderY = 7, split = 120, movesSplit = 160)
        val EMERALD = of(messageBorderY = 5, split = 120, movesSplit = 160)
        val RS = of(messageBorderY = 5, split = 136, movesSplit = 176)
    }
}

/** One window drawn on the bottom screen: [source] from the band, framed at [frameScale], its inside at [contentScale]. */
data class WindowDraw(
    val source: BandWindow,
    val left: Int,
    val top: Int,
    val right: Int,
    val bottom: Int,
    val frameScale: Int,
    val contentScale: Int,
    /** Drawn from the last band that showed this window (it isn't on screen now), dimmed: a placeholder. */
    val dimmedCopy: Boolean = false,
    /** What fills the inside: the game's own window contents from the band, or the bottom screen's own layout. */
    val content: WindowContent = WindowContent.BAND,
)

enum class WindowContent {
    /** The game's own window contents, scaled up (the command menu). */
    BAND,
    /** Two lines, word-wrapped to the full width: the message, the prompt, or the chosen move's description. */
    TOP_TEXT,
    /** The moves, DS style: each name with its PP and type under it. */
    MOVES,
    /** The level-up window's stats (the gains, then the new stats), in the command box's frame. */
    LEVEL_UP,
}

/**
 * The bottom screen's battle layout: the game's own windows, rebuilt bigger. A two-line box across the top (the
 * message, the prompt, or the chosen move's description), the choices filling the rest (FIGHT / BAG / POKéMON / RUN, or
 * the moves), each the game's frame stretched to its new size with text in the game's font at a whole scale.
 */
object Gen3BattleLayout {
    private const val UNIT_WIDTH = 256       // the screen as a 256-wide grid: one unit is the frame's pixel size
    private const val MAX_BOTTOM_CONTENT = 8

    /** The top box's inside, in game pixels: two 16-pixel lines and a little air. */
    const val TOP_INSIDE_ROWS = 2 * 16 + 6

    fun layout(mode: BattleMode, windows: BattleWindows, width: Int, height: Int): List<WindowDraw> {
        val unit = (width / UNIT_WIDTH).coerceAtLeast(1)
        val margin = 4 * unit
        val gap = 4 * unit
        // The top box is as tall as two lines in the message frame, whatever frame it wears.
        val message = windows.messageAlone
        val topBottom = margin + (message.borderTop + message.borderBottom + TOP_INSIDE_ROWS) * unit
        fun top(w: BandWindow) = window(w, margin, margin, width - margin, topBottom, unit, unit)
            .copy(contentScale = unit, content = WindowContent.TOP_TEXT)
        fun bottom(w: BandWindow) = window(w, margin, topBottom + gap, width - margin, height - margin, unit, MAX_BOTTOM_CONTENT)
        return when (mode) {
            BattleMode.ACTION -> listOf(top(windows.messageBeside), bottom(windows.actions))
            BattleMode.MOVES -> listOf(top(windows.moveInfo), bottom(windows.moves).copy(content = WindowContent.MOVES))
            // The commands stay in place, dimmed, while the battle talks: the screen doesn't jump between turns.
            BattleMode.MESSAGE -> listOf(top(windows.messageAlone), bottom(windows.actions).copy(dimmedCopy = true))
            // The level-up stats take the commands' place, in the same frame, while the message stays above.
            BattleMode.LEVEL_UP -> listOf(top(windows.messageAlone), bottom(windows.actions).copy(content = WindowContent.LEVEL_UP))
        }
    }

    private fun window(w: BandWindow, left: Int, top: Int, right: Int, bottom: Int, unit: Int, maxContent: Int): WindowDraw {
        val insideW = (right - left) - 2 * w.borderX * unit
        val insideH = (bottom - top) - (w.borderTop + w.borderBottom) * unit
        val fit = minOf(insideW / w.interiorWidth.coerceAtLeast(1), insideH / w.interiorHeight.coerceAtLeast(1))
        return WindowDraw(w, left, top, right, bottom, frameScale = unit, contentScale = fit.coerceIn(1, maxContent))
    }
}
