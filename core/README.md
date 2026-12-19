# duoboy core

The libretro core of the GBADuo rewrite ([docs/rewrite-spec.md](../docs/rewrite-spec.md)): mGBA 0.10.5 (GBA only)
behind `retro_*`, built per target with everything fixed at compile time. Milestone 0: the game alone, no bottom
picture yet.

Run every command from `core/`, in PowerShell. Build output goes to `core/build/<preset>/`.

## Build

Desktop (`duoboy_libretro.dll` and `duo-run.exe`, about 40 s from clean):

```powershell
cmake --workflow --preset desktop
```

Android (`duoboy_libretro.so`, arm64-v8a, about 20 s from clean):

```powershell
cmake --workflow --preset android
```

Needs on this machine: CMake 3.25 or newer on `PATH`, MSYS2 UCRT64 gcc and ninja in `C:\msys64\ucrt64\bin`,
`ANDROID_HOME` with NDK `27.2.12479018`. The presets put `C:\msys64\ucrt64\bin` first on `PATH` themselves, so
always build through a preset: the other MinGW on this PC's `PATH` makes gcc fail without a message.

Without presets (any CMake from 3.22.1, for example from Gradle):

```powershell
cmake -S . -B build/desktop -G Ninja -DDUO_TARGET=desktop -DCMAKE_BUILD_TYPE=Release
```

## Test

```powershell
$env:GEN3_ROMS = "D:/games/roms/Nintendo Game Boy Advanced"
$env:GEN3_SAVES = "D:/projects/gba-duo-research/saves"
ctest --preset desktop
```

About 45 s. Tests whose ROMs (`GEN3_ROMS`) or save fixtures (`GEN3_SAVES`) are missing are skipped, not failed;
`ctest --preset desktop -V` prints why. Fixtures are copied before use. The tests write pictures and saves under
`build/scratch/tests-desktop/<test>/`.

## Run a game

```powershell
.\build\desktop\duo-run.exe --core build\desktop\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --save-dir build\scratch\play --frames 3600 --keys "500:A 900:A 1200-3600/60:A" --shot 600:build\scratch\play\title.png --shot 3600:build\scratch\play\end.png --mem
```

`duo-run` is headless: it presses the scripted keys, writes the pictures asked for (`.png` or `.bmp`), and prints
the last frame's CRC32, the time per `retro_run` and, with `--mem`, the process's resident memory. Run it without
arguments for every option (`--state`, `--save-state`, `--roundtrip`, `--crc`, `--keys-file`).

## Targets

A target is a file in `targets/` that sets the compile definitions of spec 6.2; `targets/duo_target.h` checks them.

| Preset | `DUO_OUTPUT` | `DUO_SCREENS` | Standard frame in milestone 0 |
|---|---|---|---|
| `desktop` | `STACKED` | `FIXED`, top 284x160, bottom 213x160 | 284x320: the game centred in the top half, the bottom half black |
| `android` | `TWO_FRAME` | `RUNTIME` | 240x160: the game; exports `retro_duo_set_bottom_refresh` and `retro_duo_set_screens`, which only store what they are given |

## What a frontend must know

- Pixels are XRGB8888. There are no core options.
- `need_fullpath` is true: the core maps the ROM from its file.
- The in-game save is `<save directory>/<ROM file name without extension>.sav`, read and written by the core
  (mGBA's own format, the old app's too). `retro_get_memory_data` gives nothing. With no save directory the game
  runs and its save is lost; with one that cannot be written, `retro_load_game` fails.
- A state is mGBA's own: `retro_unserialize` takes the bytes of a file written by `mCoreSaveStateNamed`.
  Loading one does not touch the save file; the game then sees the save as it was in the state, and the file gets
  those bytes when the game next saves.

## Layout

| Path | Contents |
|---|---|
| `libretro/` | the `retro_*` entry points and the duo exports |
| `emu/` | the mGBA wrapper; the only code that includes mGBA |
| `include/` | `duo.h`, the two-screen contract shared with frontends; `duo_screens.h`, the `RUNTIME` setter |
| `targets/` | one `.cmake` file per target |
| `tools/duo-run/` | the headless runner |
| `tests/` | CTest scripts that drive `duo-run` |
