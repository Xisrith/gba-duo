package com.khumam.gbaduo.frontend

import com.khumam.gbaduo.frontend.plain.PlainFrontend
import com.khumam.gbaduo.gen3.Gen3Frontend
import com.khumam.gbaduo.screens.ScreenInfo
import com.khumam.gbaduo.screens.ScreenProfile
import com.khumam.gbaduo.emu.SplitGate
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test

class FrontendsTest {

    private fun game(code: String, revision: Int) = LoadedGame(code, revision, { 0 }, { 0L })

    private val topOnly = ScreenProfile(ScreenInfo(0, 1920, 1080, 320f, 320f, 60f), null)

    @Test
    fun aKnownGenIIIReleaseGetsTheGenIIIFrontend() {
        for ((code, revision) in listOf("BPRE" to 1, "BPGE" to 1, "BPEE" to 0, "AXVE" to 2, "AXPE" to 2)) {
            assertTrue(code, Frontends.forGame(game(code, revision)) is Gen3Frontend)
        }
    }

    @Test
    fun everyOtherGameGetsThePlainOne() {
        assertSame(PlainFrontend, Frontends.forGame(game("BPRE", 0))) // FireRed 1.0: not mapped
        assertSame(PlainFrontend, Frontends.forGame(game("AGBJ", 0)))
        assertSame(PlainFrontend, Frontends.forGame(game("", 0))) // GB / GBC
    }

    @Test
    fun withoutABottomScreenAGenIIIGameStaysWholeOnTheTop() {
        // (no art is read and no snapshot taken until a bottom screen comes: nothing here reaches the native core)
        val session = Frontends.forGame(game("BPRE", 1)).start(game("BPRE", 1), topOnly)
        repeat(3) {
            val request = session.afterFrames()
            assertEquals(SplitGate.NONE, request.band)
            assertFalse(request.hold || request.mirror || request.keepTop)
        }
        assertEquals(TopFit.FIT_HEIGHT, session.topFit)
        session.screensChanged(topOnly)
        session.stop()
    }

    @Test
    fun plainGamesKeepThePlayersPictureSettings() {
        assertEquals(TopFit.USER_SETTINGS, PlainFrontend.start(game("AGBJ", 0), topOnly).topFit)
    }
}
