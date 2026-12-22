# Gen III tests: the Kotlin oracle and the C runner

The Gen III frontend in `core/gen3` and `core/gfx` is the old app's Kotlin translated file by file
([rewrite-spec.md](../../docs/rewrite-spec.md) 7 and 8.1). The Kotlin code is the oracle: a translated file is done
when every picture its C code builds equals the Kotlin picture, all 32 bits of every pixel. The Kotlin tests write
those pictures once (part 1); the C tests in `gen3/` are the same tests translated, and compare (part 2).
The other files of this folder are the tests of the built core, which drive `duo-run` (part 3, and
[core/README.md](../README.md)).

## 1. The reference: written by the Kotlin tests

**The old app and its Kotlin tests were deleted at the ship gate (2026-12-20).** The reference they wrote stays
where it is (`GEN3_REFERENCE`, this machine's folder is below) and is all the C tests need. To write it again, check
out commit `0afa124`, the last one with `app/` and the root Gradle build (`git worktree add <folder> 0afa124`), and
run the command below there. The paths under `app/` in this section are that commit's.

In Git Bash from that checkout's root, into an **empty** folder outside the repository:

```bash
GEN3_ROMS="D:/games/roms/Nintendo Game Boy Advanced" GEN3_CAPTURES="D:/projects/gba-duo-research/captures" GEN3_REFERENCE="D:/projects/gba-duo-research/duoboy-ref" GEN3_MOCKUPS="D:/Projects/gba-duo-duoboy/app/build/gen3-mockups" POPUP_MOCKS="D:/Projects/gba-duo-duoboy/app/build/gen3-mockups/popups" ./gradlew testDebugUnitTest --rerun --tests '*gen3*' --tests '*SplitGate*' --tests '*TopScreenController*' --tests '*ScreenProfile*' --tests '*BottomFit*'
```

130 tests, 0 failures, 0 skipped; 866 files (819 pictures, 47 texts), 44 MB; two runs give the same bytes. Notes:

- `--rerun`: Gradle does not see a changed environment variable and would run nothing.
- `GEN3_MOCKUPS` and `POPUP_MOCKS` (any scratch folders) must be set too: two tests build some pictures only for
  their mockups. The helper stops the run when they are missing. Without `GEN3_REFERENCE` the tests write nothing and
  run as they always did (130 tests, 1 skipped).
- The helper is `app/src/test/java/com/khumam/gbaduo/gen3/Reference.kt`; its comment is the format. In short:
  `<key>.pix` is 16 bytes (`DPIX`, version 1, width, height, little-endian) and the picture's `IntArray` as
  little-endian 32-bit ARGB; `<key>.txt` holds values that go with pictures (where a popup's layers are placed, a
  generated input); `manifest.txt` lists every file with its size and CRC32, sorted.
- A key is `<Kotlin test class>/<test or its helper>/<release, or "any">/<case or capture>`. To find the key of a
  picture, find its `Reference.picture(...)` or `PopupReference...(...)` line in the Kotlin test.
- The Kotlin tests are frozen (tag `duoboy-oracle` plus this writing): no translation step changes them.

## 2. The C tests

`gen3-tests.exe` is built by both desktop presets (`cmake --workflow --preset desktop`), beside `duo-run.exe`. It
links `duo_gen3` (the `DUO_GEN3_SOURCES` list in `core/CMakeLists.txt`: add each translated `.c` file there) and
every `gen3/*Test.c`. No emulator, no core DLL. Under CTest (`ctest --preset desktop`, and `desktop-two`):

| CTest test | Checks |
|---|---|
| `gen3_<Class>` | the tests of `gen3/<Class>.c`; skipped when every one of them was skipped |
| `gen3_reference` | every file of the reference's manifest is there, with its size and CRC32 |
| `gen3_coverage` | every reference file under a prefix listed in `gen3/coverage.txt` was compared by a test |
| `gen3_selftest`, `gen3_selftest_real_files` | the runner fails what is wrong and says where (`gen3/selftest/`, on made-up files); it reads this machine's ROMs and captures |

Set `GEN3_ROMS`, `GEN3_CAPTURES` and `GEN3_REFERENCE` (the three folders of the command above) before running.
A test whose files are missing is skipped, as the Kotlin one is; a picture test without `GEN3_REFERENCE` counts as
skipped, never as passed.

### Add a test file

One file per Kotlin test class, with the class's name: `gen3/BagScreenRomTest.c`. Nothing else to register (the
build finds `gen3/*Test.c`; the class is the file's name). Keep the Kotlin test's names and order.

```c
#include "t.h"
#include "bag_screen.h" /* the translated code under test */

TEST(theRebuildMatchesTheGamesPixels) {
	const struct T_Rom* rom = t_rom("firered");          /* NULL when GEN3_ROMS has no FireRed: "?: continue" */
	ASSUME(rom != NULL, "ROMs or captures not here");    /* assumeTrue: the test is skipped */
	struct T_Capture* snap = t_capture_ram("bag_%s_%s", rom->release, "open"); /* NULL when the file is not there */
	ASSUME(snap != NULL, "ROMs or captures not here");
	snap->mem.rom = rom->bytes;                          /* struct Gen3Mem: what the painters read */
	snap->mem.romSize = rom->size;
	...
	t_context("%s", "bag_firered_open");                 /* the Kotlin assertion's message, printed on a failure */
	ASSERT_EQ_INT(0, view.pocket);
	expect_picture(t_format("BagScreenRomTest/theRebuildMatchesTheGamesPixels/%s/bag_%s_open", rom->release,
	                        rom->release), pixels, 213, 160);
}
```

- **ROMs:** `t_rom(release)` for `firered`, `leafgreen`, `emerald`: `bytes` (byte i is address `0x08000000 + i`),
  `size`, and `code` / `revision` for `Gen3Game.detect`. `t_need_rom` skips the test instead of returning `NULL`.
- **Captures:** `t_capture_snap("popups/party_%s_%s", ...)` is a `.snap` file, the old snapshot slot whole;
  `t_capture_ram(...)` a `.ram` dump placed at IWRAM in a zeroed slot (as the Kotlin tests' `snapshot()`);
  `t_capture_blank()` a zeroed slot for memory built by hand. `capture->bytes` is the slot as `Snapshot.kt` lays it
  out (`T_SNAPSHOT_OFF_*`), the test's own copy, which it may change; `capture->mem` points into it.
- **Assertions** (`t.h` lists them): `ASSERT_TRUE`, `ASSERT_FALSE`, `ASSERT_EQ_INT`, `ASSERT_EQ_HEX`,
  `ASSERT_NE_INT`, `ASSERT_EQ_STR`, `ASSERT_EQ_INTS(T_INTS(2, 1, 0), actual, count)`, `ASSERT_EQ_BYTES`,
  `ASSERT_NULL`, `ASSERT_NOT_NULL`, `FAIL(...)`. A failed one ends its test; the next test runs.
  `t_alloc` and `t_format` give memory and strings that are freed when the test ends.
- **Inputs built in Kotlin code** (a `BandState`, a `BagView`, a fake ROM) are built again in C. The two the Kotlin
  generates are in the reference: read them with `t_reference_picture` and `t_reference_text`.
- **Not translated:** the comparisons with the game's own frames (the `.png` captures) and the mockup pictures. A C
  picture equal to the Kotlin one passes them by that.

### Compare a picture

`expect_picture(key, pixels, width, height)` with the pixels as the Kotlin `IntArray` has them (`0xAARRGGBB`).
`expect_text(key, text)` does the same for a `.txt`. Both report a difference and let the test go on, so one run
shows every picture that is off. A key with no reference is a failure. Write one for every `Reference` line of the
Kotlin test, the intermediate pictures too.

### When a picture is off

```
  FAIL SelfTest.onePixelChangedMustFail: picture SelfTest/gradient: 7x5, 1 of 35 pixels differ (0 only in the top
  byte); first at (3, 2): expected FF5A6405, actual FF5A6505; all inside (3, 2)..(3, 2)
       expected: .../core/build/scratch/tests-desktop/gen3/failures/SelfTest/gradient.expected.png
       actual:   ...gradient.actual.png
       diff:     ...gradient.diff.png
```

Look at the three PNGs under `core/build/scratch/tests-<preset>/gen3/failures/<key>.*` (small pictures are
enlarged). The diff is the expected picture dimmed, magenta where the colours differ, yellow where only the top
(alpha) byte does, which a PNG here does not show. Any reference picture as a PNG:
`.\build\desktop\gen3-tests.exe --png <key> build\scratch\look.png`. Fix the C code, never the reference.

### Recording new pictures (Ruby and Sapphire)

The Kotlin oracle never had Ruby or Sapphire. `gen3/RubySapphireRomTest.c` (no Kotlin class) builds their screens from
their ROMs and from captures of their memory (`GEN3_CAPTURES/rs_*.snap`, written by `duo-run --snap` from the research
states), and its pictures, under `RubySapphireRomTest/`, were recorded by the C code once they had been looked at.
With `GEN3_REFERENCE_RECORD=1` set, a picture whose key the manifest does not have is written to the reference and
added to `manifest.txt` (read again when the run ends and merged, sorted); a key the manifest has is compared as
always, so nothing already recorded is written again. Record one class at a time, from `core/`:

```powershell
$env:GEN3_REFERENCE_RECORD = "1"; .\build\desktop\gen3-tests.exe "RubySapphireRomTest.*"; Remove-Item Env:GEN3_REFERENCE_RECORD
```

Look at each new picture first (`failures/<key>.actual.png` from a run without the variable). Never record over a
FireRed, LeafGreen or Emerald picture: those are the oracle's.

### Run one test, or one class

From `core/`, in PowerShell, after `cmake --build --preset desktop`:

```powershell
.\build\desktop\gen3-tests.exe BagScreenRomTest.theRebuildMatchesTheGamesPixels
```

```powershell
.\build\desktop\gen3-tests.exe "BagScreenRomTest.*"
```

`ctest --preset desktop -R gen3_BagScreenRomTest` runs the class under CTest; `--list` prints the tests; `--unused`
lists the reference files no test used after a run of everything; `--help` the rest.

### Switch on the coverage check for a step

Add the key prefixes of the step's test classes to `gen3/coverage.txt`, one a line (`Gen3AssetsRomTest/`). From
then on `gen3_coverage` fails while a reference file under a listed prefix is not compared or read by any test, and
names the files. It also fails for a prefix that matches no reference file. At the end of milestone 3 the file is
the one line `*`: the whole manifest.

## 3. The frontend in the running core

No Kotlin test builds a picture through `Gen3Bottom` (the shell of step F), `BagPanel.update`, `PartyScreen.render` or
the live band, so there is no reference for the bottom canvas of the running game. These tests stand in for it.

### The walks (`walk.cmake`, `walks.cmake`, `walk_crcs.cmake`)

A walk is a state fixture (or power-on), keys through a game's screens, and checks: the top frame's size on a frame or
a span (`size=wide` is the widened battle picture as the canvas shows it), the bottom frame new or `NULL` (two-frame
cores), the bottom canvas black or a picture, the top or bottom canvas the same as (or not) at another frame. The
comment at the top of `walk.cmake` lists them. Each walk also names frames whose stacked picture's CRC32 must be the
one `walk_crcs.cmake` recorded, the same from both desktop cores; their top and bottom pictures are left in
`build/scratch/tests-<preset>/<game>_<walk>/` to look at.

To add a walk: write it in `walks.cmake` (`walk(<game> <name> STATE ... FRAMES ... KEYS ... CHECKS ... CRC_FRAMES ...)`),
run it (`ctest --preset desktop -R <game>_<name>`): it fails and prints `stacked CRCs: set(W_<game>_<name>_CRCS ...)`.
Look at the pictures in its scratch folder; when they are right, put that line in `walk_crcs.cmake`. A walk that
fails on a CRC after a change of the code means a picture changed: look at it, and record the new line only if the new
picture is the right one.

### The cross-check (`cross_check.cmake`, `gen3/CrossCheckTest.c`)

For FireRed and Emerald, seven screens each (a battle's commands, the Bag's list, an item's menu, the toss quantity
box, the party menu, a Pokémon's menu, the idle party), reached by walks: after the case's frame `duo-run` writes the
game's memory as a `.snap` (`--snap`, from `retro_serialize`) and the core's bottom canvas as a `.pix`, into
`build/scratch/tests-<preset>/cross_check/cross/`. Then `gen3-tests CrossCheckTest.*` runs with `GEN3_CAPTURES` set to
that folder: each test builds the screen from the memory with the calls the Kotlin tests make (the pictures the
reference matched), lays it on a canvas of the `.pix`'s size as the painter's drawing calls do, and compares every
pixel. Under its own name (`gen3_CrossCheckTest`, with the research captures) every test is skipped.

### The rest

`mirror_frames.cmake` (`desktop-two`): a mirrored menu (the summary screen) on the Retroid's 213x160 canvas goes out
as a 240x160 bottom frame, compared pixel for pixel with the game's frame of the same emulated frame, which a run
without a bottom screen gives as its top frame (the frontend only reads the game, so both runs emulate the same
frames); every switch between the two bottom sizes is a picture; on 256x192 the frames are the canvas with the game's
frame whole in their middle. The stacked core cannot send that frame: `two_outputs` compares the middle 213 columns
there, and the summary walk's recorded CRCs are of the cut picture.

`two_outputs.cmake` (the same walks on both desktop cores, the stacked frame after every frame), `split_state.cmake`
(a state round-trip with a split on), `no_bottom.cmake` and `screens_change.cmake` (`desktop-two`: no bottom screen,
and the canvases changing while the game runs, with `duo-run --screens-at`). They replace milestone 1's tests, which
made the picture paths' calls by hand through a test entry in the core (`DUO_TEST_DRIVER`, gone in step F): the
frontend makes every one of those calls now. No longer checked by a test: the split's limits (`emu_set_split`
refusing a split under 64 rows or a band past the frame: the frontend only ever asks for 112 + 48 or none, so no
caller reaches them) and a hold whose kept picture has another size than the picture (not put back).