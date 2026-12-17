package com.khumam.gbaduo.i18n

import android.app.Application
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import androidx.core.view.children
import androidx.test.core.app.ApplicationProvider
import com.khumam.gbaduo.R
import com.khumam.gbaduo.library.LibraryActivity
import com.khumam.gbaduo.settings.SettingsActivity
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.shadows.ShadowDialog

@RunWith(RobolectricTestRunner::class)
class LanguageChooserTest {
    private val app = ApplicationProvider.getApplicationContext<Application>()

    @After
    fun reset() {
        Language.set(app, AppLanguage.SYSTEM)
        Language.apply(app)
        PackText.configure(app)
    }

    /** Screens already open keep their old texts, so choosing a language opens the library again. */
    @Test
    fun choosingALanguageReopensTheLibrary() {
        val activity = Robolectric.buildActivity(SettingsActivity::class.java).setup().get()
        click(activity.window.decorView, activity.getString(R.string.language_title))
        shadowOf(activity.mainLooper).idle()

        click(ShadowDialog.getLatestDialog().window!!.decorView, activity.getString(R.string.language_spanish))
        shadowOf(activity.mainLooper).idle()

        assertEquals(AppLanguage.SPANISH, Language.get(app))
        assertEquals(LibraryActivity::class.java.name, shadowOf(activity).nextStartedActivity.component!!.className)
    }

    private fun click(root: View, text: String) {
        var view: View? = find(root, text) ?: error("no view says '$text'")
        while (view != null && !view.hasOnClickListeners()) view = view.parent as? View
        checkNotNull(view) { "nothing around '$text' takes a click" }.performClick()
    }

    private fun find(view: View, text: String): TextView? = when {
        view is TextView && view.text.toString().contains(text, ignoreCase = true) -> view
        view is ViewGroup -> view.children.firstNotNullOfOrNull { find(it, text) }
        else -> null
    }
}
