package com.khumam.gbaduo.screens

import android.content.Context
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class BottomScreenSettingsTest {

    private val context: Context = ApplicationProvider.getApplicationContext()

    @Test fun onUntilTurnedOff() {
        assertTrue(BottomScreenSettings.enabled(context))
        BottomScreenSettings.setEnabled(context, false)
        assertFalse(BottomScreenSettings.enabled(context))
    }

    @Test fun theOldCompanionOffIsKeptAsBottomScreenOff() {
        context.getSharedPreferences("companion", Context.MODE_PRIVATE).edit().putString("mode", "off").commit()
        assertFalse(BottomScreenSettings.enabled(context))
        assertFalse(context.getSharedPreferences("companion", Context.MODE_PRIVATE).contains("mode"))
        assertFalse("still off once the old setting is gone", BottomScreenSettings.enabled(context))
    }

    @Test fun theOtherOldCompanionModesMeanOn() {
        assertTrue(BottomScreenSettings.enabledByOldMode("active"))
        assertTrue(BottomScreenSettings.enabledByOldMode("blank_art"))
        assertTrue(BottomScreenSettings.enabledByOldMode(null))
        assertFalse(BottomScreenSettings.enabledByOldMode("off"))
    }

    @Test fun pixelSizeIsAutoUntilPicked() {
        assertNull(BottomScreenSettings.scaleOverride(context))
        BottomScreenSettings.setScaleOverride(context, 5)
        assertEquals(5, BottomScreenSettings.scaleOverride(context))
        BottomScreenSettings.setScaleOverride(context, null)
        assertNull(BottomScreenSettings.scaleOverride(context))
    }
}
