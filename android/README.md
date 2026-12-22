# duoboy APK

The thin Android app around the duoboy core ([docs/rewrite-spec.md](../docs/rewrite-spec.md) section 9): a Java shell
(one activity, a window on the second display, the launch intent, the menu, the file list, the one setting) and a C
libretro frontend (the emulation thread, both screens, audio, input, saves, states). No Kotlin, no AndroidX.

A Gradle project of its own: it builds `../core` with `DUO_TARGET=android` through CMake and stands when `app/` and the
root Gradle files are deleted. Package `com.xisrith.duoboy`; the debug build is `com.xisrith.duoboy.dev` and installs
beside it. Neither can install over the old app (`com.khumam.gbaduo`, `.dev`) or read its data.

Run every command from `android/`, in Git Bash. With `adb shell` and device paths, set `MSYS_NO_PATHCONV=1` first.

## Build and install

```bash
./gradlew assembleDebug
```

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Needs `JAVA_HOME` (JDK 17 or newer) and `ANDROID_HOME` with platform `android-35`, NDK `27.2.12479018` and SDK CMake
`3.22.1`. Gradle 8.10.2 and the Android Gradle Plugin 8.7.3; add `--offline` when both are in the Gradle cache. arm64-v8a
only. The native code is built optimised in both build types. `./gradlew assembleRelease` makes
`app/build/outputs/apk/release/app-release.apk`, signed with the debug key (there is no release key yet).

| Path | Contents |
|---|---|
| `app/src/main/java` | `MainActivity` (launch, file list, save folder, menu, displays, keys), `BottomScreen` (the second display's window), `Launch` (which game an intent names), `Native` (the JNI calls) |
| `app/src/main/c` | `main.c` (the emulation thread, the core's callbacks, states, the stats line, JNI), `video.c` (EGL, the GLES2 drawing of each screen, the colour correction, the top's smoothing), `audio.c` (AAudio, rate control, resampler, fast-forward mute), `CMakeLists.txt` (adds `core/`, and `core/gfx/ScreenProfile.c`, `BottomFit.c` and `ScreenFit.c` for the screens' scales and the smoothing's rule) |
| `app/src/debug`, `app/src/release` | `DebugExtras`: the debug build's test extras; empty in the release build |

The APK holds `libduoboy_libretro.so` (the core as `core/` builds it, with the `lib` prefix Android needs) and
`libduoboy.so` (the frontend).

## Launch

Opened on its own, the app lists the `.gba` files of `/storage/emulated/0/ROMs/gba`; A starts one, B leaves. When an
auto-resume state (`<ROM>.auto.ss`) exists for the picked game, a compact **Resume / Launch** popup lets you resume from
that state or cold-boot from `.sav` without deleting either state (D-pad, A to confirm, B/Back to cancel).

A launcher starts a game by naming it, as the old app's `LaunchIntentResolver` read it: the intent's data (a
`content://` or `file://` link) or a string extra `rom`, `ROM`, `path`, `PATH`, `file` or `FILE` (a link or a path).
Only `.gba` names count. Optional startup extras (available in both release and debug builds; explicit opt-in):

- `--ez resume true` — loads `files/states/<ROM>.auto.ss` if present, falling back to cold boot if missing/unreadable.
- `--es state <path|name>` — loads a specific `.ss` file (absolute path, or file name inside `files/states`), falling
  back to cold boot if missing/unreadable. Takes precedence over `resume`.

The three forms, for the debug build:

```bash
adb shell am start -n com.xisrith.duoboy.dev/com.xisrith.duoboy.MainActivity --es rom "'/storage/emulated/0/ROMs/gba/Pokemon - FireRed Version (USA, Europe) (Rev 1).gba'"
```

```bash
adb shell am start -n com.xisrith.duoboy.dev/com.xisrith.duoboy.MainActivity -a android.intent.action.VIEW -d "'file:///storage/emulated/0/ROMs/gba/Pokemon%20-%20FireRed%20Version%20(USA,%20Europe)%20(Rev%201).gba'"
```

```bash
adb shell am start -n com.xisrith.duoboy.dev/com.xisrith.duoboy.MainActivity -a android.intent.action.VIEW --grant-read-uri-permission -d "'content://com.android.externalstorage.documents/tree/primary%3AROMs/document/primary%3AROMs%2Fgba%2FPokemon%20-%20FireRed%20Version%20(USA%2C%20Europe)%20(Rev%201).gba'"
```

The third is what the GammaOS shell (Cocoon, `rip.moth.cocoonshell`) sends: its `launch_debug.log` shows action `VIEW`,
the game as a document link of `com.android.externalstorage.documents` under the granted `ROMs` tree, an explicit
component, no extras. For the release build the component is `com.xisrith.duoboy/.MainActivity`.

The core maps the ROM from a real file. A path or a `file://` link is used as it is. A `content://` link of Android's
storage provider is the file it stands for when the app can read it; any other content link (or that one without access)
is copied into the app's cache as `cache/rom/<name>.gba`, one game at a time. A `/proc/self/fd/N` path was not chosen:
the core names the save after the ROM's file name and opens the path twice.

Reading a path needs All files access (`MANAGE_EXTERNAL_STORAGE`). When it is missing the list and the error message
offer Android's switch for it. From `adb`:

```bash
adb shell appops set --uid com.xisrith.duoboy.dev MANAGE_EXTERNAL_STORAGE allow
```

## Screens

The game is on the default display, the core's bottom frame on the first other display Android offers for presentations
(none, or switched off: the game is whole on the one screen). The scales are the old app's rule
(`core/gfx/ScreenProfile.c`): the top as tall as its screen allows at the game's shape, the bottom the whole scale that
gives a game pixel the same physical size. On the Retroid Pocket Duo Lite: top 6.75x (canvas 284x160 on 1920x1080),
bottom 6x (canvas 213x160 on 1280x960). Every top frame is centred at the top scale, whatever its size (240x160,
284x160, 240x112). A bottom frame of the canvas's size is shown at the bottom scale, centred; a 240x160 one (a mirrored
menu) is scaled to fit (5.333x, 1280x853 at y 53). Black around. Both screens get the old app's "GBA screen" colour
correction (the removed Kotlin app's `color_correction.glsl`, mode 1), always on.

The bottom is drawn nearest-neighbour: 6x is a whole number, and the old app drew the mirrored menu unfiltered. The top
is drawn as the old app's `GameView` drew it. At a scale that is not a whole number (6.75x) nearest-neighbour would give
columns and rows of 6 or 7 screen pixels, which shimmer when the game scrolls; instead each screen pixel is the average
of exactly the area it covers of the colour-corrected picture, so a game pixel's edge that falls inside a screen pixel
becomes one blended pixel and every game pixel is as wide as every other. The old app drew the corrected picture
nearest-neighbour at the next whole scale (`ScreenFit.prescale`, 7x) into an offscreen texture and averaged each screen
pixel's footprint in that (`shaders/blit/fragment.glsl`; not linear filtering). `video.c` gets the same pixels from an
offscreen texture of the picture's own size: the correction is drawn into it 1:1, and the second pass averages the
footprint in it. As in `GameView`, a whole-number scale (`ScreenFit.isWholeNumber`) is drawn nearest-neighbour in one
pass, and so is a picture whose 7x texture would pass 4096 a side.

## Buttons

The old app's default mapping, fixed. The Retroid's d-pad arrives as a hat axis, which Android turns into d-pad keys.

| Key | Does |
|---|---|
| `BUTTON_A`, `BUTTON_B`, `BUTTON_L1`, `BUTTON_R1`, `BUTTON_START`, `BUTTON_SELECT`, d-pad | the GBA's A, B, L, R, START, SELECT, d-pad |
| `BUTTON_R2`, held | fast-forward at the menu's speed |
| `BACK` | the menu: Resume, Save state, Load state, Fast-forward speed (2x, 3x, 4x; default 4x, saved), Quit. D-pad up and down, A chooses, B or Back resumes. The game stands still under it |

## Saves and states

| What | Where |
|---|---|
| In-game save | `<save folder>/<ROM file name without .gba>.sav`, written by the core (mGBA's format). The save folder is `files/saves` in the app's storage, or the folder chosen in the file list's first row, the app's one setting (a folder outside the app needs All files access) |
| Save state (manual, one a game) | `files/states/<ROM file name without .gba>.ss` in the app's storage (Save/Load state in the in-game menu) |
| Auto-resume state (one a game) | `files/states/<ROM file name without .gba>.auto.ss` in the app's storage, written automatically every 5 seconds on a background thread (surviving instant `SIGKILL` from GammaOS Nano Home/hold-Back) and on Quit/Home without touching the manual `.ss` slot |

Nothing is written beside the ROM. The save is in the file as the game writes it (the core maps the file), so it survives
the app being killed; leaving the app also flushes it to the disk.

An in-game save of the old app (`game.sav` in its game folder, or what its Save folder setting copied out) is the same
format. To bring one in by hand: name it after the ROM (`Pokemon - FireRed Version (USA, Europe) (Rev 1).sav` for
`Pokemon - FireRed Version (USA, Europe) (Rev 1).gba`) and put it in the save folder. Either choose a save folder in
shared storage in the app and copy the file there with any file manager, or for the debug build's own storage:

```bash
adb push "Pokemon - FireRed Version (USA, Europe) (Rev 1).sav" /data/local/tmp/duoboy.sav
```

```bash
adb shell "run-as com.xisrith.duoboy.dev cp /data/local/tmp/duoboy.sav 'files/saves/Pokemon - FireRed Version (USA, Europe) (Rev 1).sav'"
```

```bash
adb shell rm /data/local/tmp/duoboy.sav
```

## The stats line

Once a second while a game runs, logcat tag `duoboy`. The core's own `stats:` line (its count of `retro_run`, their
times and the bottom painting's times) follows as `core: stats: ...` when the game is unloaded (Quit).

```bash
adb logcat -s duoboy
```

```text
stats: frame=3601 fps=59.73 speed=1.00 ff=0 run_avg_ms=5.832 run_max_ms=7.105 late=0 underruns=0 queued=2447 target=2400 top=240x160 bottom_new=0
```

| Field | Meaning |
|---|---|
| `frame` | `retro_run` calls since the game was loaded (or a debug extra last came) |
| `fps`, `speed` | frames emulated in that second, and that over the game's 59.7275 |
| `ff` | fast-forward: 0 off, else the speed asked for |
| `run_avg_ms`, `run_max_ms` | average and longest `retro_run` of that second |
| `late` | times the loop fell more than two frames behind the clock and started counting afresh |
| `underruns` | times the speaker ran dry since the app started (expected while fast-forward is limited by the CPU) |
| `queued`, `target` | audio frames waiting in the stream, and where the rate control holds them |
| `top` | the last top frame's size |
| `bottom_new` | bottom frames of that second that were a picture, not `NULL` |

## Debug extras

In the debug build only (`src/debug`, and `DUOBOY_DEBUG_EXTRAS` in the C; the release build has neither). They come with
the intent that starts a game, or alone to the running game; an intent with any of them starts a new frame count.

| Extra | Does |
|---|---|
| `--es state NAME` | loads a save state at once: a path, or a file name in `files/states` |
| `--es keys "'20:A 60:B'"` | presses keys at frame numbers counted from there, in `duo-run`'s form `FRAME[-LAST/EVERY]:KEY[+KEY][*HOLD]` |
| `--ei frames N` | freezes the game after N frames, both screens showing that frame (0: run on) |
| `--ei ff N` | fast-forward locked on at N times (0 or 1: off) |
| `--ei cc 0` | the colour correction off (1: on) |
| `--ei smooth 0` | the top's smoothing off (1: on): with `cc 0` too, a screenshot holds the core's own pixels |

With them a device run repeats a `duo-run` run frame for frame:

```bash
adb shell am start -n com.xisrith.duoboy.dev/com.xisrith.duoboy.MainActivity --es rom "'/storage/emulated/0/ROMs/gba/Pokemon - FireRed Version (USA, Europe) (Rev 1).gba'" --es state firered-party6_grass.ss --es keys "'10:START 40:UP 55:UP 70:UP 90:A 200:A 240:A'" --ei frames 320 --ei ff 4 --ei cc 0 --ei smooth 0
```

## Verified, and not

On the Retroid Pocket Duo Lite (GammaOS, Android 14), FireRed and Emerald, debug build, 2026-12-20:

- Seven screens a game (placeholder, idle party, command menu with the widened top, move menu, Bag item menu, party
  menu, mirrored summary): screenshots of both displays equal the desktop core's pictures of the same frame, every
  pixel, with the colour correction off; within 1 of 255 a channel of the formula with it on. (Before the top was
  smoothed; since then, with `cc 0` and `smooth 0`, the command menu and the overworld again, every pixel.)
- The top's smoothing, command menu (284x160) and overworld (240x160): with the correction off every screen pixel is
  within 0.63 of 255 of the old app's two passes computed from the desktop core's picture (all but about 100 of 2
  million within 0.5), and every pixel that lies in one game pixel has that pixel's colour; with it on, within 1.5.
- The three launch forms; the copy of a content link into the cache; the file list and the save folder setting.
- In-game save by scripted keys, the app force-stopped while running, the new play time on the next start; a research
  `.sav` copied in is read. Save state and Load state from the menu with key events; research `.ss` states load.
- The menu, fast-forward by a held `BUTTON_R2` (3.00x, 4.00x), Home and back, screen off and on, Quit.
- A minute of play: 59.72 frames a second, no audio underruns; the same with the top smoothed, and 4.00x at `ff 4`.

- By the user, by hand, 2026-12-20: started from the app list and played on the device; the picture, the sound and the
  physical buttons were reported good.

Not verified: a launch from the GammaOS shell itself; a device with one screen, or the second display unplugged while
playing; a save state written by the old app; a 240x112 top frame (Ruby and Sapphire) on the device; an APK installed
without `adb` (whether All files access must then be switched on by hand); LeafGreen.
