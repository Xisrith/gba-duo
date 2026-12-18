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

/** A rectangle on the bottom screen's canvas, in GBA pixels: [left]..[right) x [top]..[bottom). */
data class Box(val left: Int, val top: Int, val right: Int, val bottom: Int) {
    val width: Int get() = right - left
    val height: Int get() = bottom - top
}

/**
 * One window on the bottom screen, in GBA pixels of the bottom screen's canvas: [source]'s frame redrawn around
 * [left]..[right) x [top]..[bottom).
 */
data class WindowDraw(
    val source: BandWindow,
    val left: Int,
    val top: Int,
    val right: Int,
    val bottom: Int,
    /** The frame and contents come from the command screen's band (not the current screen's). */
    val fromCommands: Boolean = false,
    /** Dimmed toward the backdrop: the commands waiting while the battle talks. */
    val dimmed: Boolean = false,
) {
    val insideLeft: Int get() = left + source.borderX
    val insideTop: Int get() = top + source.borderTop
    val insideRight: Int get() = right - source.borderX
    val insideBottom: Int get() = bottom - source.borderBottom
}

/**
 * The bottom screen's battle layout, in GBA pixels at the top screen's own size, on a canvas of [WIDTH] x [HEIGHT]:
 * the Retroid Pocket Duo Lite's bottom canvas (ScreenProfile: 1280x960 at 6 bottom pixels per GBA pixel). Another
 * canvas gets this one centred or scaled down (BottomFit).
 *
 * Every screen of a battle has the same two parts in the same places: across the top the game's text box, exactly two
 * lines of its font inside its frame (the message, or the prompt on the command and move screens), and below it one
 * 2x2 grid in the game's cursor order (FIGHT BAG / POKéMON RUN, the moves 1 2 / 3 4), the command buttons and the move
 * buttons the same cells. The level-up stats take the whole grid in the command box's frame. [MARGIN] around the edge,
 * [GAP] between the parts.
 */
object Gen3BattleLayout {
    const val WIDTH = 213
    const val HEIGHT = 160
    const val MARGIN = 2
    const val GAP = 3

    /** Two lines of the game's font. */
    const val TEXT_ROWS = 32

    /** The text box: the message window's frame around [TEXT_ROWS], the canvas wide. */
    fun topBox(windows: BattleWindows): Box {
        val w = windows.messageAlone
        return Box(MARGIN, MARGIN, WIDTH - MARGIN, MARGIN + w.borderTop + TEXT_ROWS + w.borderBottom)
    }

    /** Everything below the text box: the buttons' grid, the level-up stats. */
    fun lowerArea(windows: BattleWindows): Box =
        Box(MARGIN, topBox(windows).bottom + GAP, WIDTH - MARGIN, HEIGHT - MARGIN)

    /** The four buttons in the game's cursor order: 0 top left, 1 top right, 2 bottom left, 3 bottom right. */
    fun cells(windows: BattleWindows): List<Box> {
        val area = lowerArea(windows)
        val w = (area.width - GAP) / 2
        val h = (area.height - GAP) / 2
        return List(4) { i ->
            val x = area.left + (i and 1) * (w + GAP)
            val y = area.top + (i shr 1) * (h + GAP)
            Box(x, y, x + w, y + h)
        }
    }

    /**
     * Ruby / Sapphire (their art isn't mapped): the game's own windows as it drew them, in their frames, the text box
     * as tall as the game's across the top and the menu below it (the commands dimmed while the battle talks).
     */
    fun live(mode: BattleMode, windows: BattleWindows): List<WindowDraw> {
        val split = MARGIN + BandWindow.BAND_ROWS
        fun top(w: BandWindow) = WindowDraw(w, MARGIN, MARGIN, WIDTH - MARGIN, split)
        fun bottom(w: BandWindow) = WindowDraw(w, MARGIN, split + GAP, WIDTH - MARGIN, HEIGHT - MARGIN)
        return when (mode) {
            BattleMode.ACTION -> listOf(top(windows.messageBeside), bottom(windows.actions))
            BattleMode.MOVES -> listOf(top(windows.moveInfo), bottom(windows.moves))
            BattleMode.MESSAGE, BattleMode.LEVEL_UP -> listOf(top(windows.messageAlone),
                bottom(windows.actions).copy(fromCommands = true, dimmed = true))
        }
    }
}
