# duoboy core

The libretro core of the GBADuo rewrite ([docs/rewrite-spec.md](../docs/rewrite-spec.md)): mGBA 0.10.5 (GBA only)
behind `retro_*`, built per target with everything fixed at compile time.

Milestone 1: the core makes two pictures of each frame, a top picture (the game, split, held, or the widened battle
picture) and a bottom canvas, and gives them out as two frames or as one stacked frame. Nothing in the core asks for a
split yet: that is the Gen III frontend of milestones 2 and 3. Until then the bottom canvas shows a placeholder (the
band cut from the frame, or the whole frame while mirrored), and `duo-run` asks for splits through a test entry.

Run every command from `core/`, in PowerShell. Build output goes to `core/build/<preset>/`.

## Build

Each preset configures and builds with one command:

```powershell
cmake --workflow --preset desktop
```

```powershell
cmake --workflow --preset desktop-two
```

```powershell
cmake --workflow --preset android
```

| Preset | Makes | From clean |
|---|---|---|
| `desktop` | `duoboy_libretro.dll` (one stacked frame) and `duo-run.exe` | about 40 s |
| `desktop-two` | `duoboy_libretro.dll` (two frames) and `duo-run.exe` | about 40 s |
| `android` | `duoboy_libretro.so`, arm64-v8a (two frames) | about 20 s |

Needs on this machine: CMake 3.25 or newer on `PATH`, MSYS2 UCRT64 gcc and ninja in `C:\msys64\ucrt64\bin`,
`ANDROID_HOME` with NDK `27.2.12479018`. The presets put `C:\msys64\ucrt64\bin` first on `PATH` themselves, so
always build through a preset: the other MinGW on this PC's `PATH` makes gcc fail without a message.

Without presets (any CMake from 3.22.1, for example from Gradle):

```powershell
cmake -S . -B build/desktop -G Ninja -DDUO_TARGET=desktop -DCMAKE_BUILD_TYPE=Release
```

## Test

Build both desktop presets first (one test runs the same script on both cores), then:

```powershell
$env:GEN3_ROMS = "D:/games/roms/Nintendo Game Boy Advanced"
$env:GEN3_SAVES = "D:/projects/gba-duo-research/saves"
$env:GEN3_CAPTURES = "D:/projects/gba-duo-research/captures"
$env:GEN3_REFERENCE = "D:/projects/gba-duo-research/duoboy-ref"
ctest --preset desktop
ctest --preset desktop-two
```

About 70 s each. Tests whose ROMs (`GEN3_ROMS`), save fixtures (`GEN3_SAVES`), captures (`GEN3_CAPTURES`) or
Kotlin reference pictures (`GEN3_REFERENCE`) are missing are skipped, not failed;
`ctest --preset desktop -V` prints why. Fixtures are copied before use. The tests write pictures and saves under
`build/scratch/tests-<preset>/<test>/`.

| Tests | Check |
|---|---|
| `core_info`, `*_boot`, `*_state_roundtrip`, `firered_save_roundtrip`, `*_old_states` | milestone 0: the game runs, saves and states round-trip |
| `battle_top_source` | `emu/battle_top.c`, `battle_top.h` and `frame.h` are the old app's files, byte for byte |
| `*_plain` | nothing asked: the game on the top, a black bottom |
| `*_split` | the top is the frame's rows above the split, the bottom the band; the limits; the end of a split |
| `*_battle_top` | the widened battle picture around the frame's scene, with each game's look |
| `*_mirror`, `*_hold` | the mirror, the hold and the kept picture, as the old app's comments describe them |
| `*_split_state_roundtrip` | a state round-trips with a split on |
| `*_two_outputs` | the stacked frame equals the two frames laid out the same way, after every frame |
| `*_bottom_frames` (`desktop-two`; skipped on `desktop`) | an unchanged bottom canvas goes out as `NULL` |
| `*_256x192`, `*_no_bottom` (`desktop-two` only) | the RG DS Plus's canvases (the widened picture capped to 256); no bottom screen |
| `gen3_*` | milestone 2: the Gen III tests, which link `core/gen3` without the core and compare its pictures with the Kotlin reference: [tests/README.md](tests/README.md) |

## Run a game

A battle with the widened top picture, FireRed, as the top and the bottom picture (and, for the stacked build, the
one frame). Copy a state before running on it.

```powershell
New-Item -ItemType Directory -Force build\scratch\play | Out-Null
Copy-Item D:\projects\gba-duo-research\saves\firered\wild_action_menu.ss build\scratch\play\
.\build\desktop-two\duo-run.exe --core build\desktop-two\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --state build\scratch\play\wild_action_menu.ss --frames 60 --screens 284x160,213x160 --ops "2:battle=4,108,-46 2:split=112,48" --shot-top 60:build\scratch\play\top.png --shot-bottom 60:build\scratch\play\bottom.png
```

```powershell
.\build\desktop\duo-run.exe --core build\desktop\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --state build\scratch\play\wild_action_menu.ss --frames 60 --screens 284x160,213x160 --ops "2:battle=4,108,-46 2:split=112,48" --shot-top 60:build\scratch\play\top.png --shot-bottom 60:build\scratch\play\bottom.png --shot 60:build\scratch\play\stacked.png
```

Emerald's look is `battle=8,112,-53`. From power-on, with a save directory:

```powershell
.\build\desktop\duo-run.exe --core build\desktop\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --save-dir build\scratch\play --frames 3600 --keys "500:A 900:A 1200-3600/60:A" --shot 600:build\scratch\play\title.png --shot 3600:build\scratch\play\end.png --mem
```

### duo-run

`duo-run` is headless. It loads the core, the ROM and a state, presses the scripted keys, runs frames, writes pictures
(`.png` or `.bmp`) and prints CRC32s, the time per `retro_run`, and a two-frame core's bottom frames counted (new,
`NULL`). It fails a run in which a two-frame core breaks a rule of `duo.h`: a bottom frame after the top frame of the
same `retro_run`, two in one `retro_run`, one of another size than the bottom canvas, or a top frame larger than the
top canvas. Run it without arguments for the full text.

| Option | Does |
|---|---|
| `--core CORE`, `--rom ROM` | the core and the game; `--info` instead of `--rom` only names the core and its exports |
| `--save-dir DIR` | the save directory given to the core |
| `--state FILE` | `retro_unserialize` the file before the first frame |
| `--frames N` | run N frames (600) |
| `--keys SCRIPT`, `--keys-file FILE` | key presses: `FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]` |
| `--screens TWxTH,BWxBH` | the top and bottom canvas in game pixels; bottom `0x0`: no bottom screen. Given to a core that takes them at run time (`desktop-two`, `android`); must be the compiled ones for any other. Makes the pictures `top`, `bottom` and `stacked` |
| `--no-bottom-frames` | a two-frame core: set no bottom callback, as a frontend that knows nothing of `duo.h` |
| `--shot FRAME:FILE` | write the standard video frame as the core gave it |
| `--shot-top FRAME:FILE`, `--shot-bottom FRAME:FILE` | write the top canvas, the bottom canvas (need `--screens`) |
| `--crc FRAME`, `--crc-every N` | print size, CRC32 and colours of the standard frame, and with `--screens` of `top`, `bottom` and `stacked` |
| `--rect FRAME:PICTURE:X,Y,W,H` | print the CRC32 of a rectangle of `frame`, `top`, `bottom` or `stacked`, and whether it is all black |
| `--ops SCRIPT` | tests only: the picture paths' calls, each made before its frame is run: `FRAME:CALL`, calls `split=Y,H`, `split=0`, `battle=PERIOD,DX,DY`, `battle=0`, `mirror=0\|1`, `hold=0\|1`, `keep` |
| `--save-state FRAME:FILE` | write `retro_serialize`'s bytes |
| `--roundtrip N:M` | serialize after N frames, run M, unserialize, run the same M again; fails unless both drew the same |
| `--mem`, `--verbose` | the process's resident memory; the core's info messages |

With `--screens` the two canvases are the same pictures from both builds. From a two-frame core, `top` is the top
frame centred on the top canvas (as a frontend shows it) and `bottom` the last bottom frame that was not `NULL`; from
a stacked core both are cut out of its frame. `stacked` is the stacked core's frame, or the two canvases laid out the
way a stacked core does, so the two builds can be compared CRC for CRC.

## Targets

A target is a file in `targets/` that sets the compile definitions of spec 6.2; `targets/duo_target.h` checks them.

| Preset | `DUO_OUTPUT` | `DUO_SCREENS` | Test entry |
|---|---|---|---|
| `desktop` | `STACKED` | `FIXED`, top 284x160, bottom 213x160 | yes |
| `desktop-two` | `TWO_FRAME` | `RUNTIME`, from `duo-run --screens` | yes |
| `android` | `TWO_FRAME` | `RUNTIME`, from the APK | no |

`DUO_BATTLE_WIDE` is 1 in all three; 0 leaves `battle_top.c` out of the build and a battle split shows the frame's
rows alone. `DUO_TEST_DRIVER` 1 compiles in `retro_duo_test` (`tests/duo_test.h`), through which `duo-run --ops`
makes the calls the Gen III frontend will make from inside `retro_run`. It is for tests only and is not in the
android build; once the frontend drives the split it goes away or stays for tests alone.

### What each output looks like

The top picture, made in `core/emu`:

| When | Size | Contents |
|---|---|---|
| nothing asked | 240x160 | the game's frame |
| split at row y (not a Gen III battle, or no look asked for) | 240 x y | the frame's rows above the split |
| split in a Gen III battle with the game's look | 284x160 | the scene (the frame's rows 0..111) with its background drawn on around it; a top canvas narrower than 284 shows its middle columns (256x160 on a 256-wide canvas) |
| held, or mirrored | as it was | the picture as it was when the hold or the mirror began (or the kept picture) |

The bottom canvas, a placeholder until milestone 3: black; while split, the band (240 x the split's height) unscaled
in its middle; while mirrored, the whole frame in its middle. A canvas narrower than 240 shows the band's middle.

`STACKED` (`desktop`): one standard frame, 284x320. The top canvas (284x160) with the top picture centred on it, above
the bottom canvas (213x160) centred under it; black elsewhere.

`TWO_FRAME` (`desktop-two`, `android`): the standard video frame is the top picture alone, at its own size, which
changes from frame to frame with no `SET_GEOMETRY`; the frontend centres it. The bottom canvas goes to the callback
of `retro_duo_set_bottom_refresh`, once per `retro_run` and before the standard video callback: the canvas when it
changed, `NULL` when it did not. Without a bottom screen (no call of `retro_duo_set_screens` yet, a `0x0` bottom
canvas, or no callback set) the game is whole on the top, nothing is cut and the callback is not called.

## What a frontend must know

- Pixels are XRGB8888. There are no core options.
- `need_fullpath` is true: the core maps the ROM from its file.
- The in-game save is `<save directory>/<ROM file name without extension>.sav`, read and written by the core
  (mGBA's own format, the old app's too). `retro_get_memory_data` gives nothing. With no save directory the game
  runs and its save is lost; with one that cannot be written, `retro_load_game` fails.
- A state is mGBA's own: `retro_unserialize` takes the bytes of a file written by `mCoreSaveStateNamed`.
  Loading one does not touch the save file; the game then sees the save as it was in the state, and the file gets
  those bytes when the game next saves. A split, a mirror or a hold is not part of a state.
- Two screens: `include/duo.h` (shared verbatim with rg-sp) and, for a core built with `DUO_SCREENS=RUNTIME`,
  `include/duo_screens.h`, which states the limits of the two sizes. Set the callback and the sizes after
  `retro_init` and before `retro_load_game`; the sizes again whenever one changes, between two `retro_run` calls.
- `retro_get_system_av_info` of a two-frame core: base 240x160, maximum 284x160 (the top canvas's width instead
  of 284 when it is compiled in and narrower).

## Layout

| Path | Contents |
|---|---|
| `libretro/` | the `retro_*` entry points, the duo exports, the per-frame flow of spec 6.5 and its two outputs |
| `emu/` | the only code that includes mGBA: `emu.c` (load, run, audio, states), `picture.c` (split, mirror, hold, kept picture: the old app's `core.c` picture paths), `battle_top.c` (the widened battle picture, the old app's file unchanged) |
| `include/` | `duo.h`, the two-screen contract shared with frontends; `duo_screens.h`, the `RUNTIME` setter |
| `targets/` | one `.cmake` file per target |
| `gen3/`, `gfx/` | the Gen III frontend, translated from the old app's Kotlin (milestones 2 and 3; step A so far), with its conventions: [gen3/README.md](gen3/README.md). `emu/SplitGate.c` is part of it too (no mGBA in it) |
| `tools/duo-run/` | the headless runner |
| `tools/common/` | CRC32 and the PNG writer, shared by `duo-run` and the Gen III test runner |
| `tests/` | CTest scripts that drive `duo-run`; `duo_test.h`, the test entry |
| `tests/gen3/` | the Gen III tests and their runner ([tests/README.md](tests/README.md)) |

Pixel order: mGBA draws `0x00BBGGRR` into the stage buffer, and `battle_top.c` works in that order. Each pixel is
swapped to XRGB8888 once, in `emu/picture.c`, on its way from the stage buffer into the top picture or the band.
