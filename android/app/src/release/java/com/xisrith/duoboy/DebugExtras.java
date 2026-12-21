package com.xisrith.duoboy;

import android.content.Intent;

import java.io.File;

/** The release build takes no debug extras (src/debug has the class that does). */
final class DebugExtras {
    static void apply(Intent intent, File states, boolean includeState) {
    }

    private DebugExtras() {
    }
}
