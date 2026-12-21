package com.xisrith.duoboy;

import android.content.Intent;

import java.io.File;

/** The release build takes no debug extras (src/debug has the class that does). */
final class DebugExtras {
    static void applyOnLaunch(Intent intent, File states) {
    }

    static void applyWhilePlaying(Intent intent, File states) {
    }

    private DebugExtras() {
    }
}
