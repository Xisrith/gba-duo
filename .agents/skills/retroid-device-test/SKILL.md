---
name: retroid-device-test
description: Safely install, run, and screenshot GBADuo dev builds on the Retroid Pocket Duo Lite via ADB without corrupting the user's LeafGreen save or interrupting active gameplay. Use whenever testing on the physical device.
---

# Retroid Device Testing Protocol

## Non-negotiable safety rules

1. **NEVER touch LeafGreen on the device.** The user's real playthrough save lives in `com.khumam.gbaduo.dev` under `files/games/gba/leafgreen [BPGE-DAFFECEC]`.
   - Never launch LeafGreen on the device.
   - Never run `push-dev.sh --saves`.
   - Never modify or delete `leafgreen [BPGE-DAFFECEC]`.
   - Use **FireRed and Emerald** test states only.
2. **Confirm device availability first.** Installing or `am force-stop` kills the running game. Unless the user explicitly said the device is free in this thread, **ask before running `adb install` or `am force-stop`**, and park your work as "built & unit-tested, ready for device check."

## Device lock (when multiple workers exist)

Always acquire the lock before touching `adb`, and release it when done:

```bash
# Acquire (wait 60s if taken; treat lock older than 20 min as stale)
mkdir D:/projects/gba-duo-research/coord/device.lock
echo "<branch-or-task> $(date -Iseconds)" > D:/projects/gba-duo-research/coord/device.lock/owner
```

Release when finished:

```bash
adb shell am force-stop com.khumam.gbaduo.dev
rm -rf D:/projects/gba-duo-research/coord/device.lock
```

## Install and launch test states

1. Install your worktree's debug APK first:

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

2. Launch FireRed or Emerald from research save states using `D:\projects\gba-duo-research\tools\play-dev.sh` (Git Bash / WSL):

```bash
# Cold launch from in-game save (title screen -> Continue)
D:/projects/gba-duo-research/tools/play-dev.sh firered
D:/projects/gba-duo-research/tools/play-dev.sh emerald

# Jump straight into a saved state (see D:/projects/gba-duo-research/saves/<game>/*.ss)
D:/projects/gba-duo-research/tools/play-dev.sh firered wild_action_menu
D:/projects/gba-duo-research/tools/play-dev.sh emerald wild_move_menu
```

## Capturing verification screenshots

- Save screenshots under `D:/projects/gba-duo-research/shots-<feature>/` (outside the git repo).
- Capture both displays when checking dual-screen layout (list displays with `adb shell dumpsys SurfaceFlinger --display-id`, then `adb exec-out screencap -d <display_id> -p > shot.png`).
- Always verify both **FireRed** and **Emerald** before reporting a fix as device-verified. Note explicitly if LeafGreen was only verified via symbol addresses / unit tests.
