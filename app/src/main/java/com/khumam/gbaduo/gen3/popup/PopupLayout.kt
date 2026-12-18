package com.khumam.gbaduo.gen3.popup

/**
 * Where the game's popups go on the bottom screen's narrower canvas (pure logic). The canvas is the game's height and
 * [SHIFT] pixels narrower, so a popup keeps its rows; across:
 *
 * 1. a popup in the right half of the game's screen and against its right part keeps its distance to the right edge
 *    (moves [SHIFT] left), any other keeps its place;
 * 2. a popup that would still pass the right edge is cut to what is printed in it ([Box.used]), then moved in;
 * 3. two popups that now overlap: the right one is cut to what it prints (its right edge stays);
 * 4. a popup with another to its right on the same rows (the Bag's "POTION is selected." beside USE / GIVE / TOSS, a
 *    quantity or YES / NO beside its question) reaches to the right under that one ([Placed.under]: drawn first, the
 *    other over it), as the party's message box sits behind its action list: no gap between them, as in the game.
 *
 * Boxes are the windows' insides (the frame is 8 pixels around).
 */
object PopupLayout {

    /** 240 - 213: what the bottom screen's canvas lacks of the game's width. */
    const val SHIFT = 27

    /** A popup window as the game places it: inside rectangle, how much of its width it prints in, framed or not. */
    data class Box(val x: Int, val y: Int, val width: Int, val height: Int, val used: Int, val framed: Boolean = true)

    /**
     * Where a box goes: its inside's left and width on the canvas (wider than the window where it reaches under the
     * popup to its right: [under], drawn before that one).
     */
    data class Placed(val x: Int, val width: Int, val under: Boolean = false)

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
        }
        // A box with another to its right on the same rows reaches under it: its right frame under the other's inside.
        for (l in boxes.indices) {
            if (!boxes[l].framed) continue
            val r = boxes.indices.filter { r ->
                r != l && boxes[r].framed && out[r].x > out[l].x && rows(boxes[l], boxes[r])
            }.minByOrNull { out[it].x } ?: continue
            out[l] = Placed(out[l].x, maxOf(boxes[l].used, out[r].x - out[l].x), under = true)
        }
        return out
    }

    private fun rows(a: Box, b: Box) = a.y < b.y + b.height && b.y < a.y + a.height

    private fun overlap(a: Box, pa: Placed, b: Box, pb: Placed): Boolean {
        val ba = if (a.framed) FRAME else 0
        val bb = if (b.framed) FRAME else 0
        val across = pa.x - ba < pb.x + pb.width + bb && pb.x - bb < pa.x + pa.width + ba
        val down = a.y - ba < b.y + b.height + bb && b.y - bb < a.y + a.height + ba
        return across && down
    }

    const val FRAME = 8
}
