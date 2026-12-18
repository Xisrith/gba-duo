package com.khumam.gbaduo.gen3

import android.util.Log
import com.khumam.gbaduo.emu.SplitGate
import com.khumam.gbaduo.frontend.BottomPainter
import com.khumam.gbaduo.frontend.Frontend
import com.khumam.gbaduo.frontend.FrontendSession
import com.khumam.gbaduo.frontend.LoadedGame
import com.khumam.gbaduo.frontend.TopRequest
import com.khumam.gbaduo.frontend.plain.PlainFrontend

/**
 * The Gen III frontend (FireRed, LeafGreen, Emerald; Ruby and Sapphire's battle band): in a battle the top screen shows
 * the scene and the bottom screen the battle's windows rebuilt from the ROM's art; the Bag and the party on the bottom
 * screen while the top holds its picture; the idle party outside them ([Gen3Bottom]).
 */
class Gen3Frontend private constructor(private val game: Gen3Game) : Frontend {

    override fun start(game: LoadedGame, bottom: Boolean): FrontendSession {
        if (!bottom) return PlainFrontend.start(game, bottom)
        val started = System.nanoTime()
        // The battle UI's art, read from the ROM once now: the bottom screen builds every picture from it.
        val battle = Gen3Battle.load(this.game, game.read8) { address, length -> Gen3Native.romBytes(address, length) }
        val ms = (System.nanoTime() - started) / 1_000_000
        Log.i(TAG, "Gen III frontend: ${this.game.name}, art ${if (battle.assets != null) "loaded" else "not mapped"} in $ms ms")
        return Session(battle, game.read8, game.read32)
    }

    private class Session(
        private val battle: Gen3Battle,
        private val read8: (Long) -> Int,
        private val read32: (Long) -> Long,
    ) : FrontendSession {
        /** The game's full-screen menus on the bottom screen while the top holds. */
        private val menuMirror = MenuMirror()
        private val requests = TopRequests(battle.game.battleTop)
        private var snapshots = false

        /**
         * After the frames of one loop: whether the last frame is a battle scene (the split), and the full-screen
         * menus, into [menuMirror]. The snapshot channel starts with the first loop's.
         */
        override fun afterFrames(): TopRequest {
            if (!snapshots) {
                snapshots = true
                Gen3Native.snapshotEnable(true)
            }
            val scene = battle.isBattleScene(read8, read32)
            battle.stepMenus(menuMirror, read8, read32)
            return requests.of(scene, menuMirror)
        }

        override fun newBottomPainter(): BottomPainter = Gen3Bottom(battle)

        override fun stop() {
            Gen3Native.snapshotEnable(false)
        }
    }

    companion object {
        private const val TAG = "EmuThread"

        /** Gen III battles: the text box and command menus are the frame's bottom 48 rows. */
        val BAND = SplitGate.pack(112, 48)

        /** The frontend for a Gen III release it knows; null for any other game. */
        fun detect(game: LoadedGame): Gen3Frontend? = Gen3Game.detect(game.gameCode, game.revision)?.let(::Gen3Frontend)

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

        private companion object {
            const val SCENE = 1
            const val HOLD = 2
            const val MIRROR = 4
            const val KEEP = 8
        }
    }
}
