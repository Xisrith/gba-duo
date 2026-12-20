# duoboy: implementation spec for the GBADuo rewrite

**Date:** 2026-12-19
**Status:** built. Milestones 0 to 5 were reached on 2026-12-20 and the old app was deleted that day (its last commit is `0afa124`). The text below is the spec as written on 2026-12-19, before anything was built; what was decided while building is in [duoboy-decisions.md](duoboy-decisions.md).
Time, memory and speed figures are estimates or targets, not measurements.

## 1. Goal

Rebuild GBADuo as **duoboy**: a libretro core plus a thin Android app, replacing the
Android-only Kotlin app.

| Priority | Meaning |
|---|---|
| 1. Footprint and speed | Runs comfortably on a 1 GB Linux handheld (Anbernic RG DS Plus) |
| 2. Launcher-first | Started by a launcher with a game path; its own game list is minimal |
| 3. Same Gen III experience | The bottom-screen frontend for FireRed, LeafGreen, Emerald behaves as today |

## 2. Rules that do not change

- **Never write to game memory.** The core reads; the game runs unmodified.
- **Game art only, no flashing.** The bottom picture is built from the ROM's own tiles and
  palettes and fades with the game.
- **One physical pixel size on both screens.**
- **The old app is never touched.** duoboy is a separate app with its own package, so it
  cannot install over `com.khumam.gbaduo` / `.dev` or reach their saves. The LeafGreen save
  on the Retroid stays out of its reach; device tests use FireRed and Emerald.
- **No dead code.** Old code is deleted when its replacement reaches parity, not kept behind
  flags.

## 3. Targets and order

| Order | Target | Frontend | Output |
|---|---|---|---|
| 1 | GammaOS, Retroid Pocket Duo Lite | the duoboy APK (this repo) | two frames |
| test | Windows desktop | `duo-run`, or any libretro frontend | stacked frame |
| later | Linux, Anbernic RG DS Plus | rg-sp launcher | two frames |

**Nothing ships to rg-sp until the APK passes the ship gate (section 10).** The core is
written with the Linux target in mind (no Android code in `core/`, the `rgdsplus` preset
defined), but that preset is not built or tested before then. rg-sp prepares on its own from
[rg-sp-dual-screen-handoff.md](rg-sp-dual-screen-handoff.md), which is the source of truth
for the two-frame contract.

## 4. What is kept, ported, dropped

| Today | Lines | Fate |
|---|---|---|
| `cpp/battle_top.c`, split / mirror / hold logic in `cpp/core.c` | ~1,700 C | Kept; JNI wrappers removed |
| `cpp/snapshot.c` | 89 C | Dropped (see 6.4) |
| `gen3/`, `frontend/`, `emu/SplitGate.kt`, `screens/ScreenProfile.kt`, `screens/BottomFit.kt` | ~7,000 Kotlin | Translated to C |
| Gen III and SplitGate tests (about 94 tests) | part of 7,935 test lines | Ported; the Kotlin code is the oracle (section 8) |
| `library/`, `settings/`, `player/`, `storage/`, `controls/`, `achievements/`, `cheats/` | ~10,400 Kotlin | Dropped |
| Slang shaders, `engine/glslang`, `engine/spirv-cross`, `engine/rcheevos` | 3 engines | Dropped |
| mGBA's GB / GBC core | build option | Dropped: GBA only |
| `engine/mgba` (0.10.5) | submodule | Kept, same pin |

Feature changes:

- **Gone:** Game Boy and Game Boy Color games, shader library, tilt-shift, RetroAchievements,
  SteamGridDB artwork, the cartridge library, the save-folder mirror, the cheats screen,
  rewind, button remapping, aspect-ratio and integer-scaling settings.
- **Kept:** save states, in-game saves, fast-forward, GBA color correction, a small in-game
  menu.
- **Ruby / Sapphire:** the current battle band is ported as it is. Full Emerald-level
  support is the first new feature after parity (section 13).

## 5. Repository layout

Same repository, new top-level directories on a long-lived branch. `app/` stays buildable
until the ship gate, then is deleted with the dropped engines.

```
core/                  the libretro core (C11), no Android code
  libretro/            libretro glue (retro_* entry points, duo exports)
  emu/                 mGBA wrapper: load, run, split, mirror, hold, battle_top
  gen3/                the Gen III frontend (translated)
  gfx/                 canvas, tile and font drawing shared by gen3
  include/duo.h        the frontend contract
  targets/             one preset per target (compile definitions)
  tools/duo-run/       headless runner for tests and captures
  tests/               C tests
  CMakeLists.txt
android/               the duoboy APK (Java + C)
engine/mgba            unchanged submodule
docs/
```

## 6. The core

### 6.1 Build

- C11, CMake. Output `duoboy_libretro.{dll,so}`.
- mGBA linked statically, GBA core only, with the option set already in
  `app/src/main/cpp/CMakeLists.txt` (no frontends, no optional dependencies, no GL).
- Dependencies beyond mGBA: libc and libm.
- Pixel format: XRGB8888 everywhere.

### 6.2 Everything is decided at build time

The core has **no run-time options**: no core options, no option files, no per-frame
queries to the frontend. Each target is a preset file (`core/targets/<name>.cmake`) that
sets compile definitions, so the compiler removes every path a target does not use.

| Definition | Values | Meaning |
|---|---|---|
| `DUO_OUTPUT` | `TWO_FRAME`, `STACKED` | how the bottom picture leaves the core |
| `DUO_SCREENS` | `FIXED`, `RUNTIME` | panel sizes compiled in, or pushed by the frontend |
| `DUO_TOP_W`, `DUO_TOP_H` | game pixels | top canvas (`FIXED` only) |
| `DUO_BOTTOM_W`, `DUO_BOTTOM_H` | game pixels | bottom canvas (`FIXED` only) |
| `DUO_BATTLE_WIDE` | `0`, `1` | widen the battle picture on the top |

| Preset | Output | Screens | Top | Bottom | Built when |
|---|---|---|---|---|---|
| `android` | `TWO_FRAME` | `RUNTIME` | from the APK | from the APK | from milestone 0 |
| `desktop` | `STACKED` | `FIXED` | 284x160 | 213x160 | from milestone 0 |
| `desktop-two` | `TWO_FRAME` | `RUNTIME` | from `duo-run` | from `duo-run` | from milestone 1 (tests) |
| `rgdsplus` | `TWO_FRAME` | `FIXED` | 256x192 | 256x192 | after the ship gate |

- **Android is the one run-time exception:** devices differ and the bottom screen can appear
  or go away, so the APK pushes the sizes with one call when they change
  (`retro_duo_set_screens`). It is a setter, never a per-frame question. Bottom size 0x0
  means no bottom screen: the game goes whole on the top and no frontend runs.
- **Linux will be fully hard-coded.**
- The Gen III address tables and layouts are compiled in.

### 6.3 libretro surface

Start from mGBA's own `src/platform/libretro/libretro.c` (MPL-2.0), with its option
handling removed and the values fixed in code.

- **Saves:** the frontend gives the core a save path (libretro's save directory); the core
  reads and writes the game's save there.
- **States:** `retro_serialize` / `retro_unserialize`. The Gen III frontend adds nothing to
  a state; it rebuilds itself from memory on the next frame.
- **Exports:** a `TWO_FRAME` build exports `retro_duo_set_bottom_refresh`; a `RUNTIME`
  build also exports `retro_duo_set_screens`.
- The core never calls `RETRO_ENVIRONMENT_GET_VARIABLE`.

### 6.4 Threading

**The bottom picture is painted inside `retro_run`, on the emulation thread, straight from
mGBA's memory.** No snapshot, no second thread, no per-frame copy. The painters redraw only
when what they show changed, so most frames cost a comparison.

- Target: bottom painting averages under 1 ms a frame on the Duo Lite, and no frame pushes
  `retro_run` past 16.7 ms.
- Fallback if the target is missed: a snapshot and a worker thread behind the same
  `bottom_paint()` call. To keep that open, painters read through a `struct Gen3Mem` of
  pointers, never mGBA directly.

### 6.5 Per-frame flow

```
retro_run
  1. run one mGBA frame into the stage buffer
  2. gen3: read memory -> what top and bottom should show (TopRequest)
  3. SplitGate / TopScreenController: steady the request over frames
  4. compose the top (plain, split, held, or battle_top widened)
  5. paint the bottom if dirty
  6. TWO_FRAME build: bottom_refresh(bottom or NULL), then video_refresh(top)
     STACKED build:   video_refresh(top above bottom in one frame)
```

Step 6 is chosen by the preprocessor. No heap allocation after `retro_load_game` returns.

### 6.6 Geometry

- The Gen III layouts stay 213x160 and are centred in the bottom canvas.
- The widened battle picture is 284x160, capped to the top canvas width.
- Without a bottom screen the game is whole on the top and nothing is cut.

### 6.7 Memory

| Item | Size |
|---|---|
| ROM (Gen III: 16 MB; largest GBA: 32 MB) | 16–32 MB |
| mGBA state, RAM, video | a few MB |
| Stage, band, top and bottom buffers | under 1 MB |
| Gen III art decoded from the ROM | to be measured |

Target: under 64 MB resident with a 16 MB ROM. Measured in milestone 0.

## 7. The Gen III port

### 7.1 Approach

A **translation, not a redesign**: same files, same names, same tables, so each C file can be
read beside its Kotlin source. Redesign waits until parity is proven.

- The Kotlin `gen3/` is frozen at a tag. That tag is the oracle. The 10 open items in
  `issues/` wait and land in C after the ship gate.
- All Gen III drawing already happens in plain pixel arrays. Android is used only for the
  final scaled copy to the screen, solid fills and the fade overlay (7 files). Those become
  `gfx/` functions and frontend work.

### 7.2 Order

Each step ends with its tests green.

| Step | Files (Kotlin source) | Lines |
|---|---|---|
| A. Foundation | `Gen3Game`, `Gen3Assets`, `Lz77`, `Gen3Text`, `Gen3Menus`, `SplitGate`, `ScreenProfile`, `BottomFit`, `TopScreenController` | ~1,100 |
| B. Battle | `Gen3Battle`, `BattleBand`, `BattleScreen`, `BattleButtons`, `Gen3BattleLayout` | ~1,400 |
| C. Popups | `popup/*` | ~860 |
| D. Bag | `bag/*` | ~1,350 |
| E. Party | `party/*` | ~1,460 |
| F. Shell | `Gen3Bottom`, `Gen3Frontend`, `MenuFade`, placeholder, Ruby / Sapphire band | ~700 |

## 8. Testing

### 8.1 The Kotlin oracle

Facts from reading the tests (not from running them): they are plain JVM JUnit with no
emulation; they read memory dumps (`*.snap`, `*.ram`) and ROM bytes; every screen (battle,
level-up, Bag, party, idle party, placeholder, popups) produces a pixel array; they skip
when `GEN3_ROMS` / `GEN3_CAPTURES` are missing.

1. Extend the Kotlin tests to write each picture they build to a file, keyed by ROM and
   capture.
2. The C tests read the **same capture files** and compare every pixel with those pictures.
3. The fade is only tested as a level today; add a pixel test for it on both sides.
4. No ROM, save or ROM-derived picture enters the repository. Reference pictures are written
   next to the captures.

### 8.2 `duo-run`

A headless command-line runner over the built core: load a ROM and a state, press keys, run
N frames, write the top and bottom pictures, print CRCs. It replaces the research
`gba-harness`. It is built against both desktop presets, so the two-frame and the stacked
paths are both tested.

### 8.3 Gates

- Every change: both desktop presets build; all C tests pass on both.
- Before device testing: the Android `.so` and APK build.
- Device testing: the Retroid Pocket Duo Lite, booted into regular Android on GammaOS (the
  environment of all earlier testing), is available for duoboy testing as of 2026-12-19.
  One agent uses it at a time, holding the device lock from `retroid-device-test`. Only
  duoboy's own packages are installed, launched or stopped; FireRed and Emerald only.
- Launching a game from GammaOS Nano's custom system is checked once, by the user, as part
  of the ship gate's hands-on checklist.

## 9. The duoboy APK

- **Identity:** app name duoboy, package `com.xisrith.duoboy` (debug
  `com.xisrith.duoboy.dev`). Separate from the old app permanently.
- **Language:** Java for the shell (activity, second display, intent handling), C for the
  rest. No Kotlin, no Compose, no AndroidX UI.
- **Launch:** GammaOS's custom system starts it with the game as a content link or a file
  path, handled the way the old app's `LaunchIntentResolver` does (intent data, or a
  `rom` / `path` / `file` extra). Opened on its own it shows a plain file list of one ROM
  folder.
- **Screens:** the game on the default display; a `Presentation` on the second display for
  the bottom frame. Each drawn by a small GLES2 blit at its own scale.
- **Top sizing:** one fixed rule for every game: as tall as the screen allows, at the
  game's own shape (6.75x on the Duo Lite). The bottom scale follows from it (6x).
- **One screen:** with no bottom screen, every game plays whole on the one screen.
- **Audio:** AAudio with rate control.
- **Saves:** the APK passes the core a save path: its internal storage by default, or a
  folder chosen in **the app's one setting**. In-game saves from the old app work when
  copied in by hand; old save states are best effort.
- **Menu:** Resume, Save state, Load state, Fast-forward speed, Quit.
- **Fixed:** default button mapping, GBA color correction on. No other settings.

## 10. Milestones

| # | Milestone | Done when | Estimate |
|---|---|---|---|
| 0 | Skeleton core | FireRed plays from the `desktop` build; the save and states round-trip; resident memory measured; old save states tried | 2–3 days |
| 1 | Two outputs | The two-frame and stacked builds both work; split, mirror, hold and the widened battle picture run from C; `duo-run` writes both pictures | 3–4 days |
| 2 | Oracle and foundation | Kotlin reference pictures exist; step A translated and green | 3–4 days |
| 3 | Gen III screens | Steps B–F translated; every picture matches | 3–4 weeks |
| 4 | APK | Launches from GammaOS with a game; both screens; audio; saves; menu | 1–1.5 weeks |
| 5 | **Ship gate** | See below | 1 week |
| 6 | RG DS Plus | `rgdsplus` preset built and handed to rg-sp | after the gate |

**Ship gate, on the Retroid Pocket Duo Lite:**

1. Every Gen III screen matches the Kotlin oracle pixel for pixel in tests.
2. FireRed and Emerald play at full speed (59.7 frames a second), and fast-forward reaches
   at least 2x.
3. A hands-on checklist run with FireRed and Emerald passes.

Then `app/` and the dropped engines are deleted. Total to the gate: about 7–9 weeks.

## 11. Decisions (confirmed 2026-12-19)

| # | Decision |
|---|---|
| 1 | mGBA is the emulator. A gpSP backend is a later project, only if needed |
| 2 | Translate the Kotlin file by file; redesign after parity |
| 3 | All proposed feature cuts accepted |
| 4 | GBA only; GB and GBC dropped |
| 5 | Ruby / Sapphire: port the band as it is; full support is the first feature after parity |
| 6 | Bottom painting on the emulation thread; worker thread only as a fallback |
| 7 | Own thin Java + C APK, not a port of rg-sp's launcher |
| 8 | Same repository; `app/` deleted at the ship gate |
| 9 | Kotlin Gen III frozen at a tag; open issues land in C afterwards |
| 10 | Separate app forever: duoboy, `com.xisrith.duoboy` |
| 11 | Only in-game saves are guaranteed to carry over, copied by hand |
| 12 | Ship gate as in section 10 |
| 13 | XRGB8888 throughout |
| 14 | APK scope as in section 9 |
| 15 | The frontend hands the core a save path; APK default internal, one setting to change it |
| 16 | No bottom screen: every game whole on the one screen |
| 17 | One fixed top-sizing rule, no settings |
| 18 | Build the core and APK first; nothing ships to rg-sp before the ship gate |
| 19 | Options are compiled in; Android alone gets panel sizes at run time |

Inferred, not asked: the core's name `duoboy_libretro`, the debug package
`com.xisrith.duoboy.dev`, and that the rg-sp handoff document stays as sent.

## 12. Risks

| Risk | Effect | Answer |
|---|---|---|
| Painting on the emulation thread costs too much | dropped frames in menus | the `Gen3Mem` seam and the worker-thread fallback (6.4) |
| mGBA is too slow on the 1 GB device | below full speed | unknown until hardware; a gpSP backend is the escape (decision 1) |
| The Linux path rots while untested | rework at milestone 6 | `desktop-two` exercises the two-frame code on every change; `core/` has no Android code |
| rg-sp changes `duo.h` | rework at the edge | only `core/libretro/` touches it |
| Old save states do not load | lost quick-saves | accepted (decision 11) |

## 13. After the ship gate

1. Full Ruby / Sapphire support.
2. The open items in `issues/`.
3. The `rgdsplus` build and rg-sp integration.

## 14. Not in this spec

- RG DS Plus kernel, device tree and panel work (rg-sp).
- Touch input on any bottom panel.
- A gpSP backend.
