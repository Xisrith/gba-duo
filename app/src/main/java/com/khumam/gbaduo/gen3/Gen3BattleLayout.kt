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

/**
 * One window on the bottom screen, in GBA pixels of the bottom screen's canvas: [source]'s frame redrawn around
 * [left]..[right) x [top]..[bottom), [content] inside.
 */
data class WindowDraw(
    val source: BandWindow,
    val left: Int,
    val top: Int,
    val right: Int,
    val bottom: Int,
    val content: WindowContent,
    /** The frame and contents come from the command screen's band (not the current screen's). */
    val fromCommands: Boolean = false,
    /** Dimmed under the backdrop: the commands waiting while the battle talks. */
    val dimmed: Boolean = false,
) {
    val insideLeft: Int get() = left + source.borderX
    val insideTop: Int get() = top + source.borderTop
    val insideRight: Int get() = right - source.borderX
    val insideBottom: Int get() = bottom - source.borderBottom
}

enum class WindowContent {
    /** Two lines, word-wrapped to the full width: the message, the prompt, or the chosen move's description. */
    TOP_TEXT,
    /** FIGHT / BAG / POKéMON / RUN as the game drew them, spread over the box in the game's 2x2 order. */
    COMMANDS,
    /** The moves, DS style: a 2x2 grid in the game's order, each its name and under it its PP and type. */
    MOVES,
    /** The level-up window's stats (the gains, then the new stats), in the command box's frame. */
    LEVEL_UP,
}

/**
 * The bottom screen's battle layout, in GBA pixels at the top screen's own size: the bottom screen is as tall as the
 * top one, so one GBA pixel is [SCALE] bottom pixels and the canvas is [WIDTH] x [HEIGHT] of them. A two-line box
 * across the top (the message, the prompt, or the chosen move's description), as tall as the game's own text box, and
 * the choices below it (FIGHT / BAG / POKéMON / RUN, the moves, or the level-up stats), each in the game's frame.
 */
object Gen3BattleLayout {
    /** Bottom-screen pixels per GBA pixel: 960 / 160, as the top screen's 1080 / 160 over the same height. */
    const val SCALE = 6
    const val WIDTH = 213
    const val HEIGHT = 160
    const val MARGIN = 2
    const val GAP = 2

    /** The top box ends here: the game's text box, [BandWindow.BAND_ROWS] tall (two lines inside). */
    const val TOP_BOTTOM = MARGIN + BandWindow.BAND_ROWS

    /**
     * On the move screen the top box is a line taller: a move's description takes three lines across the bottom
     * screen in the game's font (most of FireRed's do), and the text never shrinks to fit.
     */
    const val DESCRIPTION_BOTTOM = TOP_BOTTOM + 16

    fun layout(mode: BattleMode, windows: BattleWindows): List<WindowDraw> {
        val split = if (mode == BattleMode.MOVES) DESCRIPTION_BOTTOM else TOP_BOTTOM
        fun top(w: BandWindow) = WindowDraw(w, MARGIN, MARGIN, WIDTH - MARGIN, split, WindowContent.TOP_TEXT)
        fun bottom(w: BandWindow, content: WindowContent) =
            WindowDraw(w, MARGIN, split + GAP, WIDTH - MARGIN, HEIGHT - MARGIN, content)
        return when (mode) {
            BattleMode.ACTION -> listOf(top(windows.messageBeside), bottom(windows.actions, WindowContent.COMMANDS))
            BattleMode.MOVES -> listOf(top(windows.moveInfo), bottom(windows.moves, WindowContent.MOVES))
            // The commands stay in place, dimmed, while the battle talks: the screen doesn't jump between turns.
            BattleMode.MESSAGE -> listOf(top(windows.messageAlone),
                bottom(windows.actions, WindowContent.COMMANDS).copy(fromCommands = true, dimmed = true))
            // The level-up stats take the commands' place, in the same frame, while the message stays above.
            BattleMode.LEVEL_UP -> listOf(top(windows.messageAlone),
                bottom(windows.actions, WindowContent.LEVEL_UP).copy(fromCommands = true))
        }
    }
}
