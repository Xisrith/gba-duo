package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The level-up window against the games themselves: RAM dumps and frames captured in a headless mGBA while a Pokémon
 * levelled up from the research battle states (gba-duo-research/tools/trace.py; "_banner": the Pokémon holding the
 * Exp. Share was not in battle, so its banner slid in too). Needs the player's ROMs and the captures (environment:
 * GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't.
 */
class Gen3LevelUpRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")

    private class Release(val file: String, val code: String, val revision: Int, val tag: String)

    private val releases = listOf(
        Release("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1, "firered"),
        Release("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1, "leafgreen"),
        Release("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0, "emerald"),
    )

    private fun battle(r: Release): Gen3Battle? {
        val bytes = File(roms, r.file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off + length > bytes.size) null else bytes.copyOfRange(off, off + length)
        }
        return Gen3Battle.load(Gen3Game.detect(r.code, r.revision)!!, { a -> read(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, read)
    }

    /** A harness RAM dump (IWRAM then EWRAM) as a snapshot slot. */
    private fun snapshot(name: String): ByteBuffer? {
        val dump = File(captures, "$name.ram").takeIf { it.isFile }?.readBytes() ?: return null
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(ByteOrder.LITTLE_ENDIAN)
        b.position(Snapshot.OFF_IWRAM)
        b.put(dump)
        b.position(0)
        return b
    }

    private fun read32(s: ByteBuffer): (Long) -> Long = { a -> Snapshot.ramOffset(a).let { if (it < 0) 0L else s.getInt(it).toLong() and 0xFFFFFFFFL } }

    private fun frame(name: String): TestImage = TestImage.read(File(captures, "$name.png"))

    /** The game's numbers for each capture: page 1 the gains, page 2 the new stats (window order). */
    private val expected = mapOf(
        "firered_pg1" to listOf(2, 1, 0, 2, 2, 1), "firered_pg2" to listOf(22, 12, 9, 14, 14, 10),
        "leafgreen_pg1" to listOf(2, 1, 2, 2, 1, 2), "leafgreen_pg2" to listOf(23, 12, 13, 14, 14, 13),
        "emerald_pg1" to listOf(2, 1, 1, 1, 1, 1), "emerald_pg2" to listOf(21, 12, 10, 14, 11, 10),
    )

    @Test
    fun theLevelUpWindowMatchesTheGame() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            for (banner in listOf("", "_banner")) for (page in 1..2) {
                val name = "lvup_${r.tag}${banner}_pg$page"
                val snap = snapshot(name) ?: continue
                val state = battle.bandState(snap)!!
                assertEquals(name, BattleMode.LEVEL_UP, state.mode)
                assertEquals(name, page, state.levelUpPage)
                expected["${r.tag}_pg$page"]?.let { assertEquals(name, it, state.levelUpStats) }
                // B_WIN_LEVEL_UP_BOX sits at tiles (19, 8) on the game's screen.
                val window = builder.levelUpWindow(state)
                Reference.picture("Gen3LevelUpRomTest/theLevelUpWindowMatchesTheGame/${r.tag}/$name", window.pixels, window.width, window.height)
                val image = frame(name)
                var bad = 0
                for (y in 0 until window.height) for (x in 0 until window.width) {
                    if ((window.pixels[y * window.width + x] and 0xFFFFFF) != (image.getRGB(152 + x, 64 + y) and 0xFFFFFF)) bad++
                }
                System.getenv("GEN3_MOCKUPS")?.let { dir ->
                    // ours on the left, the game's on the right, 4x
                    val pair = TestImage(window.width * 8, window.height * 4)
                    for (y in 0 until pair.height) for (x in 0 until window.width * 4) {
                        pair.setRGB(x, y, window.pixels[(y / 4) * window.width + x / 4])
                        pair.setRGB(x + window.width * 4, y, image.getRGB(152 + x / 4, 64 + y / 4))
                    }
                    File(dir, "research").mkdirs()
                    pair.write(File(dir, "research/window_$name.png"))
                }
                assertEquals("$name: pixels off the game's own window", 0, bad)
                assertTrue(battle.levelUpPopup(read32(snap)))
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun theTopHoldsFromTheLevelUpMessage() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            for (banner in listOf("", "_banner")) {
                val snap = snapshot("lvup_${r.tag}${banner}_message") ?: continue
                // "X grew to LV. n!" waiting for A: the top already holds, the bottom still shows the message.
                assertTrue(battle.levelUpPopup(read32(snap)))
                assertEquals(BattleMode.MESSAGE, battle.mode(snap))
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun noHoldInAnOrdinaryBattle() {
        val battle = battle(releases[0])
        val dump = File(captures, "lvup_firered_pg1.ram")
        assumeTrue("ROM or captures not here", battle != null && dump.isFile)
        val snap = snapshot("lvup_firered_pg1")!!
        val game = battle!!.game
        snap.putInt(Snapshot.ramOffset(game.levelUp!!.scriptInstr), (game.levelUp!!.drawBox + 1).toInt())
        assertFalse(battle.levelUpPopup(read32(snap)))
        assertEquals(BattleMode.MESSAGE, battle.mode(snap))
    }
}
