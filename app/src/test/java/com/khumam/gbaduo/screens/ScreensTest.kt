package com.khumam.gbaduo.screens

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class ScreensTest {

    @Test
    fun `the bottom screen is the first presentation display besides the top one`() {
        assertEquals(2, Screens.bottomId(listOf(2)))
        assertEquals(3, Screens.bottomId(listOf(0, 3, 4)))
    }

    @Test
    fun `one screen has no bottom screen`() {
        assertNull(Screens.bottomId(emptyList()))
        assertNull(Screens.bottomId(listOf(0)))
    }

    @Test
    fun `a bottom screen switched off does not count`() {
        assertNull(Screens.bottomId(listOf(0, 1), offIds = listOf(1)))
        assertEquals(2, Screens.bottomId(listOf(1, 2), offIds = listOf(1)))
    }
}
