---
name: gba-duo-dev
description: Code map, invariants, and build/test commands for duoboy, the libretro core plus thin Android app with the Gen III two-screen frontend (Pokémon FireRed, LeafGreen, Emerald). Use before making any code changes in this repo.
---

# duoboy Development

## Core invariants

- **Read-only against game memory.** The Gen III frontend reads mGBA's memory through `struct Gen3Mem`; the game runs unmodified.
- **Game art only, in step with the game.** The bottom screen is drawn from the ROM's own tiles and palettes and fades with the game.
- **One physical GBA pixel size across both screens.** On the Retroid Pocket Duo Lite: top 1920×1080 at 6.75×, bottom 1280×960 at 6× (a 213×160 canvas).
- **Everything in the core is decided at build time.** A target is a file in `core/targets/` setting compile definitions; the core has no run-time options. Android alone pushes its screen sizes with `retro_duo_set_screens`.
- **`core/` has no Android code**, and only `core/emu` includes mGBA headers.
- **No heap allocation after `retro_load_game` returns.** The frontend's memory is created at load.
- **Pictures match the reference.** Every picture `core/gen3` builds equals its file in the reference folder (`GEN3_REFERENCE`), all 32 bits of every pixel; `gen3_coverage` fails when a reference file is left uncompared.
- **Package names:** `com.xisrith.duoboy` (release), `com.xisrith.duoboy.dev` (debug).
- **Delete dead code cleanly.**

## Code map

- `core/libretro/` — the `retro_*` entry points, the two outputs (two frames, or one stacked frame), the per-frame flow; `frontend_run.c` is the seam to the frontend.
- `core/emu/` — the mGBA wrapper: load, run, states, the battle split, mirror, hold, the widened battle picture.
- `core/gen3/` — the Gen III frontend (battle, `popup/`, `bag/`, `party/`, the shell `Gen3Bottom` / `Gen3Frontend`). Translated file by file from the old Kotlin app, so files keep the Kotlin names; the conventions are in `core/gen3/README.md`.
- `core/gfx/` — canvas drawing and the screens' scales.
- `core/tools/duo-run/` — the headless runner: ROM, state, scripted keys, pictures, CRCs.
- `core/tests/` — CTest scripts that drive `duo-run`; `tests/gen3/` the Gen III tests against the reference.
- `android/` — the APK: a Java shell (`MainActivity`, `BottomScreen`, `Launch`) and a C libretro frontend (`main.c`, `video.c`, `audio.c`).
- `engine/mgba` — submodule, pinned at 0.10.5; not ours to patch.

Memory addresses and data layouts come from the `pret` decompilations (FireRed, LeafGreen, Emerald, Ruby, Sapphire). The spec is `docs/rewrite-spec.md`; choices made during the rewrite are in `docs/duoboy-decisions.md`.

## Build and test

Commands, presets and what each test checks: `core/README.md` and `core/tests/README.md`. The APK: `android/README.md`.

In short, from `core/` in PowerShell (the presets force the MSYS2 UCRT64 toolchain):

```powershell
cmake --workflow --preset desktop; cmake --workflow --preset desktop-two; cmake --workflow --preset android
```

```powershell
$env:GEN3_ROMS = "D:/games/roms/Nintendo Game Boy Advanced"; $env:GEN3_SAVES = "D:/projects/gba-duo-research/saves"; $env:GEN3_CAPTURES = "D:/projects/gba-duo-research/captures"; $env:GEN3_REFERENCE = "D:/projects/gba-duo-research/duoboy-ref"; ctest --preset desktop -j 8; ctest --preset desktop-two -j 8
```

From `android/` in Git Bash:

```bash
./gradlew --offline assembleDebug
```

Every change builds the three core presets with no warnings from `core/`, passes `ctest` on both desktop presets, and builds the APK, before device testing or merging.

## This machine

- Put build directories and downloads on drive D:; C: is nearly full.
- Save and state fixtures under `D:\projects\gba-duo-research\saves` are copied before use: mGBA writes saves back.
