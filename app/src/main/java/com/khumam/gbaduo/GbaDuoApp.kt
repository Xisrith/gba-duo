package com.khumam.gbaduo

import android.app.Activity
import android.app.Application
import android.os.Bundle
import com.khumam.gbaduo.i18n.Language
import com.khumam.gbaduo.i18n.PackText

/** Puts every screen in the chosen language. */
class GbaDuoApp : Application() {

    override fun onCreate() {
        super.onCreate()
        Language.apply(this)
        PackText.configure(this)
        registerActivityLifecycleCallbacks(object : ActivityLifecycleCallbacks {
            // Before each screen builds its views, so its texts come out in the chosen language.
            override fun onActivityPreCreated(activity: Activity, savedInstanceState: Bundle?) = Language.apply(activity)

            override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) {}
            override fun onActivityStarted(activity: Activity) {}
            override fun onActivityResumed(activity: Activity) {}
            override fun onActivityPaused(activity: Activity) {}
            override fun onActivityStopped(activity: Activity) {}
            override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) {}
            override fun onActivityDestroyed(activity: Activity) {}
        })
    }
}
