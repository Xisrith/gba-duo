package com.khumam.gbaduo.gen3.popup

/**
 * Where the game's popups go on the bottom screen's narrower canvas (pure logic). The canvas is the game's height and
 * [SHIFT] pixels narrower, so a popup keeps its rows; across:
 *
 * 1. a popup in the right half of the game's screen and against its right part keeps its distance to the right edge
 *    (moves [SHIFT] left), any other keeps its place;
 * 2. a popup that would still pass the right edge is cut to what is printed in it ([Box.used]), then moved in;
 * 3. two popups that now overlap: the right one is cut to what it prints (its right edge stays), then, if they still
 *    do, the left one (its left edge stays). Past that the later one is drawn over the earlier one, as the game's
 *    own windows are.
 *
 * Boxes are the windows' insides (the frame is 8 pixels around).
 */
object PopupLayout {

    /** 240 - 213: what the bottom screen's canvas lacks of the game's width. */
    const val SHIFT = 27

    /** A popup window as the game places it: inside rectangle, how much of its width it prints in, framed or not. */
    data class Box(val x: Int, val y: Int, val width: Int, val height: Int, val used: Int, val framed: Boolean = true)

    /** Where a box goes: its inside's left and width on the canvas. */
    data class Placed(val x: Int, val width: Int)

    /** A box counts as against the right edge when it starts in the right half and its frame reaches past this. */
    private const val RIGHT_PART = 200
    private const val RIGHT_HALF = 120

    fun place(boxes: List<Box>, canvasWidth: Int): List<Placed> {
        val out = boxes.map { b ->
            val border = if (b.framed) FRAME else 0
            val right = b.x >= RIGHT_HALF && b.x + b.width + border > RIGHT_PART
            var x = if (right) b.x - SHIFT else b.x
            var w = b.width
            if (x + w + border > canvasWidth) {
                if (right) x += w - b.used // cut, its right edge staying
                w = b.used
            }
            if (x + w + border > canvasWidth) x = canvasWidth - border - w
            if (x - border < 0) x = border
            Placed(x, w)
        }.toMutableList()
        for (i in boxes.indices) for (j in boxes.indices) {
            if (i == j || !overlap(boxes[i], out[i], boxes[j], out[j])) continue
            val (l, r) = if (out[i].x <= out[j].x) i to j else j to i
            val right = out[r]
            if (right.width > boxes[r].used) out[r] = Placed(right.x + right.width - boxes[r].used, boxes[r].used)
            if (overlap(boxes[l], out[l], boxes[r], out[r]) && out[l].width > boxes[l].used) out[l] = Placed(out[l].x, boxes[l].used)
        }
        return out
    }

    private fun overlap(a: Box, pa: Placed, b: Box, pb: Placed): Boolean {
        val ba = if (a.framed) FRAME else 0
        val bb = if (b.framed) FRAME else 0
        val across = pa.x - ba < pb.x + pb.width + bb && pb.x - bb < pa.x + pa.width + ba
        val down = a.y - ba < b.y + b.height + bb && b.y - bb < a.y + a.height + ba
        return across && down
    }

    const val FRAME = 8
}
