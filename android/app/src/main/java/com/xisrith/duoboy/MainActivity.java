package com.xisrith.duoboy;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.PixelFormat;
import android.graphics.Typeface;
import android.hardware.display.DisplayManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.ArrayAdapter;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;

/**
 * The whole app (spec 9). Started with a game (see {@link Launch}) it plays it: the top screen is this activity's
 * surface, the bottom screen a {@link BottomScreen} on the second display, both drawn by the emulation thread
 * ({@link Native}). Started on its own it lists the ROM folder, with the app's one setting (the save folder) above it.
 * Back opens the in-game menu.
 */
public final class MainActivity extends Activity implements SurfaceHolder.Callback, DisplayManager.DisplayListener {
    /** The one ROM folder the file list shows. */
    private static final File ROMS = new File("/storage/emulated/0/ROMs/gba");
    private static final String SAVE_FOLDER = "save_folder";
    private static final String FAST_FORWARD_SPEED = "fast_forward_speed";
    private static final String[] LAUNCH_POPUP = {"Resume", "Launch"};

    /** How often and how far apart {@link #updateScreens} looks again for a bottom screen that is off: 3 seconds. */
    private static final int RECHECKS = 12;
    private static final long RECHECK_MS = 250;

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable recheck = this::updateScreens;
    private SharedPreferences preferences;
    private DisplayManager displays;

    private boolean playing;
    /** The game was picked from the file list: Quit goes back to it instead of leaving the app. */
    private boolean fromList;
    /** Between onStart and onStop: the bottom screen is only up while the app is. */
    private boolean visible;
    private File stateFile;
    private File autoStateFile;
    /** The list or message on screen, to draw again when the app comes back (a permission may have changed). */
    private Runnable screen;
    /** What Back does on a list or message; null: leave the app. */
    private Runnable onBack;

    private FrameLayout listRoot;
    private ListView listView;
    private LaunchPopup launchPopup;

    private PauseMenuModel pauseMenu;
    private PauseMenuView menu;
    /** Game keys that are down, so that their repeats are swallowed without pressing them again. */
    private final HashSet<Integer> held = new HashSet<>();

    private BottomScreen bottom;
    private String bottomKey = "";
    private int rechecks;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        preferences = getSharedPreferences("duoboy", MODE_PRIVATE);
        displays = getSystemService(DisplayManager.class);
        Window window = getWindow();
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        WindowManager.LayoutParams attributes = window.getAttributes();
        attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        window.setAttributes(attributes);
        window.setDecorFitsSystemWindows(false);
        WindowInsetsController insets = window.getDecorView().getWindowInsetsController();
        if (insets != null) {
            insets.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            insets.hide(WindowInsets.Type.systemBars());
        }
        displays.registerDisplayListener(this, handler);
        open(getIntent());
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        open(intent);
    }

    /** The intent's game, or without one the file list (a running game plays on). */
    private void open(Intent intent) {
        String target = Launch.target(intent);
        if (target == null) {
            if (playing) {
                DebugExtras.applyWhilePlaying(intent, statesFolder());
            } else {
                showRoms();
            }
            return;
        }
        fromList = false;
        try {
            play(Launch.file(this, target), intent, null);
        } catch (IOException e) {
            quitGame();
            showMessage(e.getMessage(), () -> open(getIntent()));
        }
    }

    // ---- the game ----

    private File savesFolder() {
        String chosen = preferences.getString(SAVE_FOLDER, null);
        return chosen == null ? new File(getFilesDir(), "saves") : new File(chosen);
    }

    private File statesFolder() {
        return new File(getFilesDir(), "states");
    }

    private int savedFastSpeed() {
        return PauseMenuModel.sanitizeFastSpeed(
                preferences.getInt(FAST_FORWARD_SPEED, PauseMenuModel.DEFAULT_FAST_SPEED));
    }

    private void play(File rom, Intent intent, String initialState) {
        quitGame();
        clearListUi();
        File saves = savesFolder();
        saves.mkdirs();
        File states = statesFolder();
        states.mkdirs();
        String name = rom.getName();
        stateFile = Launch.stateFile(states, rom);
        autoStateFile = Launch.autoStateFile(states, rom);

        FrameLayout root = new FrameLayout(this);
        SurfaceView top = new SurfaceView(this);
        top.getHolder().setFormat(PixelFormat.RGBX_8888);
        top.getHolder().addCallback(this);
        root.addView(top);
        pauseMenu = new PauseMenuModel(savedFastSpeed());
        menu = new PauseMenuView(this, PauseMenuModel.gameTitle(name));
        root.addView(menu);
        setContentView(root);
        screen = null;
        onBack = null;

        playing = true;
        updateScreens(); // the canvases, before the game loads
        String startState = initialState != null ? initialState : Launch.initialState(intent, states, rom);
        DebugExtras.applyOnLaunch(intent, states);
        if (!Native.start(rom.getPath(), saves.getPath(), startState, autoStateFile.getPath())) {
            quitGame(false);
            showMessage("Cannot start " + name + " with its save in " + saves, fromList ? this::showRoms : () -> open(getIntent()));
            return;
        }
        Native.setFastForward(pauseMenu.fastSpeed());
    }

    /** Saves the current session into its dedicated auto-resume slot, leaving the manual save state untouched. */
    private void saveAutoState() {
        if (playing && autoStateFile != null) {
            Native.state(autoStateFile.getPath(), true);
        }
    }

    /** Unloads the game (saving the auto-resume state and closing the in-game save) and takes the bottom screen down. */
    private void quitGame() {
        quitGame(true);
    }

    private void quitGame(boolean saveAuto) {
        if (!playing) {
            return;
        }
        if (saveAuto) {
            saveAutoState();
        }
        playing = false;
        Native.stop();
        updateScreens();
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        Native.setSurface(Native.TOP, holder.getSurface());
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        Native.setSurface(Native.TOP, null);
    }

    // ---- the two screens ----

    @Override
    public void onDisplayAdded(int displayId) {
        rechecks = 0;
        updateScreens();
    }

    @Override
    public void onDisplayRemoved(int displayId) {
        rechecks = 0;
        updateScreens();
    }

    @Override
    public void onDisplayChanged(int displayId) {
        if (displayId != Display.DEFAULT_DISPLAY) {
            rechecks = 0;
            updateScreens();
        }
    }

    /**
     * The bottom screen is the first other display Android offers for presentations that is not switched off (the old
     * app's screens/Screens.kt). After a display came, went or changed, and as the game starts or the app comes or
     * goes: the bottom screen's window opened or closed as needed, and the core told both displays' sizes.
     */
    private void updateScreens() {
        handler.removeCallbacks(recheck);
        Display found = null;
        boolean off = false;
        for (Display display : displays.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (display.getDisplayId() == Display.DEFAULT_DISPLAY) {
                continue;
            }
            if (display.getState() == Display.STATE_OFF) {
                off = true;
            } else if (found == null) {
                found = display;
            }
        }
        if (!playing) {
            found = null;
        } else if (found == null && off && rechecks++ < RECHECKS) {
            // A screen switched back on comes back as "added" while still off, and Android does not always send the
            // change to on that follows (GammaOS on the Retroid Pocket Duo Lite drops it every other time).
            handler.postDelayed(recheck, RECHECK_MS);
        }
        DisplayMetrics low = found == null ? null : metrics(found);
        String key = found == null || !visible ? "" : found.getDisplayId() + ":" + low.widthPixels + "x" + low.heightPixels;
        if (!key.equals(bottomKey)) {
            if (bottom != null) {
                bottom.dismiss();
            }
            bottom = key.isEmpty() ? null : BottomScreen.open(this, found);
            bottomKey = bottom == null ? "" : key;
        }
        if (playing) {
            // Also while the app is away with its bottom window down: the core keeps its canvases, and the window gets
            // the last picture again when it comes back.
            DisplayMetrics top = metrics(displays.getDisplay(Display.DEFAULT_DISPLAY));
            Native.setScreens(top.widthPixels, top.heightPixels, top.xdpi, top.ydpi, low == null ? 0 : low.widthPixels,
                    low == null ? 0 : low.heightPixels, low == null ? 0 : low.xdpi, low == null ? 0 : low.ydpi);
        }
    }

    /** The display's real size in its current rotation (system bars included) and the OEM's dots per inch. */
    @SuppressWarnings("deprecation") // the replacement (WindowMetrics) has no dpi
    private static DisplayMetrics metrics(Display display) {
        DisplayMetrics metrics = new DisplayMetrics();
        display.getRealMetrics(metrics);
        return metrics;
    }

    // ---- keys and the menu ----

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (gameKey(event)) {
            return true;
        }
        if (launchPopup != null && launchPopup.onKey(event)) {
            return true;
        }
        if (!playing && onBack != null && event.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_UP) {
                onBack.run();
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    /** A key while a game runs, from this window or the bottom screen's: the menu's, or the game's. */
    boolean gameKey(KeyEvent event) {
        int code = event.getKeyCode();
        if (!playing || (event.getAction() != KeyEvent.ACTION_DOWN && event.getAction() != KeyEvent.ACTION_UP)) {
            return false;
        }
        boolean down = event.getAction() == KeyEvent.ACTION_DOWN;
        boolean pressed = down && event.getRepeatCount() == 0;
        if (menu != null && menu.getVisibility() == View.VISIBLE) {
            return menuKey(code, pressed);
        }
        if (code == KeyEvent.KEYCODE_BACK) { // as in the old app: Back opens the menu
            if (pressed) {
                openMenu();
            }
            return true;
        }
        if (down && !pressed) {
            return held.contains(code);
        }
        boolean ours = Native.key(code, down);
        if (ours && down) {
            held.add(code);
        } else {
            held.remove(code);
        }
        return ours;
    }

    private boolean menuKey(int code, boolean pressed) {
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_UP:
            case KeyEvent.KEYCODE_DPAD_DOWN:
                if (pressed) {
                    pauseMenu.move(code == KeyEvent.KEYCODE_DPAD_UP ? -1 : 1);
                    menu.render(pauseMenu);
                }
                return true;
            case KeyEvent.KEYCODE_DPAD_LEFT:
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                if (pressed && pauseMenu.selectedAction() == PauseMenuModel.Action.FAST_FORWARD) {
                    cycleFastSpeed(code == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : 1);
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_A:
            case KeyEvent.KEYCODE_DPAD_CENTER:
            case KeyEvent.KEYCODE_ENTER:
                if (pressed) {
                    choose(pauseMenu.selectedAction());
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_B:
            case KeyEvent.KEYCODE_BACK:
                if (pressed) {
                    closeMenu();
                }
                return true;
            default:
                return KeyEvent.isGamepadButton(code);
        }
    }

    /** Lifts held keys first, so nothing stays pressed while the menu has the keys; the game stands still under it. */
    private void openMenu() {
        releaseKeys();
        Native.setPaused(Native.PAUSE_MENU, true);
        boolean exists = stateFile.isFile();
        pauseMenu.open(exists, exists ? stateFile.lastModified() : 0L);
        menu.render(pauseMenu);
        menu.setVisibility(View.VISIBLE);
    }

    private void closeMenu() {
        menu.setVisibility(View.GONE);
        Native.setPaused(Native.PAUSE_MENU, false);
    }

    private void choose(PauseMenuModel.Action action) {
        String path = stateFile.getPath();
        switch (action) {
            case RESUME:
                closeMenu();
                break;
            case SAVE_STATE: {
                boolean ok = Native.state(path, true);
                boolean exists = stateFile.isFile();
                pauseMenu.onSaveResult(ok, exists, exists ? stateFile.lastModified() : 0L);
                menu.render(pauseMenu);
                break;
            }
            case LOAD_STATE: {
                boolean exists = stateFile.isFile();
                boolean ok = exists && Native.state(path, false);
                pauseMenu.onLoadAttempt(exists, ok);
                menu.render(pauseMenu);
                break;
            }
            case FAST_FORWARD:
                cycleFastSpeed(1);
                break;
            case QUIT:
                quitGame();
                if (fromList) {
                    showRoms();
                } else {
                    finish();
                }
                break;
        }
    }

    private void cycleFastSpeed(int delta) {
        int speed = pauseMenu.cycleFastSpeed(delta);
        preferences.edit().putInt(FAST_FORWARD_SPEED, speed).apply();
        Native.setFastForward(speed);
        menu.render(pauseMenu);
    }

    private void releaseKeys() {
        held.clear();
        Native.releaseKeys();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (!hasFocus) {
            releaseKeys(); // a key released after the focus moved elsewhere would never reach us and stay held
        }
    }

    // ---- coming and going ----

    @Override
    protected void onStart() {
        super.onStart();
        visible = true;
        rechecks = 0;
        updateScreens();
    }

    /** Back from another screen (All files access, perhaps): the list or message is made again. */
    @Override
    protected void onRestart() {
        super.onRestart();
        if (!playing && screen != null) {
            screen.run();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (playing) {
            Native.setPaused(Native.PAUSE_AWAY, false);
        }
    }

    /** Home, another app, the screen off: the game and the sound stop, the in-game save flushes, and auto-state saves. */
    @Override
    protected void onPause() {
        super.onPause();
        if (playing) {
            releaseKeys();
            Native.setPaused(Native.PAUSE_AWAY, true);
            saveAutoState();
        }
    }

    @Override
    protected void onStop() {
        visible = false;
        updateScreens(); // the bottom screen goes to the background with the game instead of staying up
        super.onStop();
    }

    @Override
    protected void onDestroy() {
        displays.unregisterDisplayListener(this);
        handler.removeCallbacks(recheck);
        quitGame();
        super.onDestroy();
    }

    // ---- without a game: the file list, the save folder, a message ----

    private void clearListUi() {
        dismissLaunchPopup();
        listRoot = null;
        listView = null;
    }

    private void showList(String title, List<String> labels, List<Runnable> actions) {
        clearListUi();
        FrameLayout root = new FrameLayout(this);
        ListView list = new ListView(this);
        TextView header = new TextView(this);
        header.setText(title);
        header.setTextSize(20);
        header.setPadding(32, 32, 32, 32);
        list.addHeaderView(header, null, false);
        list.setAdapter(new ArrayAdapter<>(this, android.R.layout.simple_list_item_1, labels));
        list.setOnItemClickListener((parent, view, position, id) -> actions.get((int) id).run());
        root.addView(list, new FrameLayout.LayoutParams(-1, -1));
        listRoot = root;
        listView = list;
        setContentView(root);
        list.requestFocus();
    }

    private void pickRom(File rom) {
        File autoState = Launch.autoStateFile(statesFolder(), rom);
        if (autoState.isFile()) {
            showLaunchPopup(rom, autoState);
        } else {
            fromList = true;
            play(rom, null, null);
        }
    }

    /** Compact controller-driven Resume / Launch prompt over the ROM list when an auto-resume state exists. */
    private void showLaunchPopup(File rom, File autoState) {
        dismissLaunchPopup();
        if (listRoot == null) {
            fromList = true;
            play(rom, null, autoState.getPath());
            return;
        }
        launchPopup = new LaunchPopup(rom, autoState);
        listRoot.addView(launchPopup.scrim, new FrameLayout.LayoutParams(-1, -1));
        launchPopup.scrim.requestFocus();
    }

    private void dismissLaunchPopup() {
        if (launchPopup == null) {
            return;
        }
        if (listRoot != null) {
            listRoot.removeView(launchPopup.scrim);
        }
        launchPopup = null;
        if (listView != null) {
            listView.requestFocus();
        }
    }

    private final class LaunchPopup {
        final LinearLayout scrim;
        final LinearLayout card;
        final File rom;
        final File autoState;
        int at;
        int downKey;

        LaunchPopup(File rom, File autoState) {
            this.rom = rom;
            this.autoState = autoState;

            scrim = new LinearLayout(MainActivity.this);
            scrim.setOrientation(LinearLayout.VERTICAL);
            scrim.setGravity(Gravity.CENTER);
            scrim.setBackgroundColor(0xC0000000);
            scrim.setFocusable(true);
            scrim.setFocusableInTouchMode(true);
            scrim.setClickable(true);
            scrim.setOnClickListener(view -> dismissLaunchPopup());

            card = new LinearLayout(MainActivity.this);
            card.setOrientation(LinearLayout.VERTICAL);
            card.setBackgroundColor(0xF0181818);
            card.setPadding(48, 32, 48, 32);
            card.setClickable(true);

            TextView title = new TextView(MainActivity.this);
            title.setText(Launch.baseName(rom));
            title.setTextSize(16);
            title.setTypeface(Typeface.MONOSPACE);
            title.setTextColor(0xFFB0B0B0);
            title.setPadding(16, 0, 16, 20);
            card.addView(title, new LinearLayout.LayoutParams(-2, -2));

            for (int i = 0; i < LAUNCH_POPUP.length; i++) {
                final int index = i;
                TextView row = new TextView(MainActivity.this);
                row.setTextSize(28);
                row.setTypeface(Typeface.MONOSPACE);
                row.setPadding(16, 14, 16, 14);
                row.setOnClickListener(view -> choose(index));
                card.addView(row, new LinearLayout.LayoutParams(-2, -2));
            }
            scrim.addView(card, new LinearLayout.LayoutParams(-2, -2));
            draw();
        }

        void draw() {
            for (int i = 0; i < LAUNCH_POPUP.length; i++) {
                TextView row = (TextView) card.getChildAt(i + 1);
                row.setText((i == at ? "> " : "  ") + LAUNCH_POPUP[i]);
                row.setTextColor(i == at ? 0xFFFFFFFF : 0xFF909090);
            }
        }

        boolean onKey(KeyEvent event) {
            int action = event.getAction();
            if (action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP) {
                return false;
            }
            int code = event.getKeyCode();
            if (code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN
                    || code == KeyEvent.KEYCODE_VOLUME_MUTE || code == KeyEvent.KEYCODE_POWER) {
                return false;
            }
            boolean pressed = action == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0;
            switch (code) {
                case KeyEvent.KEYCODE_DPAD_UP:
                case KeyEvent.KEYCODE_DPAD_DOWN:
                    if (pressed) {
                        at = (at + (code == KeyEvent.KEYCODE_DPAD_UP ? LAUNCH_POPUP.length - 1 : 1))
                                % LAUNCH_POPUP.length;
                        draw();
                    }
                    return true;
                case KeyEvent.KEYCODE_BUTTON_A:
                case KeyEvent.KEYCODE_DPAD_CENTER:
                case KeyEvent.KEYCODE_ENTER:
                    if (pressed) {
                        downKey = code;
                    } else if (action == KeyEvent.ACTION_UP && downKey == code) {
                        downKey = 0;
                        choose(at);
                    }
                    return true;
                case KeyEvent.KEYCODE_BUTTON_B:
                case KeyEvent.KEYCODE_BACK:
                case KeyEvent.KEYCODE_ESCAPE:
                    if (pressed) {
                        downKey = code;
                    } else if (action == KeyEvent.ACTION_UP && downKey == code) {
                        downKey = 0;
                        dismissLaunchPopup();
                    }
                    return true;
                default:
                    return true;
            }
        }

        void choose(int item) {
            dismissLaunchPopup();
            fromList = true;
            play(rom, null, item == 0 ? autoState.getPath() : null);
        }
    }

    /** The ROM folder's games; above them the app's one setting. */
    private void showRoms() {
        screen = this::showRoms;
        onBack = null;
        List<String> labels = new ArrayList<>();
        List<Runnable> actions = new ArrayList<>();
        String saves = preferences.getString(SAVE_FOLDER, null);
        labels.add("Save folder: " + (saves == null ? "app storage (default)" : saves));
        actions.add(() -> showFolders(new File(saves == null ? "/storage/emulated/0" : saves)));
        if (!Environment.isExternalStorageManager()) {
            labels.add("Allow All files access, to list " + ROMS);
            actions.add(this::askAllFiles);
        }
        File[] files = ROMS.listFiles();
        if (files != null) {
            Arrays.sort(files);
            for (File file : files) {
                if (file.isFile() && Launch.isRom(file.getName())) {
                    labels.add(file.getName());
                    actions.add(() -> pickRom(file));
                }
            }
        }
        showList("duoboy    " + ROMS, labels, actions);
    }

    /** The one setting: where the core keeps the in-game saves. A folder outside the app needs All files access. */
    private void showFolders(File folder) {
        screen = () -> showFolders(folder);
        onBack = this::showRoms;
        List<String> labels = new ArrayList<>();
        List<Runnable> actions = new ArrayList<>();
        labels.add("Use app storage (default)");
        actions.add(() -> {
            preferences.edit().remove(SAVE_FOLDER).apply();
            showRoms();
        });
        labels.add("Use this folder: " + folder);
        actions.add(() -> {
            preferences.edit().putString(SAVE_FOLDER, folder.getPath()).apply();
            showRoms();
        });
        if (folder.getParentFile() != null) {
            labels.add("..");
            actions.add(() -> showFolders(folder.getParentFile()));
        }
        File[] files = folder.listFiles();
        if (files != null) {
            Arrays.sort(files);
            for (File file : files) {
                if (file.isDirectory()) {
                    labels.add(file.getName() + "/");
                    actions.add(() -> showFolders(file));
                }
            }
        }
        showList("Save folder" + (Environment.isExternalStorageManager() ? "" : "    (needs All files access)"), labels, actions);
    }

    /** A game that cannot be read or started. A opens All files access when that is missing; coming back tries again. */
    private void showMessage(String message, Runnable again) {
        clearListUi();
        screen = again;
        onBack = fromList ? this::showRoms : null;
        boolean allowed = Environment.isExternalStorageManager();
        TextView text = new TextView(this);
        text.setText(message + (allowed ? "" : "\n\nduoboy reads games by their path: press A to allow All files access."));
        text.setTextSize(20);
        text.setGravity(Gravity.CENTER);
        text.setPadding(64, 64, 64, 64);
        if (!allowed) {
            text.setFocusable(true);
            text.setOnClickListener(view -> askAllFiles());
        }
        setContentView(text);
        text.requestFocus();
    }

    private void askAllFiles() {
        try {
            startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
        } catch (ActivityNotFoundException e) {
            startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
        }
    }
}
