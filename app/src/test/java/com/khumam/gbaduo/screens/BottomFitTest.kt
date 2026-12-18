package com.khumam.gbaduo.screens

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class BottomFitTest {

    @Test
    fun retroidPocketDuoLiteAtSix() {
        // 213x160 at 6 is 1278x960: one spare column each side, as the drawing code has always put it
        assertEquals(Placement(1, 0, 1279, 960), BottomFit.place(213, 160, 1280, 960, 6))
    }

    @Test
    fun aBiggerCanvasCentresThePicture() {
        // a manual scale of 4 on the Retroid: a 320x240 canvas, the 213x160 picture in its middle at 4
        assertEquals(Placement(214, 160, 1066, 800), BottomFit.place(213, 160, 1280, 960, 4))
    }

    @Test
    fun aScaleTooBigForTheSurfaceTakesTheBiggestThatFits() {
        assertEquals(Placement(1, 0, 1279, 960), BottomFit.place(213, 160, 1280, 960, 8))
        assertEquals(Placement(107, 0, 533, 320), BottomFit.place(213, 160, 640, 320, 3))
    }

    @Test
    fun aSurfaceSmallerThanThePictureShrinksIt() {
        val at = BottomFit.place(213, 160, 200, 100, 6)
        assertTrue(at.left >= 0 && at.top >= 0 && at.right <= 200 && at.bottom <= 100)
        assertEquals(100, at.height)
    }

    @Test
    fun nothingToPlaceIsEmpty() {
        assertEquals(Placement(0, 0, 0, 0), BottomFit.place(213, 160, 0, 0, 6))
    }

    @Test
    fun scaleZeroOrLessIsOne() {
        assertEquals(Placement(533, 400, 746, 560), BottomFit.place(213, 160, 1280, 960, 0))
    }
}
