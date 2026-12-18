package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.screens.ScreenInfo
import com.khumam.gbaduo.screens.ScreenProfile
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class Gen3FrontendTest {

    private fun topCanvas(w: Int, h: Int) = ScreenProfile(ScreenInfo(0, w, h, 320f, 320f, 60f), null).topCanvas

    @Test
    fun theBattleSceneIsWidenedWhereThePictureFits() {
        assertEquals(BattleTop.FRLG, Gen3Frontend.widenFor(BattleTop.FRLG, topCanvas(1920, 1080))) // 284x160
        assertEquals(BattleTop.EMERALD, Gen3Frontend.widenFor(BattleTop.EMERALD, topCanvas(2400, 1080))) // 355x160
    }

    @Test
    fun aNarrowerTopShowsTheSceneAlone() {
        assertNull(Gen3Frontend.widenFor(BattleTop.FRLG, topCanvas(640, 480))) // 240x180
        assertNull(Gen3Frontend.widenFor(BattleTop.FRLG, topCanvas(1920, 1280))) // 3:2, 240x160
        assertNull(Gen3Frontend.widenFor(null, topCanvas(1920, 1080))) // Ruby / Sapphire: never widened
    }
}
