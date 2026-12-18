package com.khumam.gbaduo.frontend

import com.khumam.gbaduo.frontend.plain.PlainFrontend
import com.khumam.gbaduo.gen3.Gen3Frontend

/** Picks the frontend for a loaded game: the Gen III one for a release it knows, else the plain one. */
object Frontends {
    fun forGame(game: LoadedGame): Frontend = Gen3Frontend.detect(game) ?: PlainFrontend
}
