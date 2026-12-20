---
name: retroid-device-test
description: Safely install, run, and screenshot duoboy builds on the Retroid Pocket Duo Lite via ADB without harming the user's LeafGreen save or interrupting active gameplay. Use whenever testing on the physical device.
---

# Retroid Device Testing Protocol

## Safety rules

1. **The LeafGreen saves stay as they are.** The user's real playthrough is in duoboy's storage (`com.xisrith.duoboy.dev`: `files/saves/Pokemon - LeafGreen Version (USA, Europe) (Rev 1).sav` and the `.ss` in `files/states`); the old app `com.khumam.gbaduo.dev` holds the original it was copied from. Test with **FireRed and Emerald** only, and launch only those.
2. **duoboy's data survives every test.** Install with `adb install -r`. `adb uninstall` and `pm clear` of a duoboy package delete the saves: leave them to the user.
3. **Only duoboy's packages.** Install, launch and stop `com.xisrith.duoboy` and `com.xisrith.duoboy.dev`; leave every other app, the old GBADuo ones included, running and untouched.
4. **Confirm the device is free first.** Installing or `am force-stop` ends the running game. Unless the user said the device is free in this thread, ask, and park your work as "built and tested, ready for device check."
5. **Look before launching.** `adb shell dumpsys activity activities | grep -E "topResumedActivity|ResumedActivity"`. A game in front may hold unsaved progress: leave it and ask.

## Device lock

One agent uses the device at a time. Acquire before the first `adb` command that changes the device (wait if the lock is younger than 20 minutes; older is stale):

```bash
mkdir D:/projects/gba-duo-research/coord/device.lock
echo "<branch-or-task> $(date -Iseconds)" > D:/projects/gba-duo-research/coord/device.lock/owner
```

Release when finished:

```bash
adb shell am force-stop com.xisrith.duoboy.dev
rm -rf D:/projects/gba-duo-research/coord/device.lock
```

## Install, launch, test states

Build, install and launch commands, the debug extras (`state`, `keys`, `frames`, `ff`, `cc`, `smooth`) and the once-a-second stats line: `android/README.md`. In Git Bash set `MSYS_NO_PATHCONV=1` for `adb shell` commands with device paths.

To start at a screen, copy a research state for FireRed or Emerald (`D:\projects\gba-duo-research\saves\<game>\<name>.ss`) into duoboy's storage and load it with `--es state <file name>`:

```bash
adb push "D:\projects\gba-duo-research\saves\firered\wild_action_menu.ss" /data/local/tmp/duoboy-state.ss
adb shell "run-as com.xisrith.duoboy.dev cp /data/local/tmp/duoboy-state.ss files/states/firered-wild_action_menu.ss"
adb shell rm /data/local/tmp/duoboy-state.ss
```

Name test states `<game>-<name>.ss`, and remove them when done (`run-as com.xisrith.duoboy.dev rm files/states/firered-*.ss files/states/emerald-*.ss`). `files/states/<ROM name>.ss` is the game's own save-state slot: the LeafGreen one is the user's.

## When the shell hides the app

Booted into GammaOS Nano, the Cocoon shell (`rip.moth.cocoonshell`) stays drawn over an app started by `adb shell am start`: the game runs (the stats line shows it) but screenshots show the shell. Verify on the PC with `duo-run` instead, or ask the user to start duoboy from the shell.

## Screenshots

- Save under `D:/projects/gba-duo-research/shots-duoboy/<feature>/` (outside the repo).
- Capture both displays: `adb exec-out screencap -d <display id> -p > shot.png`, ids from `adb shell dumpsys SurfaceFlinger --display-id` (top is the 1920x1080 one).
- With `--ei cc 0 --ei smooth 0` a screenshot holds the core's own pixels, so it can be compared with `duo-run`'s picture of the same frame.
- Verify both **FireRed** and **Emerald** before reporting a change as device-verified, and say that LeafGreen was checked by tests only.
