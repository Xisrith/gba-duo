package com.khumam.gbaduo.frontend

import com.khumam.gbaduo.frontend.plain.PlainFrontend
import com.khumam.gbaduo.gen3.Gen3Frontend
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test

class FrontendsTest {

    private fun game(code: String, revision: Int) = LoadedGame(code, revision, { 0 }, { 0L })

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
        val session = Frontends.forGame(game("BPRE", 1)).start(game("BPRE", 1), bottom = false)
        assertSame(PlainFrontend, session)
        org.junit.Assert.assertEquals(TopRequest(), session.afterFrames())
        assertSame(null, session.newBottomPainter())
    }
}
