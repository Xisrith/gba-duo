package com.khumam.gbaduo.frontend.plain

import com.khumam.gbaduo.frontend.BottomPainter
import com.khumam.gbaduo.frontend.Frontend
import com.khumam.gbaduo.frontend.FrontendSession
import com.khumam.gbaduo.frontend.LoadedGame
import com.khumam.gbaduo.frontend.TopRequest

/** Every game without a frontend of its own: the game whole on the top screen, the bottom screen black. */
object PlainFrontend : Frontend, FrontendSession {
    private val whole = TopRequest()

    override fun start(game: LoadedGame, bottom: Boolean): FrontendSession = this

    override fun afterFrames(): TopRequest = whole

    override fun newBottomPainter(): BottomPainter? = null

    override fun stop() {}
}
