package com.khumam.gbaduo.achievements

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class HardcoreModeTest {

    @Test
    fun unlocksStaySoftcoreUntilRetroAchievementsApprovesTheApp() {
        assertFalse(HardcoreMode.unlocksAsHardcore(hardcore = true, approved = false))
        assertTrue(HardcoreMode.unlocksAsHardcore(hardcore = true, approved = true))
        assertFalse(HardcoreMode.unlocksAsHardcore(hardcore = false, approved = true))
    }
}
