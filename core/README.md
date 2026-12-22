# duoboy core

The libretro core of the GBADuo rewrite ([docs/rewrite-spec.md](../docs/rewrite-spec.md)): mGBA 0.10.5 (GBA only)
behind `retro_*`, built per target with everything fixed at compile time.

Milestone 3: the core runs the Gen III frontend (the old app's Kotlin translated to C, [gen3/README.md](gen3/README.md))
inside `retro_run`. For FireRed, LeafGreen, Emerald, Ruby and Sapphire the bottom canvas shows the battle's windows,
the level-up window and the idle party rebuilt from the game's own art (Ruby and Sapphire's party menu, an older
design, as they draw it: `gen3/party/PartyScreenRs.c`); for any other game it is black. The frontend asks `core/emu` for the battle split, the
widened battle picture, the mirror and the hold through the old app's `TopScreenController`.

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
| `desktop` | `duoboy_libretro.dll` (one stacked frame), `duo-run.exe`, `gen3-tests.exe` | about 45 s |
| `desktop-two` | `duoboy_libretro.dll` (two frames), `duo-run.exe`, `gen3-tests.exe` | about 45 s |
| `android` | `duoboy_libretro.so`, arm64-v8a (two frames) | about 20 s |

Needs on this machine: CMake 3.25 or newer on `PATH`, MSYS2 UCRT64 gcc and ninja in `C:\msys64\ucrt64\bin`,
`ANDROID_HOME` with NDK `27.2.12479018`. The presets put `C:\msys64\ucrt64\bin` first on `PATH` themselves, so
always build through a preset: the other MinGW on this PC's `PATH` makes gcc fail without a message.

Without presets (any CMake from 3.22.1, for example from Gradle):

```powershell
cmake -S . -B build/desktop -G Ninja -DDUO_TARGET=desktop -DCMAKE_BUILD_TYPE=Release
```

## Test

Build both desktop presets first (some tests run the same script on both cores), then:

```powershell
$env:GEN3_ROMS = "D:/games/roms/Nintendo Game Boy Advanced"
$env:GEN3_SAVES = "D:/projects/gba-duo-research/saves"
$env:GEN3_CAPTURES = "D:/projects/gba-duo-research/captures"
$env:GEN3_REFERENCE = "D:/projects/gba-duo-research/duoboy-ref"
ctest --preset desktop -j 8
ctest --preset desktop-two -j 8
```

About 30 s each with `-j 8`. Tests whose ROMs (`GEN3_ROMS`), save fixtures (`GEN3_SAVES`), captures
(`GEN3_CAPTURES`) or Kotlin reference pictures (`GEN3_REFERENCE`) are missing are skipped, not failed;
`ctest --preset desktop -V` prints why. Fixtures are copied before use. The tests write pictures and saves under
`build/scratch/tests-<preset>/<test>/`. `gen3_CrossCheckTest` is always skipped under its own name: `cross_check` runs
it on the files it writes.

| Tests | Check |
|---|---|
| `core_info`, `*_boot`, `*_state_roundtrip`, `firered_save_roundtrip`, `*_old_states` | milestone 0: the game runs, saves and states round-trip |
| `<game>_<walk>` (`walks.cmake`) | the frontend in the running game: a state fixture, keys through its screens, then per frame the top frame's size and whether the bottom frame is new or `NULL` (two-frame cores), black or a picture, held tops, and the stacked picture's CRC32 at chosen frames as recorded after the pictures were looked at ([tests/README.md](tests/README.md)) |
| `<game>_<walk>_256x192` (`desktop-two`) | four of the walks on the RG DS Plus's canvases: the widened picture capped to 256, the 213x160 pictures centred |
| `cross_check`, `cross_check_256x192` | 14 bottom canvases of the running core (battle, Bag list, item menu, toss box, party menu, a Pokémon's menu, idle party; FireRed and Emerald) equal, pixel for pixel, the picture the verified painters build from the same frame's memory |
| `*_two_outputs` | seven walks give the same stacked frame after every frame from both desktop cores (while a menu is mirrored, its middle 213 columns: the stacked core cuts it) |
| `*_split_state_roundtrip` | a state round-trips with the frontend running and a split on |
| `*_no_bottom`, `*_screens_change` (`desktop-two`) | no bottom screen (a 0x0 canvas or no callback): whole on the top, no bottom frames; the canvases changing while the game runs |
| `*_mirror_frames` (`desktop-two`) | the summary screen mirrored: a 240x160 bottom frame on 213x160 equal to the game's frame, never `NULL` at a switch of size, canvas frames with the frame centred on 256x192 |
| `gen3_*` | the Gen III tests, which link `core/gen3` without the core: the Kotlin tests translated, their pictures against the Kotlin reference ([tests/README.md](tests/README.md)) |

## What happens in `retro_run`

`libretro/libretro.c` calls the frontend through one seam, `libretro/frontend_run.c` (which includes no libretro or
mGBA header; `core/gen3` and `core/gfx` include neither either). The order is the old app's `EmuThread` loop
(decision D12):

1. `screens_check`: if the canvases changed since the frontend was last told (`retro_duo_set_screens`, a bottom
   callback set or taken away), `frontend_screens`: the session's `screensChanged`, and for a bottom screen a new
   painter (`newBottomPainter`, started afresh), as the old app opened a new bottom screen for each change. Without a
   bottom screen the split, mirror and hold end at once and the controller starts again.
2. With a bottom screen, `frontend_before_frame`: `TopScreenController.apply` (the mirror and the hold, then the
   split) through `NativeTopScreenCore` on `emu_*`.
3. `emu_run` and `emu_compose`: the frame, then the top picture (whole, split, held, or widened) and the band.
4. With a bottom screen, `frontend_after_frame`: `core/emu` fills the `struct Gen3Mem` (live IWRAM, EWRAM, VRAM,
   palettes, OAM; the band and the hold and mirror flags as the old snapshot carried them; the ROM from a read-only
   mapping of the ROM file that stays put while mGBA's own moves), the memory is published as the frame's snapshot
   (`Gen3Native`), and `TopScreenController.step(frontend.afterFrames())` steadies what the top shows from the next
   frame on; its `keepTop` copies the picture composed in step 3.
5. With a bottom screen, `paint_bottom`: the painter's `frame` (`Gen3Bottom` through `LateBottom`; none for the plain
   frontend) draws on the bottom canvas when what it shows changed (a mirrored menu on a canvas smaller than 240x160:
   on a 240x160 frame of its own instead, two-frame cores); it is a new bottom picture only when the painter drew and
   some pixel differs from the one out there, or its size differs from the last one's.
6. `TWO_FRAME`: the bottom frame (the canvas, or `NULL`), then the top frame. `STACKED`: one frame, the top canvas above
   the bottom canvas.

The old app painted the bottom screen on its own thread a frame or more behind the top (its render thread took the
newest snapshot at the next vsync). Now the bottom is painted from the same frame's memory and goes out with that
frame's top. The Kotlin's steadiness counts snapshots, which arrived about once a frame then too, so its timings
(two snapshots for a new screen, three loops for the split to end) are the same in frames.

Without a bottom screen (`RUNTIME` with no sizes yet, a 0x0 bottom canvas, or no callback) steps 2, 4 and 5 do not run.
Everything the frontend needs is allocated in `retro_load_game` (about 13.5 MB for FireRed, Emerald, Ruby or Sapphire,
nothing for any other game) and freed in `retro_unload_game`; nothing is allocated in between (measured
with the counting build below). At `retro_unload_game` the core logs one info line, `stats: ...`: how many
`retro_run`, their average and longest time, the bottom painting's average and longest time, how often the painter drew
and how many new bottom pictures went out.

## Run a game

A battle, FireRed, as the top and bottom canvases (and, for the stacked build, the one frame). Copy a state before
running on it.

```powershell
New-Item -ItemType Directory -Force build\scratch\play | Out-Null
Copy-Item D:\projects\gba-duo-research\saves\firered\wild_action_menu.ss build\scratch\play\
.\build\desktop-two\duo-run.exe --core build\desktop-two\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --state build\scratch\play\wild_action_menu.ss --frames 60 --screens 284x160,213x160 --shot-top 60:build\scratch\play\top.png --shot-bottom 60:build\scratch\play\bottom.png
```

```powershell
.\build\desktop\duo-run.exe --core build\desktop\duoboy_libretro.dll --rom "D:\games\roms\Nintendo Game Boy Advanced\Pokemon - FireRed Version (USA, Europe) (Rev 1).gba" --state build\scratch\play\wild_action_menu.ss --frames 60 --shot 60:build\scratch\play\stacked.png
```

### Pictures of each screen

The walks of `tests/walks.cmake` reach every screen from a fixture with scripted keys; take a picture at the frame a
walk names. Copy the fixture first, as above. With the stacked core, `--shot FRAME:FILE` writes both canvases in one
picture. FireRed's fixtures (Emerald's have the same names, but `route101_grass` and `bag_route101_grass`):

| Screen | `--state` | `--keys` | Frame |
|---|---|---|---|
| placeholder (before a save is loaded) | none (power-on) | | 600 |
| idle party | `party3_grass.ss` | | 30 |
| battle intro, its message printing | `wild_battle_intro.ss` | | 45, 130 |
| command menu; move menu; cursor on BAG | `wild_action_menu.ss` | `20:A 60:B 90:RIGHT` | 10; 30; 100 |
| move menu from the state | `wild_move_menu.ss` | | 10 |
| fade into the Bag from a battle; the Bag from a battle | `bag_wild_action_menu.ss` | `20:RIGHT 40:A 200:B` | 50; 150 |
| the party from a battle | `party6_action_menu.ss` | `20:DOWN 40:A 200:B` | 150 |
| the Bag: fade in; ITEMS; another pocket; an item's menu; toss quantity 2; the idle party after | `bag_route1_grass.ss` | `10:START 40:UP 55:UP 70:A 150:RIGHT 180:LEFT 210:A 250:DOWN 265:DOWN 280:A 310:UP 340:B 360:B` | 80; 140; 165; 240; 330; 450 |
| the party menu: fade in; the menu; a Pokémon's menu | `party6_grass.ss` | `10:START 40:UP 55:UP 70:UP 90:A 200:DOWN 230:A 300:B 340:B` | 100; 150; 250 |
| level-up: message, page 1, page 2, the battle's end fade, the idle party (Emerald: 480, 530, 580, 700, 1000 with `200-700/45:A`) | `levelup_ready.ss` | `20:A 50:A 200-2160/45:A` | 1880, 1930, 1980, 2100, 2400 |
| a trainer's intro | `rival_battle_intro.ss` | | 100 |

Ruby and Sapphire (`Pokemon - Ruby Version (USA, Europe) (Rev 2).gba`): `wild_action_menu` (Birch's first battle),
`wild_move_menu`, `wild_battle_intro`, `route101_grass` (the idle party; START: the Bag, the party, the summary) and
`levelup_ready` (the foe at 2 HP: `20:A 50:A 200-1100/45:A`, page 1 at frame 850 in Ruby, 990 in Sapphire). The RG DS Plus's canvases from the two-frame core: `--screens 256x192,256x192`.

### duo-run

`duo-run` is headless. It loads the core, the ROM and a state, presses the scripted keys, runs frames, writes pictures
(`.png`, `.bmp`, or `.pix`, the Gen III tests' format with every pixel's 32 bits) and prints CRC32s, the time per
`retro_run`, and a two-frame core's bottom frames counted (new, `NULL`). It fails a run in which a two-frame core breaks
a rule of `duo.h`: a bottom frame after the top frame of the same `retro_run`, two in one `retro_run`, one of another
size than the bottom canvas (or 240x160 while the canvas is smaller: a mirrored menu, kept at its size as `bottom`,
cut to the canvas in `stacked`), a `NULL` one with no picture of that size before it, or a top frame larger than the
top canvas. Run it without arguments for the full text.

| Option | Does |
|---|---|
| `--core CORE`, `--rom ROM` | the core and the game; `--info` instead of `--rom` only names the core and its exports |
| `--save-dir DIR` | the save directory given to the core |
| `--state FILE` | `retro_unserialize` the file before the first frame |
| `--frames N` | run N frames (600) |
| `--keys SCRIPT`, `--keys-file FILE` | key presses: `FRAME[-LAST/EVERY]:KEY[+KEY...][*HOLD]` |
| `--screens TWxTH,BWxBH` | the top and bottom canvas in game pixels; bottom `0x0`: no bottom screen. Given to a core that takes them at run time (`desktop-two`, `android`); must be the compiled ones for any other. Makes the pictures `top`, `bottom` and `stacked` |
| `--screens-at FRAME:TWxTH,BWxBH` | a two-frame `RUNTIME` core: new canvases before FRAME is run (the APK's second display coming or going) |
| `--no-bottom-frames` | a two-frame core: set no bottom callback, as a frontend that knows nothing of `duo.h` |
| `--frames-log` | a line a frame: the top frame's size, and a two-frame core's bottom frame (`new`, `null`, `none`) with its size |
| `--shot FRAME:FILE` | write the standard video frame as the core gave it |
| `--shot-top FRAME:FILE`, `--shot-bottom FRAME:FILE` | write the top canvas, the bottom canvas (need `--screens`) |
| `--crc FRAME`, `--crc-every N` | print size, CRC32 and colours of the standard frame, and with `--screens` of `top`, `bottom` and `stacked` |
| `--rect FRAME:PICTURE:X,Y,W,H` | print the CRC32 of a rectangle of `frame`, `top`, `bottom` or `stacked`, and whether it is all black |
| `--save-state FRAME:FILE` | write `retro_serialize`'s bytes |
| `--snap FRAME:FILE` | write the game's memory as a Gen III test capture (`.snap`: IWRAM, EWRAM, VRAM, palettes, OAM from `retro_serialize`) |
| `--roundtrip N:M` | serialize after N frames, run M, unserialize, run the same M again; fails unless both drew the same |
| `--mem`, `--verbose` | the process's resident memory; the core's info messages (its `stats:` line among them) |

With `--screens` the two canvases are the same pictures from both builds. From a two-frame core, `top` is the top
frame centred on the top canvas (as a frontend shows it) and `bottom` the last bottom frame that was not `NULL`; from
a stacked core both are cut out of its frame. `stacked` is the stacked core's frame, or the two canvases laid out the
way a stacked core does, so the two builds can be compared CRC for CRC.

### The allocation count

A scratch build with `-DDUO_COUNT_ALLOCATIONS=ON` (never set by a preset) counts every `malloc`, `calloc`, `realloc` and
`free` of the core's own code (not mGBA's: `tools/alloc-count/alloc_count.h` is forced into `core/emu`, `core/libretro`,
`core/gen3` and `core/gfx` only), and `duo-run` prints the counts after `retro_load_game` and between it and
`retro_unload_game`:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake -S . -B build/scratch/count -G Ninja -DDUO_TARGET=desktop-two -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DDUO_COUNT_ALLOCATIONS=ON
cmake --build build/scratch/count --target duoboy_libretro duo-run
```

Then run `build\scratch\count\duo-run.exe --core build\scratch\count\duoboy_libretro.dll ...` as above; it prints
`allocations by the core's code between retro_load_game and retro_unload_game: 0 calls, 0 bytes`.

## Targets

A target is a file in `targets/` that sets the compile definitions of spec 6.2; `targets/duo_target.h` checks them.

| Preset | `DUO_OUTPUT` | `DUO_SCREENS` |
|---|---|---|
| `desktop` | `STACKED` | `FIXED`, top 284x160, bottom 213x160 |
| `desktop-two` | `TWO_FRAME` | `RUNTIME`, from `duo-run --screens` |
| `android` | `TWO_FRAME` | `RUNTIME`, from the APK |

`DUO_BATTLE_WIDE` is 1 in all three; 0 leaves `battle_top.c` out of the build and a battle split shows the frame's
rows alone (240x112). The core and its Gen III frontend are the same in every target; only how the pictures leave it
differs. (A `FIXED` `TWO_FRAME` target, the future `rgdsplus` one at 256x192 for both canvases, and `DUO_BATTLE_WIDE`
0 compile and run; no preset has them yet.)

### What each output looks like

The top picture, made in `core/emu` as the frontend asks:

| When | Size | Contents |
|---|---|---|
| nothing asked (no battle scene, no menu, or no bottom screen) | 240x160 | the game's frame |
| a Gen III battle's scene (FireRed, LeafGreen, Emerald, Ruby, Sapphire) | 284x160 | the scene (the frame's rows 0..111) with its background drawn on around it; a top canvas narrower than 284 shows its middle columns (256x160 on a 256-wide canvas) |
| a battle split without the widened look (`DUO_BATTLE_WIDE` 0) | 240x112 | the frame's rows above the split |
| held (a menu on its way in or out, the level-up window), or mirrored (the Bag, the party) | as it was | the picture as it was when the hold began, or the kept picture from before the fade |

The bottom canvas: the frontend's picture, in game pixels. The Gen III layouts are 213x160, centred on a larger canvas
(the rest the picture's own backdrop, edge colour or edge columns, as the old app drew it). Black for a game without a
frontend of its own, and before the frontend's first picture.

A full-screen menu the frontend does not rebuild (the summary, the Pokédex, a setup frame between two screens) is
mirrored: the game's whole frame. On a canvas at least 240x160 (the RG DS Plus's 256x192) it lies centred, unscaled,
in the canvas, the rest in the menu's own padding colour from the game's palette, as the old app filled it. On a
smaller canvas (the Retroid's 213x160) the two-frame core sends that frame whole as a 240x160 bottom frame instead, for
the frontend to scale to its screen as the old app did (decided by the coordinator: the core never scales, and 213
columns would lose 27 of the menu's).

`STACKED` (`desktop`): one standard frame, 284x320. The top canvas (284x160) with the top picture centred on it, above
the bottom canvas (213x160) centred under it; black elsewhere. A limit of this test-only output: its frame has one size,
so a mirrored menu shows only its middle 213 columns there (columns 13 to 225 of 240).

`TWO_FRAME` (`desktop-two`, `android`): the standard video frame is the top picture alone, at its own size, which
changes from frame to frame with no `SET_GEOMETRY`; the frontend centres it. The bottom canvas goes to the callback
of `retro_duo_set_bottom_refresh`, once per `retro_run` and before the standard video callback: the canvas when it
changed, `NULL` when it did not (most frames); while a menu is mirrored on a canvas smaller than 240x160, the 240x160
frame (pitch 960 bytes) in its place. A bottom frame of another size than the last one is never `NULL`. Without a bottom screen (no call of `retro_duo_set_screens` yet, a `0x0`
bottom canvas, or no callback set) the game is whole on the top, nothing is cut and the callback is not called.

## What a frontend must know

- Pixels are XRGB8888 (the X byte of the top picture is not uniform: do not read it as alpha). There are no core
  options.
- `need_fullpath` is true: the core maps the ROM from its file (twice: mGBA's mapping and a read-only one for the
  frontend's art, which stays put when mGBA moves its own; the second is only touched where the art is read).
- The in-game save is `<save directory>/<ROM file name without extension>.sav`, read and written by the core
  (mGBA's own format, the old app's too). `retro_get_memory_data` gives nothing. With no save directory the game
  runs and its save is lost; with one that cannot be written, `retro_load_game` fails.
- A state is mGBA's own: `retro_unserialize` takes the bytes of a file written by `mCoreSaveStateNamed`.
  Loading one does not touch the save file; the game then sees the save as it was in the state, and the file gets
  those bytes when the game next saves. Nothing of the frontend is in a state: after a load or a reset it reads the
  game again on the next frames (what it showed stays until the game's screen has held two snapshots).
- Two screens: `include/duo.h` (shared verbatim with rg-sp) and, for a core built with `DUO_SCREENS=RUNTIME`,
  `include/duo_screens.h`, which states the limits of the two sizes. Set the callback and the sizes after
  `retro_init` and before `retro_load_game`; the sizes again whenever one changes (the second display appearing,
  going away, or switched off: bottom 0x0), between two `retro_run` calls. The first bottom frame after a change is
  never `NULL`. A bottom screen that goes away ends the split, the mirror and the hold at once; one that comes back gets
  its first picture within three frames, the split within three.
- The bottom frame (two-frame cores) is the bottom canvas's size, or 240x160 while a full-screen menu is mirrored on a
  canvas smaller than that. Both may come in one session, any number of times; the first of each run of one size is a
  picture. The APK shows a canvas-sized frame at its whole-number scale, centred (6x on the Retroid), and scales a
  240x160 frame to fit the bottom screen, centred, nearest-neighbour, black around it: this is how the old app drew
  that frame (`gen3/Gen3Bottom.kt` `renderMirror`, `screens/BottomSurface.kt`):
  - the surface is the whole bottom display (1280x960 on the Retroid; `BottomScreen` fills it, no bars), RGBX_8888,
    drawn with `lockHardwareCanvas`;
  - scale `min(width / 240, height / 160)` as a fraction, not a whole number: limited by the width on a 4:3 screen
    (1280 / 240 = 5.333 on the Retroid, against 6 for the rebuilt screens), so the frame is `round(240 * scale)` x
    `round(160 * scale)` = 1280x853 there;
  - centred both ways: x = (1280 - 1280) / 2 = 0, y = (960 - 853) / 2 = 53 (integer division), so 53 screen rows above
    and 54 below;
  - no filtering (`Paint.isFilterBitmap = false`): nearest-neighbour;
  - the rows above and below were filled with the menu's padding colour (one colour of the game's palette RAM, the menu
    screen's own `MenuScreens.callbacks` entry, fading with the game; black before one is known). That colour does not
    leave the core with the 240x160 frame: drawn black by the APK, those 107 rows are what is visibly lost (the menus'
    edges are mostly that colour or near it). Nothing was laid over the frame (no fade overlay on the mirror).
- `retro_get_system_av_info` of a two-frame core: base 240x160, maximum 284x160 (the top canvas's width instead
  of 284 when it is compiled in and narrower). Audio: 32768 Hz, interleaved stereo, about 549 sample pairs a frame;
  59.7275 frames a second.

## Layout

| Path | Contents |
|---|---|
| `libretro/` | `libretro.c`: the `retro_*` entry points, the duo exports, the per-frame flow and its two outputs; `frontend_run.c`: the seam to the Gen III frontend (the old app's `EmuThread` loop as it concerns the two pictures, `NativeTopScreenCore`) |
| `emu/` | the only code that includes mGBA: `emu.c` (load, run, audio, states, the frontend's `struct Gen3Mem`), `picture.c` (split, mirror, hold, kept picture: the old app's `core.c` picture paths), `battle_top.c` (the widened battle picture, the old app's file unchanged) |
| `include/` | `duo.h`, the two-screen contract shared with frontends; `duo_screens.h`, the `RUNTIME` setter |
| `targets/` | one `.cmake` file per target |
| `gen3/`, `gfx/` | the Gen III frontend, translated from the old app's Kotlin, with its conventions: [gen3/README.md](gen3/README.md). `emu/SplitGate.c` is part of it too (no mGBA in it). Linked into the core as the library `duo_gen3` |
| `tools/duo-run/` | the headless runner |
| `tools/common/` | CRC32 and the PNG writer, shared by `duo-run` and the Gen III test runner |
| `tools/alloc-count/` | the allocation counter of a test build (`DUO_COUNT_ALLOCATIONS`) |
| `tests/` | CTest scripts that drive `duo-run` ([tests/README.md](tests/README.md)) |
| `tests/gen3/` | the Gen III tests and their runner |

Pixel order: mGBA draws `0x00BBGGRR` into the stage buffer, and `battle_top.c` works in that order. Each pixel is
swapped to XRGB8888 once, in `emu/picture.c`, on its way from the stage buffer into the top picture. The band the
frontend reads stays in mGBA's order (as the old app's snapshot held it); the frontend converts it as Android's
`copyPixelsFromBuffer` did.
