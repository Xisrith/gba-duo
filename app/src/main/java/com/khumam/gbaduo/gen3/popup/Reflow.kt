package com.khumam.gbaduo.gen3.popup

/**
 * A message the game printed in a window, re-wrapped to a narrower (or wider) box from the game's own printed pixels
 * (pure logic): each printed line of [pitch] rows is cut into words where [GAP] or more columns are empty (the font's
 * shadow fills the space between letters; a space leaves 3 (Emerald) to 7 (FireRed) columns), and the words are laid
 * out again. A line that fits keeps the game's own break and spacing; one too wide breaks before the word that passes,
 * the rest going in front of the next line. While the game types, only a line wider than the box can change as its
 * last word grows.
 */
object Reflow {

    private const val GAP = 3

    /** A printed word: its pixels and the empty columns the game left before it on its line. */
    class Word(val pixels: Pixels, val before: Int)

    /** The printed words of [px] (window pixels, [fill] its background), line by line; empty lines dropped. */
    fun lines(px: Pixels, fill: Int, pitch: Int = 16): List<List<Word>> {
        val out = ArrayList<List<Word>>()
        var top = 0
        while (top + pitch <= px.height) {
            val printed = BooleanArray(px.width) { x -> (top until top + pitch).any { y -> px[x, y].let { it != fill && it != 0 } } }
            val words = ArrayList<Word>()
            var x = 0
            var lastEnd = 0
            while (x < px.width) {
                while (x < px.width && !printed[x]) x++
                if (x >= px.width) break
                val start = x
                var end = x
                var run = 0
                while (x < px.width) {
                    if (printed[x]) {
                        run = 0
                        end = x + 1
                    } else if (++run >= GAP) break
                    x++
                }
                val w = Pixels(end - start, pitch)
                for (y in 0 until pitch) for (c in start until end) {
                    val v = px[c, top + y]
                    w.argb[y * w.width + c - start] = if (v == fill) 0 else v
                }
                words.add(Word(w, start - lastEnd))
                lastEnd = end
            }
            if (words.isNotEmpty()) out.add(words)
            top += pitch
        }
        return out
    }

    /**
     * [lines] laid out within [width] pixels from [margin] (the game's own left margin): a list of lines, each a list of
     * (x, word).
     */
    fun wrap(lines: List<List<Word>>, width: Int, margin: Int): List<List<Pair<Int, Word>>> {
        val space = lines.flatMap { l -> l.drop(1).map { it.before } }.filter { it >= GAP }.minOrNull() ?: GAP + 1
        val out = ArrayList<List<Pair<Int, Word>>>()
        var carried = emptyList<Word>()
        for (line in lines) {
            val words = carried.map { Word(it.pixels, space) } + line.mapIndexed { i, w -> if (i == 0 && carried.isNotEmpty()) Word(w.pixels, space) else w }
            carried = emptyList()
            var current = ArrayList<Pair<Int, Word>>()
            var x = margin
            var broke = false
            for (w in words) {
                val at = if (current.isEmpty()) margin else x + w.before
                if (current.isNotEmpty() && at + w.pixels.width > width) {
                    out.add(current)
                    current = arrayListOf(margin to w)
                    x = margin + w.pixels.width
                    broke = true
                } else {
                    current.add(at to w)
                    x = at + w.pixels.width
                }
            }
            if (broke && current.isNotEmpty()) carried = current.map { it.second } else if (current.isNotEmpty()) out.add(current)
        }
        if (carried.isNotEmpty()) {
            var x = margin
            out.add(carried.mapIndexed { i, w -> (if (i == 0) margin else x + space).also { x = it + w.pixels.width } to w })
        }
        return out
    }

    /**
     * The re-wrapped message as one picture [width] x (at most [maxLines] lines of [pitch] rows): the last lines when
     * there are more (the newest, as the game scrolls).
     */
    fun render(px: Pixels, fill: Int, width: Int, maxLines: Int, pitch: Int = 16): Pixels {
        val printed = lines(px, fill, pitch)
        val margin = printed.firstOrNull()?.firstOrNull()?.before ?: 0
        // More lines than the box has: the game's line breaks give way, the words fill the lines.
        val lines = if (printed.size > maxLines) {
            val space = printed.flatMap { l -> l.drop(1).map { it.before } }.filter { it >= GAP }.minOrNull() ?: (GAP + 1)
            listOf(printed.flatten().mapIndexed { i, w -> if (i == 0) w else Word(w.pixels, space) })
        } else printed
        val wrapped = wrap(lines, width, margin).takeLast(maxLines)
        val out = Pixels(width, maxLines * pitch)
        wrapped.forEachIndexed { row, line ->
            for ((x0, w) in line) for (y in 0 until pitch) for (x in 0 until w.pixels.width) {
                val c = w.pixels[x, y]
                val px0 = x0 + x
                if (c != 0 && px0 in 0 until width) out.argb[(row * pitch + y) * width + px0] = c
            }
        }
        return out
    }
}
