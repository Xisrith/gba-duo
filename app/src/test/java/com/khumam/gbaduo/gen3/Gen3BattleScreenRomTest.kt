package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The bottom screen's battle picture from the games' own art, at one GBA pixel per 6 bottom pixels. Needs the player's
 * ROMs (and the level-up captures for those screens; environment: GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't.
 * With GEN3_MOCKUPS set to a folder it writes the bottom screen's picture (1280 x 960) for each screen there.
 */
class Gen3BattleScreenRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")
    private val mockups = System.getenv("GEN3_MOCKUPS")?.let(::File)

    private class Release(val file: String, val code: String, val revision: Int, val tag: String, val mon: String,
                          val moves: List<Int>, val pps: List<Int>, val maxPps: List<Int>)

    private val releases = listOf(
        // FLAMETHROWER, WING ATTACK, DRAGON CLAW (low on PP), EARTHQUAKE
        Release("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1, "firered", "CHARIZARD",
            listOf(53, 17, 337, 89), listOf(15, 35, 3, 10), listOf(15, 35, 15, 10)),
        // SURF, ICE BEAM, THUNDERBOLT, PSYCHIC (one PP left)
        Release("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0, "emerald", "SWAMPERT",
            listOf(57, 58, 85, 94), listOf(15, 10, 15, 1), listOf(15, 10, 15, 10)),
    )

    private fun battle(r: Release): Gen3Battle? {
        val bytes = File(roms, r.file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off + length > bytes.size) null else bytes.copyOfRange(off, off + length)
        }
        return Gen3Battle.load(Gen3Game.detect(r.code, r.revision)!!, { a -> read(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, read)
    }

    private fun snapshot(name: String): ByteBuffer? {
        val dump = File(captures, "$name.ram").takeIf { it.isFile }?.readBytes() ?: return null
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(ByteOrder.LITTLE_ENDIAN)
        b.position(Snapshot.OFF_IWRAM)
        b.put(dump)
        b.position(0)
        return b
    }

    private fun enc(s: String): List<Int> = s.map { c ->
        when (c) {
            ' ' -> 0x00; '?' -> 0xAC; '!' -> 0xAB
            in 'A'..'Z' -> 0xBB + (c - 'A')
            in 'a'..'z' -> 0xD5 + (c - 'a')
            else -> error("$c")
        }
    }

    private fun prompt(r: Release, frame: Int = 0, cursor: Int = 0) =
        BandState(BattleMode.ACTION, frame, text = enc("What will") + 0xFE + enc("${r.mon} do?"), actionCursor = cursor)

    private fun moves(r: Release, cursor: Int, frame: Int = 0) = BandState(BattleMode.MOVES, frameType = frame,
        moves = r.moves, moveCursor = cursor, pps = r.pps, maxPps = r.maxPps)

    /**
     * Gen3Bottom.drawState: the picture for [state], [commands] the command screen as the game last showed it. [name]
     * ("<test>/<release>/<case>") keys the two bands and the picture for the C translation to match ([Reference]).
     */
    private fun compose(battle: Gen3Battle, builder: BattleBandBuilder, state: BandState, commands: BandState, name: String): IntArray {
        val band = builder.build(state).copyOf()
        val menu = builder.build(commands).copyOf()
        Reference.picture("Gen3BattleScreenRomTest/$name.band", band, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
        Reference.picture("Gen3BattleScreenRomTest/$name.commands", menu, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)
        return Reference.picture("Gen3BattleScreenRomTest/$name",
            BattleScreen(battle.game.windows).compose(state, builder.backdrop, band, menu, builder, commands).copyOf(),
            Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT)
    }

    private fun write(battle: Gen3Battle, builder: BattleBandBuilder, picture: IntArray, name: String) {
        val dir = mockups ?: return
        dir.mkdirs()
        val s = 6 // the Retroid Pocket Duo Lite's bottom scale
        val img = TestImage(1280, 960)
        img.pixels.fill(builder.backdrop)
        val x0 = (1280 - Gen3BattleLayout.WIDTH * s) / 2
        val y0 = (960 - Gen3BattleLayout.HEIGHT * s) / 2
        for (y in 0 until Gen3BattleLayout.HEIGHT * s) for (x in 0 until Gen3BattleLayout.WIDTH * s) {
            img.setRGB(x0 + x, y0 + y, picture[(y / s) * Gen3BattleLayout.WIDTH + x / s])
        }
        img.write(File(dir, "$name.png"))
    }

    private fun region(picture: IntArray, b: Box): List<Int> =
        (b.top until b.bottom).flatMap { y -> (b.left until b.right).map { x -> picture[y * Gen3BattleLayout.WIDTH + x] } }

    @Test
    fun theScreensAtOnePixelSize() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            for (c in 0 until 4) write(battle, builder, compose(battle, builder, prompt(r, cursor = c), prompt(r, cursor = c), "theScreensAtOnePixelSize/${r.tag}/commands_$c"), "${r.tag}_commands_$c")
            for (c in 0 until 4) write(battle, builder, compose(battle, builder, moves(r, c), prompt(r), "theScreensAtOnePixelSize/${r.tag}/moves_$c"), "${r.tag}_moves_$c")
            val message = enc("Wild POOCHYENA appeared!") + 0xFB + enc("Go! ${r.mon}!")
            write(battle, builder, compose(battle, builder, BandState(BattleMode.MESSAGE, 0, text = message, printed = 24),
                prompt(r, cursor = 1), "theScreensAtOnePixelSize/${r.tag}/message"), "${r.tag}_message")
            for (page in 1..2) {
                val snap = snapshot("lvup_${r.tag}_pg$page") ?: continue
                write(battle, builder, compose(battle, builder, battle.bandState(snap)!!, prompt(r), "theScreensAtOnePixelSize/${r.tag}/levelup_pg$page"), "${r.tag}_levelup_pg$page")
            }
            for (frame in listOf(3, 9)) {
                write(battle, builder, compose(battle, builder, prompt(r, frame), prompt(r, frame), "theScreensAtOnePixelSize/${r.tag}/frame${frame}_commands"), "${r.tag}_frame${frame}_commands")
            }
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val top = Gen3BattleLayout.topBox(battle.game.windows)
            val commands = compose(battle, builder, prompt(r), prompt(r), "theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/${r.tag}/commands")
            for (c in 0 until 4) {
                assertEquals("${r.tag}: move $c", region(commands, top), region(compose(battle, builder, moves(r, c), prompt(r), "theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/${r.tag}/moves_$c"), top))
            }
            // a message: the same box (its frame, its inside) with other words
            val message = compose(battle, builder, BandState(BattleMode.MESSAGE, 0, text = enc("Go!")), prompt(r), "theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/${r.tag}/message")
            val left = Box(top.left, top.top, top.left + 8, top.bottom)
            assertEquals(region(commands, left), region(message, left))
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun theButtonUnderTheGamesCursorIsHighlighted() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val cells = Gen3BattleLayout.cells(battle.game.windows)
            // the box's edge, half way down its left side: the current-selection colour on the cursor's button only
            fun edge(picture: IntArray, cell: Box) = picture[(cell.top + cell.height / 2) * Gen3BattleLayout.WIDTH + cell.left]
            for (c in 0 until 4) {
                for (picture in listOf(compose(battle, builder, prompt(r, cursor = c), prompt(r, cursor = c), "theButtonUnderTheGamesCursorIsHighlighted/${r.tag}/commands_$c"), compose(battle, builder, moves(r, c), prompt(r), "theButtonUnderTheGamesCursorIsHighlighted/${r.tag}/moves_$c"))) {
                    val chosen = edge(picture, cells[c])
                    for (i in 0 until 4) if (i != c) assertNotEquals("${r.tag}: cursor $c, button $i", chosen, edge(picture, cells[i]))
                    assertEquals(1, cells.count { edge(picture, it) == chosen })
                }
            }
            // while the battle talks no button is chosen, all four dimmed alike
            val message = compose(battle, builder, BandState(BattleMode.MESSAGE, 0, text = enc("Go!")), prompt(r), "theButtonUnderTheGamesCursorIsHighlighted/${r.tag}/message")
            assertEquals(1, cells.map { edge(message, it) }.toSet().size)
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun everyMoveAndCommandFitsItsButton() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val cell = Gen3BattleLayout.cells(battle.game.windows)[0]
            val over = (1 until 355).filter { builder.buttons.moveWidth(it) > cell.width }
            assertEquals("${r.tag}: moves wider than ${cell.width}", emptyList<Int>(), over)
            assertEquals(4, builder.buttons.labels.size)
            for (c in 0 until 4) assertTrue(builder.buttons.labelWidth(c) + 16 <= cell.width)
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun theLevelUpStatsFitTheGrid() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val area = Gen3BattleLayout.lowerArea(battle.game.windows)
            val w = battle.game.windows.actions
            val (pw, ph) = builder.levelUpSize()
            assertTrue("${r.tag}: $pw x $ph", pw <= area.width - 2 * w.borderX && ph <= area.height - w.borderTop - w.borderBottom)
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }
}
