---
name: gba-duo-dev
description: Architecture, invariants, and build/test commands for the GBADuo dual-screen Android fork (Pokémon FireRed, LeafGreen, and Emerald Gen III frontend). Use before making any code changes in this repo.
---

# GBADuo Dual-Screen Development

## Core invariants (do not violate)

- **Never write to game memory.** The Gen III frontend is strictly read-only against mGBA memory; the game runs unmodified.
- **Game art only, no flashing.** Render bottom-screen UI from the game's own tiles/palettes; fade in sync with the game.
- **One physical GBA pixel size across both screens.** On Retroid Pocket Duo Lite: top 1920×1080 (6.75×), bottom 1280×960 (6×, 213×160 canvas).
- **Unsupported games & library:** Bottom screen stays plain black (Ruby/Sapphire keep their live battle band).
- **Keep `applicationId`:** `com.khumam.gbaduo` (release) and `com.khumam.gbaduo.dev` (debug). Do not rename packages.
- **Main thread stays idle** during emulation; do heavy work off the UI thread.
- **Delete dead code cleanly.** No commented-out code or dead feature flags.

## Codebase map (`app/src/main/java/com/khumam/gbaduo/`)

- `emu/` — mGBA JNI bridge, emulation loop, `shaderlib/`
- `frontend/` — Frontend session boundary between emu thread and screens (`frontend/plain/` for non-Gen3)
- `screens/` — Dual-screen host, `BottomScreen`, `ScreenProfile`, display attach/detach handling
- `gen3/` — Pokémon FR/LG/E memory readers, battle UI, split gates, and subpackages:
  - `gen3/bag/` — Bag pockets, item list, TM Case / Berry Pouch / Pokéblock handling
  - `gen3/party/` — Party menu and overworld idle party
  - `gen3/popup/` — Action/quantity/yes-no popups and re-wrapped message boxes
- `player/`, `library/`, `controls/`, `settings/`, `storage/`, `cheats/`, `achievements/` — Core emulator app
- `engine/` — Native submodules (`mgba`, `rcheevos`, `glslang`, `spirv-cross`)

Memory addresses and data layouts come from the `pret` decompilations (FireRed, LeafGreen, Emerald, Ruby, Sapphire).

## Build and unit tests

Run from the repo (or worktree) root. Requires JDK 17, Android SDK, and NDK `27.2.12479018`.

### Build debug APK

```bash
./gradlew assembleDebug
```

APK output: `app/build/outputs/apk/debug/app-debug.apk` (package `com.khumam.gbaduo.dev`).

### Run Gen III + SplitGate unit tests

In Git Bash / WSL:

```bash
GEN3_ROMS="D:/games/roms/Nintendo Game Boy Advanced" \
GEN3_CAPTURES="D:/projects/gba-duo-research/captures" \
./gradlew testDebugUnitTest --tests '*gen3*' --tests '*SplitGate*'
```

In PowerShell:

```powershell
$env:GEN3_ROMS = "D:/games/roms/Nintendo Game Boy Advanced"
$env:GEN3_CAPTURES = "D:/projects/gba-duo-research/captures"
.\gradlew.bat testDebugUnitTest --tests "*gen3*" --tests "*SplitGate*"
```

Every change must build cleanly (`assembleDebug`) and pass the Gen III + SplitGate tests before device testing or merging.
