package com.khumam.gbaduo.gen3.popup

import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.gen3.Reference
import com.khumam.gbaduo.gen3.bag.BagArt
import com.khumam.gbaduo.gen3.bag.BagPanel
import com.khumam.gbaduo.gen3.bag.BagReader
import com.khumam.gbaduo.gen3.bag.BagRelease
import com.khumam.gbaduo.gen3.bag.BagScreen
import com.khumam.gbaduo.gen3.bag.Png
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer

/**
 * The popups against the games themselves: snapshots (the app's slot layout) and frames captured in a headless mGBA
 * with the Bag's and the party's popups up (gba-duo-research tools/popups/cap.sh: captures/popups/party_<game>_<name>),
 * from the FireRed and Emerald research states with every Bag pocket filled and six Pokémon. Needs the captures
 * (GEN3_CAPTURES) and, for the Bag's own picture, the ROMs (GEN3_ROMS); skipped where they aren't. With POPUP_MOCKS set
 * to a folder it writes the bottom screen's pictures there (1280 x 960).
 */
class PopupRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing", "popups")
    private val mocks = System.getenv("POPUP_MOCKS")?.let { File(it) }

    private fun snapshot(game: String, name: String): ByteBuffer? =
        File(captures, "party_${game}_$name.snap").takeIf { it.isFile }?.let { ByteBuffer.wrap(it.readBytes()) }

    private fun frame(game: String, name: String): Png = Png.read(File(captures, "party_${game}_$name.png"))

    private val release = mapOf("firered" to WindowRelease.FRLG, "emerald" to WindowRelease.EMERALD)

    private fun bagParent(game: String) = if (game == "emerald") PopupParents.EMERALD_BAG else PopupParents.FRLG_BAG

    /** The snapshots with popups up, and the screen they are over. */
    private val popupShots = listOf("bag_ctx", "bag_qty2", "bag_tossyn", "keyitems_ctx", "tmhm_ctx", "berries_ctx").map { it to ::bagParent } +
        listOf("party_act", "party_item").map { it to { _: String -> PopupParents.PARTY } }

    /**
     * Every popup window, drawn where the game has it with the frame read around it, is the game's own picture there:
     * the window's pixels and the frame tiles match the frame the game showed, pixel for pixel.
     */
    @Test
    fun windowsAndFramesAreTheGamesPixels() {
        var checked = 0
        for (game in listOf("firered", "emerald")) for ((name, parentOf) in popupShots) {
            val snap = snapshot(game, name) ?: continue
            val f = frame(game, name)
            val g = GameWindows(release.getValue(game), snap)
            val parent = parentOf(game)
            val key = "PopupRomTest/windowsAndFramesAreTheGamesPixels/$game/$name"
            PopupReference.windows(key, g)
            PopupReference.sprites(key, g)
            // (where a sprite is over the window, the game shows the sprite: FR / LG's quantity arrows)
            val covered = BooleanArray(240 * 160)
            for (sp in g.sprites()) for (y in 0 until sp.pixels.height) for (x in 0 until sp.pixels.width) {
                val sx = sp.x + x
                val sy = sp.y + y
                if (sp.pixels[x, y] != 0 && sx in 0 until 240 && sy in 0 until 160) covered[sy * 240 + sx] = true
            }
            for (w in g.shown.filter { w -> parent.own.none { it.matches(w) } && parent.slots.keys.none { it.matches(w) } }) {
                val px = PopupReference.pixels("$key/window_${w.id}", g.pixels(w))
                var bad = 0
                var first = ""
                fun check(x: Int, y: Int, c: Int) {
                    if (c == 0 || x !in 0 until 240 || y !in 0 until 160 || covered[y * 240 + x]) return
                    val o = f.pixels[y * 240 + x] and 0xFFFFFF
                    if (o != c and 0xFFFFFF && bad++ == 0) first = "($x, $y) ours %06x game %06x".format(c and 0xFFFFFF, o)
                }
                for (y in 0 until px.height) for (x in 0 until px.width) check(w.left * 8 + x, w.top * 8 + y, px[x, y])
                g.frame(w)?.let { fr ->
                    PopupReference.frame("$key/window_${w.id}.frame", fr)
                    val spots = listOf(
                        Frame.TL to (-1 to -1), Frame.T to (0 to -1), Frame.TR to (w.width to -1), Frame.L to (-1 to 0),
                        Frame.R to (w.width to 0), Frame.BL to (-1 to w.height), Frame.B to (0 to w.height), Frame.BR to (w.width to w.height),
                    )
                    for ((k, at) in spots) for (y in 0 until 8) for (x in 0 until 8) {
                        check((w.left + at.first) * 8 + x, (w.top + at.second) * 8 + y, fr.tiles[k][x, y])
                    }
                }
                assertEquals("$game $name window ${w.id}: first off at $first", 0, bad)
                checked++
            }
        }
        assumeTrue("captures not here", checked > 0)
    }

    @Test
    fun theBagsPopupsAreFoundAndPlaced() {
        val fr = snapshot("firered", "bag_ctx")
        val em = snapshot("emerald", "bag_ctx")
        assumeTrue("captures not here", fr != null && em != null)
        // FireRed: USE / GIVE / TOSS / CANCEL against the right edge, cut to its words; "POTION is selected." at its place.
        val f = Popups(WindowRelease.FRLG).read(fr!!, PopupParents.FRLG_BAG, BagScreen.WIDTH)
        PopupReference.shown("PopupRomTest/theBagsPopupsAreFoundAndPlaced/firered/bag_ctx", f)
        assertEquals(listOf(WindowKey(0, 22, 11, 7, 8), WindowKey(0, 6, 15, 14, 4)), f.key.sortedBy { -it.left })
        val menu = f.layers.single { it.y == 11 * 8 - 8 }
        assertEquals("the menu's frame ends at the canvas's edge", BagScreen.WIDTH, menu.x + menu.width)
        val message = f.layers.single { it.y == 15 * 8 - 8 }
        assertEquals(6 * 8 - 8, message.x)
        assertTrue("the message reaches under the menu (no gap)", message.x + message.width > menu.x)
        assertTrue("…its frame hidden under the menu's inside", message.x + message.width <= menu.x + 8 + 8)
        // Emerald: the 2x2 menu at the right; "POTION is selected." (the description window) in the rebuilt box.
        val e = Popups(WindowRelease.EMERALD).read(em!!, PopupParents.EMERALD_BAG, BagScreen.WIDTH)
        PopupReference.shown("PopupRomTest/theBagsPopupsAreFoundAndPlaced/emerald/bag_ctx", e)
        assertEquals(setOf(WindowKey(0, 0, 13, 14, 6), WindowKey(1, 15, 15, 14, 4)), e.key.toSet())
        val slot = e.layers.single { it.y == 122 }
        val grid = e.layers.single { it.y == 15 * 8 - 8 }
        assertEquals(0, slot.x)
        assertEquals(BagScreen.WIDTH, grid.x + grid.width)
        assertTrue("the message stops where the menu starts", slot.x + slot.width <= grid.x)
    }

    @Test
    fun thePartysPopupsAreFoundAndPlaced() {
        var checked = 0
        for (game in listOf("firered", "emerald")) {
            for (name in listOf("party_act", "party_item")) {
                val snap = snapshot(game, name) ?: continue
                val p = Popups(release.getValue(game)).read(snap, PopupParents.PARTY, 213)
                PopupReference.shown("PopupRomTest/thePartysPopupsAreFoundAndPlaced/$game/$name", p)
                // The prompt ("Do what with this PKMN?" / "an item?") in the rebuilt prompt box, the list at the right,
                // cut to its words, clear of the prompt's text.
                val prompt = p.layers.single { it.y == 136 }
                assertEquals(8, prompt.x)
                val list = p.layers.single { it.y != 136 }
                assertEquals(213, list.x + list.width)
                val g = GameWindows(release.getValue(game), snap)
                val window = g.shown.single { PopupParents.PARTY.slots.keys.first().matches(it) }
                assertTrue("$game $name: the prompt's text clear of the list", prompt.x + g.usedWidth(window) <= list.x)
                assertEquals("the prompt whole", g.usedWidth(window), minOf(prompt.width, g.usedWidth(window)))
                checked++
            }
        }
        assumeTrue("captures not here", checked > 0)
    }

    /** Printed (not background) pixels of a window. */
    private fun printed(g: GameWindows, w: GameWindow): Int {
        val fill = g.fill(w)
        var n = 0
        for (y in 0 until w.height * 8) for (x in 0 until w.width * 8) { val i = g.index(w, x, y); if (i != fill && i != 0) n++ }
        return n
    }

    /**
     * Messages wider than the canvas (the Bag's dialog box, the party's message box) go across it in the game's frame,
     * every printed pixel of the message re-wrapped into it; Emerald's 3-line Bag message goes into the 2-line
     * description box, beside the YES / NO, whole.
     */
    @Test
    fun messagesAreReWrappedWhole() {
        var checked = 0
        val cases = listOf(
            Triple("firered", "bag_msg", PopupParents.FRLG_BAG), Triple("firered", "party_msg", PopupParents.PARTY),
            Triple("emerald", "bag_tm_msg", PopupParents.EMERALD_BAG), Triple("emerald", "bag_tm_teach", PopupParents.EMERALD_BAG),
        )
        for ((game, name, parent) in cases) {
            val snap = snapshot(game, name) ?: continue
            val g = GameWindows(release.getValue(game), snap)
            val w = g.shown.filter { w -> parent.messages.keys.any { it.matches(w) } }.maxByOrNull { g.printed(it) } ?: error("$game $name: no message window among ${g.shown}")
            val shown = Popups(release.getValue(game)).read(snap, parent, 213)
            PopupReference.shown("PopupRomTest/messagesAreReWrappedWhole/$game/$name", shown)
            val box = shown.layers.firstOrNull { it.width == 213 } ?: error("$game $name: no box among ${shown.layers.map { listOf(it.x, it.y, it.width, it.height) }}")
            assertEquals("$game $name: on the window's rows", w.top * 8 - 8, box.y)
            // The text: every printed pixel of the window's once (the box's fill and frame aside: count the window's
            // own text colours inside the frame).
            val fill = g.color(w.palette * 16 + g.fill(w))
            val side = parent.messages.values.first().side * 8
            var n = 0
            for (y in 8 until box.height - 8) for (x in side until 213 - side) {
                val c = box.pixels[y * 213 + x]
                if (c != 0 && c != fill) n++
            }
            assertEquals("$game $name: the whole message", printed(g, w), n)
            mocks?.let { dir ->
                val pic = IntArray(213 * 160)
                Popups(release.getValue(game)).draw(shown, pic, 213, 160)
                Reference.picture("PopupRomTest/messagesAreReWrappedWhole/$game/$name.drawn", pic, 213, 160)
                mock(pic).write(File(dir.apply { mkdirs() }, "${game}_$name.png"))
            }
            checked++
        }
        val toss = snapshot("emerald", "bag_tossyn")
        if (toss != null) {
            val g = GameWindows(WindowRelease.EMERALD, toss)
            val w = g.shown.single { PopupParents.EMERALD_BAG.slots.keys.first().matches(it) }
            val slot = PopupReference.shown("PopupRomTest/messagesAreReWrappedWhole/emerald/bag_tossyn",
                Popups(WindowRelease.EMERALD).read(toss, PopupParents.EMERALD_BAG, 213)).layers.single { it.y == 122 }
            assertEquals("2 lines", 32, slot.height)
            assertEquals("the whole message", printed(g, w), slot.pixels.count { it != 0 })
            checked++
        }
        assumeTrue("captures not here", checked > 0)
    }

    /**
     * Emerald's Bag message box (its frame would pass the game's screen: the game draws the right end one tile in) takes
     * its left end turned over as its right end: the game's frames are symmetric (its outer right tile on the screen
     * equals the outer left one turned over); every box closes at the canvas's right edge (frame there, not empty).
     */
    @Test
    fun messageBoxesCloseWithTheirOwnFrameTurnedOver() {
        var checked = 0
        val cases = listOf(
            Triple("firered", "bag_msg", PopupParents.FRLG_BAG), Triple("firered", "party_msg", PopupParents.PARTY),
            Triple("emerald", "bag_tm_msg", PopupParents.EMERALD_BAG), Triple("emerald", "bag_tm_teach", PopupParents.EMERALD_BAG),
            Triple("emerald", "party_hp_msg", PopupParents.PARTY),
        )
        for ((game, name, parent) in cases) {
            val snap = snapshot(game, name) ?: continue
            val g = GameWindows(release.getValue(game), snap)
            val w = g.shown.firstOrNull { w -> parent.messages.keys.any { it.matches(w) } } ?: continue
            val side = parent.messages.values.first().side
            val strip = g.strip(w, side)!!
            PopupReference.strip("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/$game/$name/strip", strip)
            if (w.left + w.width + side > 30) for ((r, row) in strip.rows.withIndex()) {
                // the game's outer right tile (column 29) is what the turned-over left end puts there
                val ty = w.top - 1 + r
                val outer = g.tile(w.bg, GameWindowsTestAccess.entry(snap, release.getValue(game), w.bg, 29, ty))
                PopupReference.pixels("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/$game/$name/outer_row$r", outer)
                assertTrue("$game $name row $r: symmetric", row.right[side - 1].argb.contentEquals(outer.argb))
            }
            val all = PopupReference.shown("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/$game/$name",
                Popups(release.getValue(game)).read(snap, parent, 213)).layers
            val box = all.filter { it.width == 213 && it.y == w.top * 8 - 8 }.singleOrNull() ?: error("$game $name: ${all.map { listOf(it.x, it.y, it.width, it.height) }}")
            val lastColumn = (8 until box.height - 8).count { y -> box.pixels[y * 213 + 212] != 0 } +
                (8 until box.height - 8).count { y -> box.pixels[y * 213 + 213 - 8 * side] != 0 }
            assertTrue("$game $name: frame at the right edge", lastColumn > 0)
            checked++
        }
        assumeTrue("captures not here", checked > 0)
    }

    @Test
    fun otherPocketsMenusAreFoundAndPlaced() {
        val keys = snapshot("firered", "keyitems_ctx")
        val tm = snapshot("emerald", "tmhm_ctx")
        val berries = snapshot("emerald", "berries_ctx")
        assumeTrue("captures not here", keys != null && tm != null && berries != null)
        // FireRed key items: USE / REGISTER / CANCEL at the right.
        val k = Popups(WindowRelease.FRLG).read(keys!!, PopupParents.FRLG_BAG, BagScreen.WIDTH)
        PopupReference.shown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/firered/keyitems_ctx", k)
        assertTrue(WindowKey(0, 22, 13, 7, 6) in k.key)
        // Emerald TMs: TYPE / POWER / ACCURACY / PP in a box of their own (both windows side by side), the menu over it.
        val t = Popups(WindowRelease.EMERALD).read(tm!!, PopupParents.EMERALD_BAG, BagScreen.WIDTH)
        PopupReference.shown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/emerald/tmhm_ctx", t)
        assertTrue(WindowKey(0, 1, 13, 5, 6) in t.key && WindowKey(0, 7, 13, 4, 6) in t.key)
        val panel = t.layers.first()
        assertEquals(0, panel.x)
        assertEquals(96, panel.y)
        assertEquals(72 + 16, panel.width)
        // Emerald berries: CHECK TAG / USE / GIVE / TOSS / CANCEL (2x3) at the right.
        val b = Popups(WindowRelease.EMERALD).read(berries!!, PopupParents.EMERALD_BAG, BagScreen.WIDTH)
        PopupReference.shown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/emerald/berries_ctx", b)
        val grid = b.layers.single { it.y == 13 * 8 - 8 }
        assertEquals(BagScreen.WIDTH, grid.x + grid.width)
    }

    @Test
    fun theListsCursorIsGreyUnderAPopup() {
        var checked = 0
        for ((game, parent) in listOf("firered" to PopupParents.FRLG_BAG, "emerald" to PopupParents.EMERALD_BAG)) {
            val list = snapshot(game, "bag") ?: continue
            val ctx = snapshot(game, "bag_ctx") ?: continue
            assertFalse(BagPanel.greyCursor(release.getValue(game), parent, list))
            assertTrue(BagPanel.greyCursor(release.getValue(game), parent, ctx))
            checked++
        }
        assumeTrue("captures not here", checked > 0)
    }

    private class Loaded(val game: Gen3Game, val screen: BagScreen, val reader: BagReader)

    private fun loadBag(file: String, code: String, revision: Int): Loaded? {
        val bytes = File(roms, file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off >= bytes.size) null else bytes.copyOfRange(off, minOf(bytes.size, off + length))
        }
        val game = Gen3Game.detect(code, revision)!!
        val release = BagRelease.of(game.name)!!
        return Loaded(game, BagScreen(BagArt.load(release, game.ui!!, read)!!), BagReader(release, game.gMain, game.menus!!.paletteFade))
    }

    /**
     * The Bag under a popup is the game's: the list's rows and the grey cursor match the game's frame (FireRed: the
     * list's left part where the game has it; Emerald: the list 24 pixels left), and the reader calls it a popup.
     */
    @Test
    fun theBagUnderAPopupIsTheGames() {
        var checked = 0
        val bags = listOf(
            Triple("firered", loadBag("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1), intArrayOf(88, 8, 160, 104, 0)),
            Triple("emerald", loadBag("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0), intArrayOf(112, 16, 200, 112, 24)),
        )
        for ((game, l, rect) in bags) {
            l ?: continue
            for (name in listOf("bag_ctx", "bag_qty2", "bag_tossyn", "keyitems_ctx", "tmhm_ctx", "berries_ctx")) {
                val snap = snapshot(game, name) ?: continue
                assertEquals(BagReader.Phase.POPUP, l.reader.phase(snap))
                val parent = if (game == "emerald") PopupParents.EMERALD_BAG else PopupParents.FRLG_BAG
                val v = l.reader.view(snap)!!.let { it.copy(greyCursor = BagPanel.greyCursor(release.getValue(game), parent, snap)) }
                assertTrue(v.popup)
                val ours = l.screen.build(v)
                Reference.picture("PopupRomTest/theBagUnderAPopupIsTheGames/$game/$name", ours, BagScreen.WIDTH, BagScreen.HEIGHT)
                val f = frame(game, name)
                var bad = 0
                var first = ""
                // (the rows above the game's popups: they cover the list's last rows)
                val covered = GameWindows(release.getValue(game), snap).shown.filter { w -> parent.own.none { it.matches(w) } }
                    .minOfOrNull { (it.top - 1) * 8 } ?: 160
                for (y in rect[1] until minOf(rect[3], covered)) for (x in rect[0] until rect[2]) {
                    val o = ours[y * BagScreen.WIDTH + x - rect[4]] and 0xFFFFFF
                    val gp = f.pixels[y * 240 + x] and 0xFFFFFF
                    if (o != gp && bad++ == 0) first = "($x, $y) ours %06x game %06x".format(o, gp)
                }
                // (Emerald's popups cover its list's last rows: only the rows above them.)
                assertEquals("$game $name: first off at $first", 0, bad)
                if (mocks != null) {
                    val pic = ours.copyOf()
                    val p = Popups(release.getValue(game))
                    p.draw(p.read(snap, parent, BagScreen.WIDTH), pic, BagScreen.WIDTH, BagScreen.HEIGHT)
                    Reference.picture("PopupRomTest/theBagUnderAPopupIsTheGames/$game/$name.drawn", pic, BagScreen.WIDTH, BagScreen.HEIGHT)
                    mock(pic).write(File(mocks.apply { mkdirs() }, "${game}_$name.png"))
                }
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    /** The bottom screen: 6 screen pixels a GBA pixel, centred, the spare column each side its edge colour. */
    private fun mock(pic: IntArray): Png {
        val png = Png(1280, 960)
        val left = (1280 - BagScreen.WIDTH * 6) / 2
        for (y in 0 until 960) for (x in 0 until 1280) {
            val gx = if (x < left) 0 else ((x - left) / 6).coerceIn(0, BagScreen.WIDTH - 1)
            png.pixels[y * 1280 + x] = pic[(y / 6) * BagScreen.WIDTH + gx]
        }
        return png
    }
}

/** A BG's tilemap buffer entry, read as the game has it (for checking what [GameWindows.strip] builds). */
object GameWindowsTestAccess {
    fun entry(snapshot: ByteBuffer, release: WindowRelease, bg: Int, tx: Int, ty: Int): Int {
        val b = snapshot.duplicate().order(java.nio.ByteOrder.LITTLE_ENDIAN)
        val map = b.getInt(com.khumam.gbaduo.gen3.Snapshot.ramOffset(release.bgConfigs2 + bg * 16 + 4)).toLong() and 0xFFFFFFFFL
        return b.getShort(com.khumam.gbaduo.gen3.Snapshot.ramOffset(map + (ty * 32 + tx) * 2)).toInt() and 0xFFFF
    }
}
