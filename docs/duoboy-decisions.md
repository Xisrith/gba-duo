# duoboy decisions log

Decisions the orchestrator made while working unattended (see
[duoboy-orchestrator.md](duoboy-orchestrator.md)). Newest last. Times are local PC time.

Each entry: the question, the options seen, the choice and why, and how to undo it.

---

## D1. 2026-12-19: where the brief was read from

- **Question:** the thread's own worktree is branched from `main`, which has no
  `docs/duoboy-orchestrator.md`. The file exists only on `gen3-bottom-base`.
- **Options:** (a) stop and ask; (b) read it from `gen3-bottom-base` with `git show`.
- **Chose:** (b). The brief says to branch `duoboy` from `gen3-bottom-base`, so that branch
  is where it was meant to be read.
- **Undo:** nothing to undo. The thread's worktree
  (`xisrith/configure-duoboy-orchestrator-thr_fuj4jwtgi8`) was left untouched and holds no
  work.

## D2. 2026-12-19: where the `duoboy` worktree lives

- **Question:** which folder holds the `duoboy` worktree.
- **Options:** (a) next to the thread's worktree under the bb worktrees folder on drive C:;
  (b) `D:\Projects\gba-duo-duoboy`.
- **Chose:** (b). Drive C: had 3.9 GB free at the start, too little for CMake, NDK and
  Gradle build output, and the C: path is about 95 characters long before the repo starts,
  which risks Windows path-length failures in native builds. D: had 412 GB free.
- **Undo:** `git worktree remove D:\Projects\gba-duo-duoboy` from the main checkout (the
  `duoboy` branch and its commits stay).

## D3. 2026-12-19: committing without asking

- **Question:** `main`'s `AGENTS.md` says commits are the user's; `gen3-bottom-base`'s
  `AGENTS.md` and the brief say agents commit on their own branch.
- **Options:** (a) leave everything uncommitted; (b) commit on `duoboy` only.
- **Chose:** (b). The user's instruction in the thread was to follow the brief, the brief
  asks for a commit per verified step, and `duoboy` is branched from `gen3-bottom-base`
  whose rules allow it. Nothing is merged or pushed.
- **Undo:** delete the `duoboy` branch; no other branch is changed.

## D4. 2026-12-19: mGBA submodule in the new worktree

- **Question:** the new worktree had an empty `engine/mgba`.
- **Options:** (a) clone from GitHub; (b) `git submodule update --init --reference` the
  main checkout's existing clone.
- **Chose:** (b), same pin (0.10.5, `26b7884`). No download, and it only reads the main
  checkout's objects.
- **Undo:** `git submodule deinit engine/mgba` in the `duoboy` worktree.

## D5. 2026-12-19: Kotlin reference tests confirmed before any code

- **Question:** can the old app's Gen III tests run on this machine (they are the oracle)?
- **Result:** yes. `gradlew testDebugUnitTest --tests '*gen3*' --tests '*SplitGate*'` in the
  `duoboy` worktree: 100 tests, 0 failures, 1 skipped (in `BagScreenRomTest`). Log:
  `D:\projects\gba-duo-research\coord\duoboy-kotlin-baseline.log`.
- **Note for M2:** that filter leaves out `TopScreenControllerTest`, `ScreenProfileTest` and
  `BottomFitTest` (packages `frontend` and `screens`), which step A translates. M2a adds
  them to the reference run.

## D6. 2026-12-19 (M0): C toolchain

- **Options:** MSYS2 UCRT64 gcc 16.2.0, or the MinGW in the user profile (`.local\mingw64`).
- **Chose:** UCRT64, linked `-static`, forced first on `PATH` by `core/CMakePresets.json`.
  It is the setup rg-sp documents; the other MinGW first on `PATH` makes gcc fail silently.
  Both give the same frame CRC for the same script.
- **Undo:** change the `PATH` line in `core/CMakePresets.json`.

## D7. 2026-12-19 (M0): where the in-game save lives

- **Question:** spec 6.3 says the frontend gives a save path and the core reads and writes
  the save there. Standard libretro frontends instead read `retro_get_memory_data`.
- **Chose:** the core writes `<save directory>/<ROM name>.sav` itself (mGBA's format, the
  old app's too) and `retro_get_memory_data` returns nothing. This follows the spec's
  wording and decision 15. Cost: rg-sp's launcher, which writes `.srm` from
  `retro_get_memory_data`, will not save for this core until one side changes.
- **Undo:** return the save RAM from `retro_get_memory_data` in `core/libretro/libretro.c`
  (mGBA's own libretro port shows how). Recommend deciding this with rg-sp before
  milestone 6.

## D8. 2026-12-19 (M0): `retro_duo_set_screens` signature

- **Question:** the spec names the call but `duo.h` (shared verbatim with rg-sp) does not
  declare it.
- **Chose:** a second header, `core/include/duo_screens.h`:
  `void retro_duo_set_screens(unsigned top_w, unsigned top_h, unsigned bottom_w, unsigned bottom_h)`
  in game pixels; bottom 0x0 means no bottom screen. `duo.h` stays verbatim.
- **Undo:** edit the one header and its one caller (the APK).

## D9. 2026-12-19 (M0): loading a state leaves the save file alone

- **Question:** the old app's state load overwrote the `.sav` file at once with the save
  held in the state.
- **Chose:** `retro_unserialize` does not touch the file; the game sees the state's save in
  memory and the file gets it when the game next saves. This is the safer side (a state
  load can never destroy a newer save file by itself) and is what mGBA's libretro port
  does.
- **Undo:** flush the save after `retro_unserialize` in `core/emu/emu.c`.

## D10. 2026-12-19 (M0): smaller choices

- The ROM is mapped from its path (`need_fullpath` true); a frontend passing only bytes is
  refused. Keeps resident memory down.
- New test variable `GEN3_SAVES` names the save and state fixtures
  (`D:\projects\gba-duo-research\saves`). Fixtures are always copied before use.
- The research `.ss` files were written by the research harness (`SAVESTATE_SAVEDATA`
  only), not by the old app. All 25 FireRed and Emerald files load. No state written by the
  old app itself has been tried yet; that needs a file from the device and is on the M4
  list.
- **Spec 6.1 does not hold exactly:** the Android `.so` also needs `libdl` (mGBA), and the
  Windows DLL imports four system DLLs through mGBA.
- **Spec 6.5 does not hold exactly:** `core/` code allocates nothing after
  `retro_load_game`, but mGBA allocates in serialize / unserialize, and copies FireRed's
  ROM into a 32 MB private block when the game writes the AGBPrint register at boot
  (peak 55 MB, still under the 64 MB target). Avoiding it needs a patch to `engine/mgba`,
  which the rules forbid. Recommend revisiting after the ship gate for the 1 GB device.

## D11. 2026-12-19 (M1): widened battle picture on a top canvas narrower than 284

- **Question:** the Kotlin `Gen3Frontend.widenFor` does not widen at all when the top
  canvas is under 284 game pixels wide. Spec 6.6 and the rg-sp handoff say the widened
  picture is capped to the top canvas ("up to 256x160").
- **Options:** (a) translate `widenFor` as it is (no widening on a 256-wide panel);
  (b) follow the spec: always widen, show the middle columns that fit.
- **Chose:** (b) in `core/emu` (the output shows the middle `top_w` columns of the 284-wide
  picture). The Retroid's top canvas is 284 wide, so nothing changes there and no Kotlin
  reference picture is affected; it only matters for the RG DS Plus after the ship gate.
  M3-F translates `widenFor` with the width test following the spec, and marks the line.
- **Undo:** restore the Kotlin width test in the translated `widenFor`.

## D12. 2026-12-19 (M1): order of steps inside `retro_run`

- **Question:** spec 6.5 draws "read memory, steady the request" between running the frame
  and composing the top. The old loop applies the request, runs and composes, then steps
  the controller (so `keepTop` copies the composed picture of the same frame).
- **Chose:** the old loop's order when M3-F wires the frontend in, because the translation
  rule is "same order of operations" and the Kotlin tests encode it. Spec 6.5 is read as a
  sketch of what happens, not of the exact slot.
- **Undo:** move two calls in `retro_run`.

## D13. 2026-12-19 (M1): top frames of 240x112

- **Question:** the handoff's rule 2 lists top frames of 240x160 and "up to 256x160". The
  old code also shows a 240x112 top while a split is not widened (the Ruby / Sapphire band,
  or `DUO_BATTLE_WIDE=0`), and the core does the same.
- **Chose:** keep the old behaviour (moved, not improved). The frontend centres whatever
  size arrives, which rule 2 already asks for.
- **For the user:** tell rg-sp that a 240x112 top frame can arrive, or ask for the core to
  pad it to 240x160 before milestone 6.
- **Undo:** pad in `core/libretro/libretro.c` where the top frame goes out.

## D14. 2026-12-19 (M1): test-only entry in the desktop builds

- **Question:** until the Gen III frontend exists (M3-F) nothing inside the core asks for a
  split, mirror or hold, so those paths could not be tested.
- **Chose:** a compile definition `DUO_TEST_DRIVER` (1 in `desktop` and `desktop-two`, 0 in
  `android`, checked at compile time) that exports `retro_duo_test`, used by
  `duo-run --ops`. The android `.so` does not contain it (27 exports, all `retro_*`).
  Revisit at M3-F: delete it if the frontend-driven tests cover the same paths.
- **Undo:** delete the `#if DUO_TEST_DRIVER` blocks and the `--ops` tests.

## D15. 2026-12-19 (M1): smaller choices

- Pixels stay in mGBA's order inside `core/emu` (so `battle_top.c` is byte-identical to the
  old app's file, and a test keeps it so); each pixel is swapped to XRGB8888 once on the
  way out. The X byte of the top picture is not uniform (mGBA's layer marks), as in the old
  app; frontends must not read it as alpha.
- A `RUNTIME` build accepts a bottom canvas up to 512x384 (static buffer, about 786 KB),
  so spec 6.7's "buffers under 1 MB" is about 1.4 MB there. `FIXED` builds are smaller.
- "No bottom screen" is any of: sizes never pushed, bottom 0x0, or no bottom callback.
- Old behaviour that looks wrong and was kept: `setSplit` with a new y while a widened
  split is on keeps the widened scene but cuts the band at the new y; `setSplit` changes
  the picture's size at once and its pixels at the next compose. The Kotlin controller's
  call order avoids both.
- Not yet tested: `retro_duo_set_screens` changing sizes after a game is loaded (the APK
  does this when the second display comes and goes; M4 tests it), `retro_reset` with a
  split on.

## D16. 2026-12-19: the oracle tag

- **Question:** spec 7.1 says the Kotlin `gen3/` is frozen at a tag.
- **Chose:** local tag `duoboy-oracle` at `b5686b6` (the `gen3-bottom-base` head the
  `duoboy` branch started from). Not pushed.
- **Undo:** `git tag -d duoboy-oracle`.

## D17. 2026-12-19 (M2a): where the reference pictures live and what they are

- **Chose:** `D:\projects\gba-duo-research\duoboy-ref\` (`GEN3_REFERENCE`), outside the
  repository, beside the captures. 866 files, 44 MB: 819 pictures as raw 32-bit ARGB
  (`.pix`, lossless, alpha kept) and 47 text files (popup layer positions, generated test
  inputs), plus a manifest with a CRC per file. Two Kotlin runs give the same bytes.
- The Kotlin tests write only when `GEN3_REFERENCE` is set. Without it they run as before:
  130 tests (the 100 of the old filter, 27 in the three classes the old filter missed, 3
  new fade pixel tests), 0 failures, 1 skipped. No assertion was changed (checked in the
  diff); `app/src/main` is untouched.
- **Undo:** delete the folder; revert `dc2a425` to take the writing out of the tests.

## D18. 2026-12-19 (M2a): the two fades

- **Found:** the old app fades two ways, with different pixels for the same level.
  1. The Bag: `MenuFade.apply`, plain code, the game's own palette blend on 5-bit
     channels. It has a pixel reference now (71 pictures).
  2. The battle picture, the party menu and the black screen: `MenuFade.paint`, an Android
     `canvas.drawColor` of black or white with alpha `level * 255 / 16` over the finished
     picture (SRC_OVER on a hardware canvas). No JVM test can produce these pixels, so
     there is no pixel reference; the 34 overlay colours are in the reference as text.
- **Options for the C side of 2:** (a) the same overlay, blended in `core/gfx` per channel
  as `(dst * (255 - a) + src * a + 127) / 255`; (b) switch those screens to the game's
  palette blend (`apply`).
- **Chose:** (a). It keeps what the old app shows (to within the GPU's rounding of one
  step per channel, which cannot be checked off the device), and (b) would be a change of
  behaviour, which the translation rule forbids. The C test for it checks the formula and
  the overlay colours, and is the "pixel test on both sides" of spec 8.1 as far as the
  Kotlin side allows.
- **Undo:** one function in `core/gfx`.

## D19. 2026-12-19 (M2): names and places of the translated files

- **Question:** the spec says "same files, same names" but `core/` so far uses lower-case
  file names, and the spec's layout has no folder for the Kotlin packages `frontend` and
  `screens`.
- **Chose:** a translated file keeps its Kotlin file's name (`Gen3Game.kt` becomes
  `Gen3Game.c` and `Gen3Game.h`), so the pair can be found and read side by side. Kotlin
  package to folder: `gen3` and its sub-packages to `core/gen3/` (sub-folders kept),
  `frontend` to `core/gen3/` as well, `emu/SplitGate` to `core/emu/`, `screens` to
  `core/gfx/`. No new top-level folders beyond the spec's.
- **Undo:** `git mv`.

## D20. 2026-12-19 (M2a): things in the oracle that the spec drops

- `TopScreenControllerTest`'s expected call logs contain `size(...)` and
  `aspect(ORIGINAL)` calls, and `ScreenProfileTest` uses `emu/ScreenFit`; the spec drops
  the aspect setting and does not list `ScreenFit`.
- **Chose:** translate them as they are for now (the controller keeps making the calls, so
  the 60,356 generated sequences match; the core's own implementation of a dropped call
  does nothing). Deleting them waits for parity, as spec 2 says ("old code is deleted when
  its replacement reaches parity").
- No Kotlin test builds a picture for the Ruby / Sapphire band, `Gen3Bottom`,
  `PartyScreen.draw` or `BagPanel.update`, so most of step F has no pixel oracle. Step F is
  checked through `duo-run` pictures of the running game and by eye on the device instead.
  This is the weakest part of the "every picture matches" gate and is said so in the final
  report.

## D21. 2026-12-19 (M2b): step A choices

- Conventions for the translation are in `core/gen3/README.md` (names, null, lists,
  memory); steps B to F follow them.
- Pieces pulled forward so step A compiles and its tests run: `BattleWindows` from
  `Gen3BattleLayout`, `TopRequest` from `Frontend`, `TopRequests` from `Gen3Frontend`, the
  `viewport` function of `emu/ScreenFit`, and part of `emu/AspectRatio`. The last two are
  dropped features kept only so the oracle's tests match (D20).
- `NativeTopScreenCore` (the controller's link to the real `emu_*` calls) waits for
  step F.
- `Gen3Assets`, `Lz77` and the font have no committed test until step B's pictures. The
  sub-agent compared them byte for byte with the Kotlin on all three ROMs through a
  throwaway test (about 12,000 compressed blocks, every loaded field, every glyph), which
  I did not repeat.
- Kotlin oddities kept as they are: `theBagFromABattleAndBack` has an assertion that can
  never fail; `Gen3Text` reads one byte past a control code at the end of a string.

## D22. 2026-12-19 (M3-B): step B choices

- All 197 battle pictures (assets 17, battle screen 168, level-up 12) equal the Kotlin's;
  82 translated tests pass. Step A's assets, LZ77 and font needed no fix and now have a
  committed proof.
- Not covered by any oracle or test, translated with the rest of their files:
  `BattleScreen.composeLive` (the Ruby / Sapphire band), `Gen3Battle.isBattleScene`,
  `inMenuTransition`, `mirrorPadding`. They are first exercised when step F runs the game.
- Where the Kotlin would throw on data no game gives (an index outside an array), the C
  reads 0 or skips the pixel and says so at the place. The alternative, aborting, is worse
  inside an emulator's frame.
- The Kotlin's battle painters have no cache: a redraw costs the same whether or not the
  state changed (about 0.3 ms on this PC for a full redraw). "Redraw only when changed" is
  the caller's comparison, which step F wires in (`Gen3Bottom` already does this in
  Kotlin).
- Kotlin oddity kept: `Gen3Text`'s control-code table lacks entries for 0x0B and 0x10 that
  `BattleBandBuilder.CONTROL_ARGS` has.

## D23. 2026-12-19 (M3-C): step C choices

- 445 of the 463 popup reference files equal the Kotlin's; the other 18
  (`theBagUnderAPopupIsTheGames`) and one value test need the Bag and are finished by
  step D.
- Fixed bounds replace the Kotlin's growing lists (no allocation per frame): a window
  larger than 32x32 tiles, more than 4,224 layers, or a message of more than 1,040 words
  is left out. No game data reaches any of them (the largest capture used 8% of the layer
  pool).
- The popups' scratch memory is allocated once per loaded game, about 4 MB (the sprite
  pixel scratch alone is 2 MB). It counts against the 64 MB target and is measured with
  the whole frontend in step F.
- Kotlin oddities kept: a panel fill with colour index 0 is opaque; a popup cut to its
  slot loses its "under" mark; a window's tile can be read from beyond where a GBA
  background can reach.

## D24. 2026-12-19 (M3-D onward): the Android drawing calls in `BagPanel`, `PartyScreen`, `Gen3Bottom`

- **Question:** seven Kotlin files draw with Android (`Canvas`, `Bitmap`): the final scaled
  copy to the screen, solid fills, and the fade overlay. The core has no Android and never
  scales (handoff rule 5).
- **Chose:** each Android drawing call becomes a plain function in `core/gfx` working in
  game pixels on the bottom canvas: a solid fill, an unscaled copy at an offset, the fade
  overlay (D18). The scale to screen pixels is the frontend's (the APK's GLES blit). The
  logic around the calls (what is shown when) is translated as it is.
- No Kotlin test draws through these calls, so they are checked when step F runs the game.
- **Undo:** the functions are small and in one folder.

## D25. 2026-12-20 (M3-D): step D choices

- The step's sub-agent was stopped once by the account's 5-hour usage limit and resumed
  with its files intact; no work was redone or lost.
- All 168 newly compared files equal the Kotlin's (Bag 79, popups over the Bag 18, the
  Bag's fade 71). 811 of 866 reference files are now matched; the rest are the party's 54
  and one fade text for step F.
- `theBottomScreenMockups` always runs in C (in Kotlin it runs only with a mockup folder):
  it is the only test for 43 of the Bag's pictures.
- `BagArt` decodes every item icon when the game loads, where the Kotlin decodes each on
  first use, so nothing is allocated after load. The Bag's own memory is about 2.7 MB per
  loaded game.
- `BagPanel` loads its art at once on the calling thread, where the Kotlin used a
  background thread. Loading takes 1.5 ms on this PC. Revisit only if the handheld shows a
  hitch when a game starts.
- No oracle and no committed test for `BagPanel.update`, `drawTo`, `prepare`, `take`,
  `reset` (only `greyCursor` is tested), nor for `core/gfx/Canvas` against Android. Step F
  exercises them in the running game.
- A changed Bag frame costs about 0.3 ms on this PC (`BagScreen` build); an unchanged one
  under 1 microsecond. On the handheld a changed frame may pass the spec's 1 ms average
  target for that frame; the target is an average and is measured in M4.

## D26. 2026-12-20 (M3-E): step E choices

- All 866 reference files (819 pictures, 47 texts) are now compared and equal;
  `core/tests/gen3/coverage.txt` is the single line `*`, so a reference file no test
  compares fails the suite from here on. 139 translated tests pass on both presets.
- `MenuFade` came in whole (the party screen needs its level readers), with the overlay
  blended by the formula of D18 in `Canvas_drawColorOver`.
- Pokémon icons are not cached: an icon's tiles are unpacked in the ROM, so the C points
  at them each call (0 bytes, same pixels), where the Kotlin kept a map.
- `PartyScreen` has no Kotlin oracle. A C-only test (`PartyScreenTest`) checks when it
  paints and that its canvas equals the reference pictures for the menu, the idle party
  and the placeholder, on FireRed only. Never run by any test: popups over the party
  menu, the fill and mirror branches, a new session's reset, Emerald and LeafGreen through
  `PartyScreen`. Step F runs them in the game.
- One fault the reference cannot catch: FireRed's `numberPad` glyph (0x00) can be changed
  without any picture changing, because no capture shows a padded number there. It was
  read against the Kotlin by eye only.
- Memory the Gen III frontend reserves per loaded game so far, by the sub-agents' counts:
  popups scratch about 3.7 MB (one per panel that hosts popups), the Bag about 2.7 MB, the
  party about 5.9 MB including its popups. Measured as a whole in step F against the
  64 MB target.

## D27. 2026-12-20 (M3-F): mirrored full-screen menus on a bottom canvas narrower than the game

- **Question:** menus the frontend does not rebuild (the summary screen, the Pokédex) are
  mirrored whole to the bottom screen. The game's frame is 240 wide; the Retroid's bottom
  canvas is 213 game pixels wide at 6x. The old app scaled the mirrored frame to the
  screen's width (5.33x). The core never scales (handoff rule 5), and the bottom frame is
  "always exactly the bottom canvas" (rule 3), so the first translation cropped about 13
  columns off each side.
- **Options:** (a) keep the crop; (b) shrink 240 to 213 game pixels in the core (drops one
  column in nine, breaks glyphs); (c) a 240-wide bottom canvas (changes every other
  screen's size); (d) in a two-frame build, while a mirror is shown on a canvas smaller
  than 240x160, the core sends the mirrored picture whole as a 240x160 bottom frame and
  the frontend scales it to fit, as the old app did.
- **Chose:** (d). It is the only option that shows what the old app showed. It extends the
  contract only where the canvas is smaller than the game's frame, which is the Retroid;
  the RG DS Plus canvas (256x192) holds the frame whole, so rule 3 stands unchanged for
  rg-sp. The stacked desktop build keeps the crop (its frame cannot change size; it is a
  test output).
- **For the user:** this is one of the three decisions I am least sure of. If you prefer
  the bottom frame never to change size, option (c) or a scale inside the APK from a
  canvas-sized frame are the alternatives.
- **Undo:** remove the size switch in `core/libretro` (the mirror is cropped again) and
  the APK's fit-to-screen path for a 240x160 frame.

## D28. 2026-12-20 (M3-F): step F choices

- The frontend runs inside `retro_run` in the old loop's order (D12). The bottom picture
  now comes from the same frame as the top; the old app's bottom lagged a frame or more.
- The test-only entry `DUO_TEST_DRIVER` (D14) is deleted: tests that walk the real game
  through its screens cover the split, widened top, mirror, hold, keep-top, no bottom
  screen, `NULL` frames, stacked against two-frame, and a state round-trip with a split on.
- Two deliberate departures from the Kotlin, both about a bottom screen that goes away or
  stands still: the split ends at once when the bottom screen goes away (the Kotlin kept
  cutting rows for 3 more loops to a screen that was not there); and a bottom frame goes
  out only when a pixel changed, so a static screen gives `NULL` frames (the Kotlin redrew
  a mirrored menu on every snapshot).
- The Gen III art is loaded when the game loads even if there is no bottom screen yet,
  because nothing may be allocated later and the second display can appear at any time.
  Cost: about 13.5 MB for FireRed, LeafGreen and Emerald, 4.8 MB for Ruby and Sapphire,
  nothing for other games.
- mGBA unmaps its own view of the ROM when FireRed writes the AGBPrint register at boot,
  so `core/emu` maps the ROM file a second time, read-only, for the frontend's pointers.
- Measured on this PC: no allocation by `core/` code after `retro_load_game` returns
  (0 calls over runs that visit every screen); bottom painting averages 0.005 to 0.07 ms a
  frame, longest 0.58 ms; FireRed from power-on 44.8 MB resident, 59.6 MB peak (target:
  under 64 MB; the margin is 4.4 MB, and 32 MB of the peak is mGBA's copy of the ROM, see
  D10).
- No pixel oracle exists for the shell. Its evidence: 14 bottom canvases of running games
  equal, pixel for pixel, to what the verified painters give for a dump of the same
  frame's memory; old-app device screenshots reduced 6 to 1 (placeholders equal exactly;
  party and Bag shots differ only in animated icons or in popup positions that later
  Kotlin commits moved; battle and level-up shots show an older design and are not
  comparable); and 68 pictures under `D:\projects\gba-duo-research\shots-duoboy\m3f\`,
  five of which I looked at myself.
- Not verified at all: LeafGreen in the running core (its tables are exercised only by the
  reference tests, and no LeafGreen save may be touched); the Ruby / Sapphire band's
  layout against anything.

## D29. 2026-12-20 (M3-F): what D27 changes on screen

- Built as decided: on the Retroid's 213x160 canvas a mirrored menu's bottom frame is the
  game's whole 240x160 frame (tests compare it pixel for pixel with the game's frame); on
  a 256x192 canvas nothing changes; a `FIXED` two-frame target with a canvas under 240x160
  is refused at compile time, so rg-sp's "always exactly the canvas" rule cannot break
  silently.
- **One visible difference from the old app:** the old app filled the area around the
  scaled mirror (53 screen rows above, 54 below on the Retroid) with the menu's own
  padding colour, which faded with the game. That area is now outside the frame, so the
  APK draws it black. `duo.h` has no way to pass a colour.
  **Undo / improve:** add a border colour to the two-screen contract (the handoff's open
  question 2 already raises it) and have the APK fill with it.
- The old app's mirror path also fires for single frames while a rebuilt menu sets up
  (for example one frame while the party menu opens), so the APK sees short runs of
  240x160 frames between canvas-sized ones. Kotlin behaviour, kept.
- How the old app placed the mirror, for the APK: scale `min(width / 240, height / 160)`
  as a fraction (5.333 on the Retroid), size rounded (1280x853), centred with integer
  division (y = 53), no filtering.

## D30. 2026-12-20 (M4): the APK's choices

- The M4 sub-agent was stopped once by the account's 5-hour usage limit while holding the
  device lock; nobody else used the device meanwhile and it resumed with the same lock.
- **Layout:** `android/` is a Gradle project of its own (Gradle 8.10.2, AGP 8.7.3, both
  already cached; nothing downloaded), so deleting `app/` at the ship gate leaves it
  standing. 890 lines of Java, 1,404 of C, a 1.3 MB debug APK.
- **Reading a ROM by path** needs Android's "All files access"
  (`MANAGE_EXTERNAL_STORAGE`). A content link, which is what the GammaOS shell sends,
  needs no permission: it is used as the file it stands for when readable, else copied
  into the app's cache. Not a `/proc/self/fd/N` path, because the core names the save
  after the ROM's file name and opens the path twice.
  **For the user:** on an install without `adb`, opening the app on its own may ask for
  "All files access" once; a launch from the shell should not. Neither was tried by hand.
- **Colour correction on, both screens** (spec 9 and decision 14). The old app's default
  was off, and it never corrected the bottom screen, so colours differ from what the old
  app showed by default. **Undo:** one constant in `android/app/src/main/c/video.c`.
- **Menu and buttons as the old app:** Back opens the menu; hold R2 fast-forwards at the
  menu's speed (2x, 3x, 4x). One save state per game (the old app had nine slots).
- **Fast-forward at N times runs N frames per frame time.** The sub-agent reads the old
  loop as doing something else that looked wrong; the simple meaning was built.
- **Debug-build test extras** (`state`, `keys`, `frames`, `ff`, `cc`), absent from the
  release build, let a device run repeat a desktop `duo-run` run frame for frame. With
  the colour correction off, 28 screenshots (7 screens, 2 games, 2 displays) equal the
  desktop core's pictures in every pixel.
- **Fixed:** ROM folder `/storage/emulated/0/ROMs/gba`; minSdk 30, targetSdk 35; the
  release build is signed with the debug key (no release key exists).
- **Audio:** about 100 ms of game sound is dropped at each start and resume so the stream
  begins at its 50 ms target instead of 135 ms.
- **Not done:** no JVM test for the launch-intent reader (adding JUnit to the new project
  means a download onto a nearly full drive C:; the three launch forms were tested on the
  device instead).

## D31. 2026-12-20 (M4): smoothing the top screen as the old app did

- **Question:** the top scale is 6.75x. Nearest-neighbour gives columns and rows of 6 or 7
  screen pixels (seen in my own screenshot), and scrolling will shimmer. The old app drew
  the frame to a whole-number prescale and scaled that down with linear filtering. The
  spec says only "a small GLES2 blit at its own scale".
- **Options:** (a) leave nearest-neighbour; (b) the old app's prescale and linear filter
  on the top screen.
- **Chose:** (b), sent back to the M4 sub-agent. "Same experience as today" is a spec
  priority and this is what today's app shows. The bottom screen (6x, whole) and the
  mirrored menu (the old app drew it unfiltered) stay nearest-neighbour.
- **Undo:** one switch in `android/app/src/main/c/video.c`.

## D32. 2026-12-20 (M4 and M5): what the orchestrator measured on the Retroid

Debug APK built from clean by me, installed under the device lock, FireRed and Emerald
started from research states. Before the D31 change:

| Run | Frames a second (mean, min to max) | `retro_run` avg, longest | Late | Underruns |
|---|---|---|---|---|
| FireRed overworld, 60 s | 59.727, 59.45 to 60.02 | 5.83 ms, 9.06 ms | 0 | 0 |
| Emerald overworld, 60 s | 59.728, 59.48 to 59.85 | 3.81 ms, 7.71 ms | 0 | 0 |
| Emerald battle, 30 s | 59.726, 59.58 to 59.89 | 3.97 ms, 11.52 ms | 0 | 0 |
| FireRed fast-forward 2x, 15 s | 119.45 (2.00x) | 2.92 ms, 3.69 ms | 0 | 0 |
| FireRed battle fast-forward 4x, 15 s | 238.92 (4.00x) | 3.32 ms, 4.47 ms | 0 | 1 |
| Emerald fast-forward 2x, 15 s | 119.41 (2.00x) | 3.32 ms, 7.31 ms | 0 | 0 |

- No frame pushed `retro_run` past 16.7 ms (spec 6.4). The sub-agent measured the core's
  bottom painting at 0.019 ms average, 1.09 ms longest in one Emerald session.
- Memory of the app: total PSS 109 to 111 MB, of which about 58 MB is the two screens'
  window buffers (graphics) and 16 MB the mapped ROM; native heap about 10 MB. The spec's
  64 MB target (6.7) is for the core's resident memory on the 1 GB Linux handheld, where
  there are no Android window buffers; on the desktop the core measures 45 MB resident,
  60 MB peak for FireRed.
- `retro_run` is slower at normal speed than under fast-forward (5.8 ms against 2.9 ms):
  the CPU clocks down when the load is light. It is not a limit.

## D33. 2026-12-20 (M4): the top screen's smoothing, as built (corrects D31's wording)

- The old app did **not** use linear filtering. At a scale that is not a whole number it
  drew the frame unfiltered at the scale rounded up (7x for 6.75x), then made each screen
  pixel the average of exactly the area it covers; its own comment says linear filtering
  was rejected because edges wiggle when the picture moves. The colour correction came
  before the averaging.
- **Built:** the same result on the top screen (within 0.63 of 255 a channel of the old
  two-pass method computed from the desktop core's picture; every screen pixel that lies
  inside one game pixel is exact). Skipped at whole-number scales, as in the old app. The
  bottom screen and the mirrored menu stay unfiltered, as in the old app.
- `ScreenFit.prescale` and `isWholeNumber` were translated into `core/gfx/ScreenFit.c`
  with the Kotlin's `ScreenFitTest` (11 tests).
- The colour correction is computed at higher precision than the old app's shader asked
  for, so "within 1.5 of 255" is against the formula, not against the old app's screen.
- **Undo:** debug extra `--ei smooth 0` shows the unsmoothed picture; removing the pass is
  one switch in `android/app/src/main/c/video.c`.

## D34. 2026-12-20 (M5, the measurable part): final numbers on the Retroid

Final debug APK (commit `68f8a27`), built from clean and installed by the orchestrator
under the device lock, smoothing on, colour correction on:

| Run | Frames a second (mean, min to max) | `retro_run` avg, longest | Late | Underruns |
|---|---|---|---|---|
| FireRed overworld, 60 s | 59.727, 59.46 to 59.99 | 5.84 ms, 9.64 ms | 0 | 0 |
| FireRed battle, 30 s | 59.717, 59.45 to 59.96 | 6.59 ms, 13.07 ms | 0 | 0 |
| Emerald overworld, 60 s | 59.728, 59.47 to 59.86 | 3.82 ms, 8.33 ms | 0 | 0 |
| FireRed fast-forward 2x, 15 s | 119.46 (2.00x) | 2.92 ms, 3.57 ms | 0 | 0 |
| Emerald battle fast-forward 2x, 15 s | 119.43 (2.00x) | 2.72 ms, 6.01 ms | 0 | 0 |

- Ship gate item 2 (full speed at 59.7 frames a second, fast-forward at least 2x): met in
  these runs for both games. The sub-agent measured a fast-forward ceiling near 6x for
  FireRed and 9.5x for Emerald.
- App memory: total PSS 110 to 111 MB (about 58 MB window buffers, 16 MB mapped ROM,
  10 MB native heap).
- Both screens looked at by the orchestrator in screenshots: FireRed battle (widened top,
  command menu below), Emerald battle, Emerald overworld (idle party below).
- These are scripted runs from save states with injected keys. They are not the hands-on
  checklist (ship gate item 3), which is the user's.

## Read these three first

The decisions I am least sure of, most doubtful first:

1. **D27 / D29, mirrored menus.** On the Retroid a mirrored full-screen menu (summary
   screen, Pokédex) leaves the core as a 240x160 bottom frame that the APK scales to fit.
   This bends the two-screen contract's "the bottom frame is always the canvas" for
   canvases smaller than the game's frame, and the area around the menu is now black where
   the old app used the menu's own colour.
2. **D7, where the in-game save lives.** The core writes `<ROM name>.sav` in the save
   directory itself and gives standard libretro frontends nothing through
   `retro_get_memory_data`. That follows the spec's wording, but rg-sp's launcher will not
   save for this core until one side changes.
3. **D18, the fade of the battle, party and black screens.** The old app's Android overlay
   is reproduced by a formula that no test could compare with a real device's pixels. Any
   error is at most one step a channel during a fade, but it is the one place where "equal
   to the old app" rests on reasoning alone.

Close behind: D30 (colour correction on by default changes the look from the old app's
default; "All files access" on an install without `adb` was never tried by hand) and D10
(FireRed's 60 MB peak leaves 4 MB under the core's 64 MB target because of mGBA's copy of
the ROM).

## D35. 2026-12-20: the user's answers on the three decisions to read first

The user tried duoboy on the Retroid on 2026-12-20, reported that everything looked good,
and answered the three decisions:

1. **D27 / D29, mirrored menus:** fine as built for now. Follow-up logged as
   `issues/2026-12-20-rebuild-mirrored-menus-as-bottom-screens.md`: rebuild every mirrored
   menu as a proper bottom screen with our own screen logic, then delete the mirror path.
2. **D7, in-game saves:** fine as built for now. Follow-up logged as
   `issues/2026-12-20-proper-libretro-api-support.md`: standard libretro behaviour (saves
   through `RETRO_MEMORY_SAVE_RAM`, loading from bytes, cheats, memory maps, geometry).
3. **D18, the fade by formula:** fine as built. No issue.

The two issue files are in the main checkout's `issues/` folder
(`D:\Projects\gba-duo\issues\`), which is where the project's open items live; that
folder is not tracked by git.

## D36. 2026-12-20: the ship gate, the LeafGreen save, and deleting the old app

All three at the user's request, after they played duoboy on the Retroid and reported
picture, sound and buttons good.

- **The LeafGreen save moved to duoboy.** Read from the old app with `run-as` (the old
  app was not running; nothing of it was changed, checksums the same before and after):
  `game.sav` (131,072 bytes) and the old app's own save state `slot1.ss` (528,448 bytes),
  both dated 2026-12-19 01:32. A copy of both is on the PC in
  `D:\projects\gba-duo-research\backup-leafgreen-1220-1221\`. In duoboy's storage
  (`com.xisrith.duoboy.dev`) they are
  `files/saves/Pokemon - LeafGreen Version (USA, Europe) (Rev 1).sav` and
  `files/states/Pokemon - LeafGreen Version (USA, Europe) (Rev 1).ss`, with the same
  checksums.
- **Checked on the PC with copies, in `duo-run`:** the title menu shows CONTINUE with the
  player's name, 2:44 played, 1 badge; the old app's state loads and shows the overworld
  on the top and the party of three on the bottom. This is the first time LeafGreen ran in
  the new core, and the first state written by the old app itself (earlier fixtures came
  from the research harness).
- **Not checked on the device's screens:** the device was booted into GammaOS Nano, where
  the shell stays drawn over an app started by `adb`, so no screenshot could be taken.
  LeafGreen did run there for 1,150 frames from the copied save without changing it.
- **The old app's copy is still on the device,** untouched, in `com.khumam.gbaduo.dev`.
  Both old packages are still installed; uninstalling them is the user's.
- **Only the debug package holds the save.** The release package (`com.xisrith.duoboy`)
  is a different app with its own storage; moving to it later means copying the save
  again. `adb uninstall` or `pm clear` of the debug package would delete it.
- **Deleted from the repository:** `app/` (the Kotlin app and its tests), the engines only
  it used (`engine/glslang`, `engine/spirv-cross`, `engine/rcheevos`) and the root Gradle
  build. Its last commit is `0afa124`; the reference pictures the Kotlin tests wrote stay
  in `D:\projects\gba-duo-research\duoboy-ref\` and `core/tests/README.md` says how to
  write them again from that commit. The test that compared `core/emu/battle_top.c` with
  the old app's file went with it.
- **Left in place:** pieces kept only because the translated tests use them (the
  `viewport` function of `core/gfx/ScreenFit`, `core/gfx/AspectRatio.h`, and the
  controller's `size` and `aspect` calls, D20). Removing them means editing translated
  tests and one generated reference file, which is a change to the oracle's record, so it
  was not done as part of deleting the old app.
- **Undo:** `git revert` the deletion commit, or check out `0afa124`.

## D37. 2026-12-20: history rewritten once, before the first push

- **Question:** the user asked for a pull request, which publishes the branch to a public
  repository. Two lines of this log, from its first two commits, held a local Windows
  user folder name.
- **Chose:** before anything was pushed, rewrite the branch's 59 unpublished commits so
  that those two lines never contain it (only this file changed, in every commit; the
  final tree is identical). Commit hashes changed, so the hashes quoted in this log and
  the READMEs were updated to the new ones in the same sitting. Hashes quoted in earlier
  chat reports are the old ones.
- **Kept locally, never pushed:** branch `duoboy-before-scrub` with the old history.
- **Undo:** `git branch -f duoboy duoboy-before-scrub` (before the pull request is
  merged).

## D38. 2026-12-22: Ruby and Sapphire brought to Emerald's parity

The last feature issue (`issues/2026-12-20-ruby-sapphire-parity-with-emerald.md`), for
Ruby and Sapphire USA Rev 2 (`AXVE` / `AXPE` revision 2). The address maps are in
`D:\projects\gba-duo-research\pret\rs-battle-ui.md` and `rs-party-menus.md` (pokeruby's
`symbols` branch, every address read back from both ROMs).

- **Same builders, R/S art converted at load.** The battle UI keeps one builder for all
  five releases; what Ruby and Sapphire store differently is converted when the assets
  load (`Gen3UiAddresses`: a raw text box map, windows given as fixed tables since R/S
  print through one window at places set in code, the 4bpp battle font made 2bpp, the
  19-column slot box made 18, whole-bank box palettes, no PP colours, SaveBlock2 at a
  fixed address, the battle window's `textIndex` as the text's progress, the level-up
  window's states 1 / 2 and fixed addresses in `Gen3LevelUpFixed`). FireRed, LeafGreen
  and Emerald's pictures are unchanged (walk CRCs equal before and after).
- **The idle party is R/S's own design.** Their party menu is the older Hoenn one (BG3 box
  maps by palette bank, BG0 tiles for Lv / gender / status / HP bar, sprite text in
  font 4), so it has its own builder, `gen3/party/PartyScreenRs.c`, not a translation.
  On 213 columns the right boxes lose 27 columns of their plain middle and the HP bar is
  21 pixels; the placeholder is the background alone (R/S have no ball sprite).
- **Their reference pictures are the C code's.** The Kotlin oracle had no R/S. The
  pictures under `RubySapphireRomTest/` were recorded by the runner's new
  `GEN3_REFERENCE_RECORD` mode after they were looked at; they guard against change,
  they do not prove a match with a Kotlin picture. Captures `rs_*.snap` and the
  `levelup_ready.ss` fixtures were added to the research folders (new files only).
- **The live band is deleted.** `BattleScreen_composeLive`, `Gen3BattleLayout_live` and
  `Gen3Bottom`'s `renderLive` had no user left.
- **Known differences from Emerald:** the native party menu on the top is edge-extended,
  and R/S's first slot box starts at x 0, so its colour fills the left margin there; the
  overworld-to-battle transition and in-game menus are edge-extended on the top (one
  240x160 frame at each hand-over), as Emerald's are on `main`.
- **Undo:** revert the R/S commits on the branch; the research files added are separate
  (`rs_*.snap`, `ruby/levelup_ready.ss`, `sapphire/levelup_ready.ss`, the
  `RubySapphireRomTest/` pictures and their manifest lines).
