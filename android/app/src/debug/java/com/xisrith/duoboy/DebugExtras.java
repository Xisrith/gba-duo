package com.xisrith.duoboy;

import android.content.Intent;

import java.io.File;

/**
 * The debug build's intent extras, for scripted device tests (the release build has an empty class of this name). They
 * come with the intent that starts a game, or alone to the running game:
 * <ul>
 * <li>{@code state} (string): a save state loaded at once, a path or a file name in the app's states folder;</li>
 * <li>{@code keys} (string): key presses at frame numbers counted from there, in duo-run's form
 * ({@code "20:A 60:B 90:RIGHT"});</li>
 * <li>{@code frames} (int): freeze the game after that many frames, counted from there (0 or absent: run on);</li>
 * <li>{@code ff} (int): fast-forward locked on at that speed (0 or 1: off; absent: as it is);</li>
 * <li>{@code cc} (int): the colour correction off (0) or on (1; absent: as it is);</li>
 * <li>{@code smooth} (int): the top screen's smoothing off (0) or on (1; absent: as it is).</li>
 * </ul>
 * Every intent with one of these extras starts a new count: the script and the freeze of the one before are gone (as they
 * are when a game starts). An intent with none of them changes nothing.
 */
final class DebugExtras {
    /** Applies debug extras for a fresh launch; {@code state} is already handled by {@link Launch#initialState}. */
    static void applyOnLaunch(Intent intent, File states) {
        apply(intent, states, false);
    }

    /** Applies debug extras (including {@code state}) to an already-running game. */
    static void applyWhilePlaying(Intent intent, File states) {
        apply(intent, states, true);
    }

    private static void apply(Intent intent, File states, boolean includeState) {
        boolean hasState = includeState && intent != null && intent.hasExtra("state");
        if (intent == null || !(hasState || intent.hasExtra("keys") || intent.hasExtra("frames")
                || intent.hasExtra("ff") || intent.hasExtra("cc") || intent.hasExtra("smooth"))) {
            return;
        }
        String state = hasState ? Launch.resolveStatePath(intent.getStringExtra("state"), states) : null;
        debug(state, intent.getStringExtra("keys"), intent.getIntExtra("frames", 0), intent.getIntExtra("ff", -1),
                intent.getIntExtra("cc", -1), intent.getIntExtra("smooth", -1));
    }

    private static native void debug(String state, String keys, int frames, int fast, int correction, int smooth);

    private DebugExtras() {
    }
}
