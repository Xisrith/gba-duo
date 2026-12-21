package com.xisrith.duoboy;

import android.view.Surface;

/** The libretro frontend in C (src/main/c/main.c says what each call does). Main thread only. */
final class Native {
    static {
        System.loadLibrary("duoboy");
    }

    /** {@link #setSurface}'s screens. */
    static final int TOP = 0, BOTTOM = 1;

    /** {@link #setPaused}'s reasons: the menu is open; the app is not in the foreground. */
    static final int PAUSE_MENU = 1, PAUSE_AWAY = 2;

    static native boolean start(String rom, String saveDirectory, String initialState, String autoState);

    static native void stop();

    static native void setSurface(int screen, Surface surface);

    static native void setScreens(int topWidth, int topHeight, float topXdpi, float topYdpi,
            int bottomWidth, int bottomHeight, float bottomXdpi, float bottomYdpi);

    static native void setPaused(int reason, boolean paused);

    static native boolean key(int keyCode, boolean down);

    static native void releaseKeys();

    static native boolean state(String path, boolean save);

    static native void setFastForward(int speed);

    private Native() {
    }
}
