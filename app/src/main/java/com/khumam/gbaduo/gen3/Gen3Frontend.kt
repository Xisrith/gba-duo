package com.khumam.gbaduo.gen3

import android.util.Log
import com.khumam.gbaduo.emu.SplitGate
import com.khumam.gbaduo.frontend.BottomPainter
import com.khumam.gbaduo.frontend.BottomTarget
import com.khumam.gbaduo.frontend.Frontend
import com.khumam.gbaduo.frontend.FrontendSession
import com.khumam.gbaduo.frontend.LoadedGame
import com.khumam.gbaduo.frontend.TopFit
import com.khumam.gbaduo.frontend.TopRequest
import com.khumam.gbaduo.screens.GbaSize
import com.khumam.gbaduo.screens.ScreenProfile

/**
 * The Gen III frontend (FireRed, LeafGreen, Emerald; Ruby and Sapphire's battle band): in a battle the top screen shows
 * the scene and the bottom screen the battle's windows rebuilt from the ROM's art; the Bag and the party on the bottom
 * screen while the top holds its picture; the idle party outside them ([Gen3Bottom]). The top screen fits the game at
 * its own pixel size ([TopFit.FIT_HEIGHT]), the size the bottom screen's pixels match.
 */
class Gen3Frontend private constructor(private val game: Gen3Game) : Frontend {

    override fun start(game: LoadedGame, screens: ScreenProfile): FrontendSession {
        val widen = widenFor(this.game.battleTop, screens.topCanvas)
        if (this.game.battleTop != null && widen == null) {
            Log.i(TAG, "battle top: the top is ${screens.topCanvas.width}x${screens.topCanvas.height}, narrower than the widened picture: the scene alone")
        }
        if (screens.bottom == null) Log.i(TAG, "Gen III frontend: ${this.game.name}, no bottom screen yet")
        return Session(this.game, widen, game.read8, game.read32).also { it.screensChanged(screens) }
    }

    /**
     * While there is no bottom screen the game is whole on the top, as any other game; the art is read from the ROM the
     * first time there is one (at the start, or when the bottom screen comes on).
     */
    private class Session(
        private val game: Gen3Game,
        widen: BattleTop?,
        private val read8: (Long) -> Int,
        private val read32: (Long) -> Long,
    ) : FrontendSession {
        /** Written on the emu thread, read by the bottom screen's painter. */
        @Volatile private var battle: Gen3Battle? = null
        private var bottom = false

        /** The game's full-screen menus on the bottom screen while the top holds. */
        private val menuMirror = MenuMirror()
        private val requests = TopRequests(widen)
        private var snapshots = false

        override val topFit = TopFit.FIT_HEIGHT

        override fun screensChanged(screens: ScreenProfile) {
            bottom = screens.bottom != null
            if (bottom && battle == null) {
                val started = System.nanoTime()
                // The battle UI's art, read from the ROM once now: the bottom screen builds every picture from it.
                val loaded = Gen3Battle.load(game, read8) { address, length -> Gen3Native.romBytes(address, length) }
                val ms = (System.nanoTime() - started) / 1_000_000
                Log.i(TAG, "Gen III frontend: ${game.name}, art ${if (loaded.assets != null) "loaded" else "not mapped"} in $ms ms")
                battle = loaded
            }
            if (!bottom) snapshot(false)
        }

        /**
         * After the frames of one loop: whether the last frame is a battle scene (the split), and the full-screen
         * menus, into [menuMirror]. The snapshot channel runs while there is a bottom screen.
         */
        override fun afterFrames(): TopRequest {
            val battle = battle
            if (!bottom || battle == null) return requests.whole
            snapshot(true)
            val scene = battle.isBattleScene(read8, read32)
            battle.stepMenus(menuMirror, read8, read32)
            return requests.of(scene, menuMirror)
        }

        private fun snapshot(on: Boolean) {
            if (snapshots == on) return
            snapshots = on
            Gen3Native.snapshotEnable(on)
        }

        override fun newBottomPainter(): BottomPainter = LateBottom { battle }

        override fun stop() {
            snapshot(false)
        }
    }

    /**
     * [Gen3Bottom] from the first frame the art is there: a bottom screen that comes on opens before the emu thread has
     * read the art. Black (nothing drawn) until then.
     */
    private class LateBottom(private val battle: () -> Gen3Battle?) : BottomPainter {
        private var painter: Gen3Bottom? = null
        private var width = 0
        private var height = 0
        private var scale = 1

        override fun resize(widthPx: Int, heightPx: Int, scale: Int) {
            width = widthPx
            height = heightPx
            this.scale = scale
            painter?.resize(widthPx, heightPx, scale)
        }

        override fun frame(target: BottomTarget) {
            val p = painter ?: Gen3Bottom(battle() ?: return).also {
                it.resize(width, height, scale)
                painter = it
            }
            p.frame(target)
        }
    }

    companion object {
        private const val TAG = "EmuThread"

        /** Gen III battles: the text box and command menus are the frame's bottom 48 rows. */
        val BAND = SplitGate.pack(112, 48)

        /** The frontend for a Gen III release it knows; null for any other game. */
        fun detect(game: LoadedGame): Gen3Frontend? = Gen3Game.detect(game.gameCode, game.revision)?.let(::Gen3Frontend)

        /**
         * The battle scene widened ([look]) when the widened picture fits the top screen at the game's pixel size
         * ([topCanvas]); else null, the scene alone (native battle_top.c draws [BattleTop.WIDTH] x [BattleTop.HEIGHT]
         * only). A wider top shows the widened picture with black at its sides.
         */
        fun widenFor(look: BattleTop?, topCanvas: GbaSize): BattleTop? =
            look?.takeIf { topCanvas.width >= BattleTop.WIDTH && topCanvas.height >= BattleTop.HEIGHT }
    }

    /**
     * The top screen's request for one loop: the battle scene cut at [BAND] (widened by [widen]), and what [MenuMirror]
     * settled on. Each of the 16 is made once, so a loop allocates nothing.
     */
    class TopRequests(widen: BattleTop?) {
        private val all = Array(16) { i ->
            TopRequest(
                band = if (i and SCENE != 0) BAND else SplitGate.NONE,
                widen = widen,
                hold = i and HOLD != 0,
                mirror = i and MIRROR != 0,
                keepTop = i and KEEP != 0,
            )
        }

        fun of(scene: Boolean, menus: MenuMirror): TopRequest = all[
            (if (scene) SCENE else 0) or (if (menus.hold) HOLD else 0) or (if (menus.mirror) MIRROR else 0) or
                (if (menus.keep) KEEP else 0)
        ]

        /** The whole frame on the top: no split, no hold, no mirror. */
        val whole: TopRequest get() = all[0]

        private companion object {
            const val SCENE = 1
            const val HOLD = 2
            const val MIRROR = 4
            const val KEEP = 8
        }
    }
}
