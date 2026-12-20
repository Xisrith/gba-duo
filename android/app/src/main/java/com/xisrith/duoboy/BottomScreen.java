package com.xisrith.duoboy;

import android.app.Presentation;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.graphics.drawable.ColorDrawable;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

/**
 * The bottom screen while a game runs: a window on the second display, black, holding one surface that the
 * emulation thread draws the core's bottom frame on (the old app's screens/BottomScreen.kt).
 *
 * Not focusable: touching it never takes the controller away from the game on the top screen. A key that reaches it
 * anyway goes to the activity, so the game still gets it.
 */
final class BottomScreen extends Presentation implements SurfaceHolder.Callback {
    private final MainActivity activity;

    private BottomScreen(MainActivity activity, Display display) {
        super(activity, display);
        this.activity = activity;
    }

    /** Opens the bottom screen on the display; null when the display went away before the window opened. */
    static BottomScreen open(MainActivity activity, Display display) {
        BottomScreen screen = new BottomScreen(activity, display);
        try {
            screen.show();
            return screen;
        } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
            Log.w("duoboy", "bottom screen unavailable", e);
            return null;
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        Window window = getWindow();
        // Black from the window's first frame, before the surface has anything on it.
        window.setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
        WindowManager.LayoutParams attributes = window.getAttributes();
        attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        window.setAttributes(attributes);
        // The whole display: no status bar, no navigation bar.
        window.setDecorFitsSystemWindows(false);
        WindowInsetsController insets = window.getDecorView().getWindowInsetsController();
        if (insets != null) {
            insets.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            insets.hide(WindowInsets.Type.systemBars());
        }
        SurfaceView view = new SurfaceView(getContext());
        view.getHolder().setFormat(PixelFormat.RGBX_8888);
        view.getHolder().addCallback(this);
        setContentView(view);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        return activity.gameKey(event) || super.dispatchKeyEvent(event);
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        Native.setSurface(Native.BOTTOM, holder.getSurface());
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        Native.setSurface(Native.BOTTOM, null);
    }
}
