# core/gen3 and core/gfx: the Gen III frontend, translated

The old app's Kotlin (`app/src/main/java/com/khumam/gbaduo/`), translated to C11 file by file
([rewrite-spec.md](../../docs/rewrite-spec.md) 7). The Kotlin is the oracle: its tests, translated in
`core/tests/gen3/` ([tests/README.md](../tests/README.md)), must pass on the C, pictures equal to all 32 bits.

## Where a file goes

| Kotlin package | C folder |
|---|---|
| `gen3` (and its sub-packages, kept as sub-folders), `frontend` | `core/gen3/` |
| `emu` (`SplitGate`) | `core/emu/`, no mGBA header in it |
| `screens`, and `emu/ScreenFit`, `emu/AspectRatio` | `core/gfx/` |

`Foo.kt` becomes `Foo.c` and `Foo.h`. Each starts with a comment naming its Kotlin source. Each `.c` goes in
`DUO_GEN3_SOURCES` (`core/CMakeLists.txt`); the library `duo_gen3` has `gen3`, `gfx` and `emu` on its include path.

## Conventions (every step follows them)

**Order and comments.** Declarations in the Kotlin's order, the Kotlin's comments kept. Types, fields and
constants, with their KDoc, are in the `.h`; functions are declared there with their KDoc and defined in the `.c` in
the same order; the comments inside a body (`//`) stay in the body. Where C needs another order (a macro before its
use, an interface before the struct that holds it) a comment says so.

**Names.** A class's function is `Class_function` (`Gen3Game_detect`); a nested class `Outer_Inner`
(`Gen3Frontend_TopRequests`); a companion `const val` is `#define Class_NAME`, a companion `val` an
`extern const struct ... Class_NAME` (`BattleTop_FRLG`); an enum entry `Enum_ENTRY`, its name `Enum_name(e)`.
Fields keep their names. Private companion helpers that build constant tables (`frlg`, `rs`, `of`) are macros
of the same name in the `.c`, so the tables stay constant data.

**Classes.** A class is a struct; its constructor is `Class_init(struct Class*, ...)`, which sets the Kotlin's
initial values (zero is not always them: `MenuMirror.popupGone` starts at 3). A data class that a caller compares
gets `Class_equals(a, b)`, every field (`BattleTop_equals` also takes `NULL` for null). An interface is a struct
of function pointers, each called with `self` (`TopScreenCore`).

**Types.** `Int` is `int32_t`, `Long` `int64_t`, `Float` `float` (never `double` where the Kotlin has `Float`),
`Boolean` `bool`. Wrap-around and shifts as Kotlin has them, with no C undefined behaviour: shift as unsigned
(`SplitGate_pack`), count streaks with `kt_inc`. `kotlin.h` has the calls C has no operator for: `kt_round_float`
(`roundToInt`, `Math.round`), `kt_float_to_int`, `kt_min_float` (`minOf` of floats), `kt_coerce_in`,
`kt_contains_i32` / `_i64` (`in` on a list or set). A Kotlin `String` is UTF-8 in a caller's buffer with a size
macro (`Gen3Text_DECODE_BYTES`, `ScreenProfile_DESCRIBE_MAX`).

**Null.**
- A nullable reference to a constant table (`Gen3Game.ui`, `.menus`, `.battleTop`, `TopRequest.widen`): a
  `const` pointer, `NULL` for null.
- A nullable value field (`ScreenProfile.bottomScale`, `Gen3UiAddresses.windowTextPalette`): the value, then
  `bool hasField` (false: null, the value 0).
- A nullable parameter: a `const` pointer, `NULL` for null (`ScreenProfile_init(..., bottom, bottomScaleOverride)`).
- A nullable result of a lookup or a computation: `bool f(..., T* out)`, false for null (`MenuScreens_callbacksGet`);
  an allocated result (`Lz77_decompress`, `Gen3Assets_load`): a pointer, `NULL` for null, freed by the caller.
- Default arguments are given by every C caller; the declaration says what the default was.

**Collections.** A `List`, `Set` or `Map` field is a pointer to its items in the Kotlin's order and
`fieldSize` (`Gen3Menus.scenes`, `scenesSize`); a `Map`'s items are `{ key, value }` entries and `Class_fieldGet`
looks one up (`MenuScreens_callbacksGet`, `Gen3Assets_fontsGet`). A list of a size the Kotlin fixes is an array
(`Gen3Assets.templates[24]`); one of a size that varies has a bound named after where it comes from
(`Gen3Assets_MAX_FRAMES`: Emerald's 20).

**Memory.** Game memory is read only through `const struct Gen3Mem*` (`gen3_mem.h`), never written. A Kotlin
ROM reader `(Long, Int) -> ByteArray?` is `gen3_rom_bytes(mem, address, length)`: a pointer into the ROM, `NULL`
outside it, as the old app's `Gen3Native.romBytes`. A `ByteArray`, or a `List<Int>` of bytes read from the game,
is a `struct ByteArray { data, size }` (`kotlin.h`): bytes kept from the ROM are not copied (valid while the ROM is
loaded); a byte the Kotlin uses without `and 0xFF` is read as `(int8_t)`. Allocation only in the load functions
(while a game loads), freed by `Class_free`; never per frame: a per-frame result goes into caller storage of a size
named by a constant.

**Left out.** `Log.i` lines are left out where they stood, with a comment (the core has no log for the frontend
yet). Android-only code (settings, views) is not translated; the file's header says what of it is missing.

## Conventions added by step B (the battle)

**Pictures.** A picture (an `IntArray` of ARGB) is `uint32_t`, each value the Kotlin `Int`'s 32 bits
(`0xAARRGGBB`), and so is a colour taken from one (`BattleBandBuilder_rgb`, `backdrop`): no signed overflow in
`0xFF shl 24`. Colour maths on them is done on `uint32_t` with the Kotlin's shifts and masks.

**Per-call arrays.** What the Kotlin allocates on every call of a painter is storage of the object, made once in
`Class_init` (`BattleBandBuilder.palette`, `.placed`, `.joined`; a heap part, like the frame's tiles, allocated there
and freed by `Class_free`), with a comment saying where its bound comes from. A Kotlin function that returns a fresh
array the caller keeps (`TextBlock`: `topText`, `levelUpWindow`, `levelUpPanel`) fills the caller's buffer instead.
A Kotlin function that returns a shared buffer ("valid until the next call": `build`, `compose`) returns a pointer
to the object's own, and a test that keeps two copies them (the Kotlin test's `.copyOf()`).

**Lists in a value.** A `List` field of a value that is kept and compared (`BandState`) is an array of a named bound
and `fieldSize`; `Class_equals` compares the first `fieldSize` items. A `List<Int>` of the game's text bytes passed
to a function is a `struct ByteArray` (a view); `a + b` of such lists is joined into the object's storage.

**Snapshots and live reads.** A `ByteBuffer` snapshot is the `const struct Gen3Mem*` (`Snapshot_ramOffset` then
`Snapshot_get`, which reads the slot's byte at that offset from the parts mem points at, so a read across the end of
IWRAM or EWRAM goes on as it did in the slot). The emu thread's `read8` / `read32` lambdas are `gen3_read8` /
`gen3_read32` (`gen3_mem.h`) on a `const struct Gen3Mem*`: IWRAM, EWRAM or the ROM, 0 anywhere else.

**Lambdas.** A constructor's lambda parameters are function pointers that take one context the constructor is given
(`BattleMoveNames`, `BattleMoveType`, called with `moves`).

**Throws.** Where the Kotlin would throw on data no game gives (an index outside an array, a negative `take`), the C
reads 0 or leaves the pixel, and says so at the place ("Kotlin: throws"). `kt_shr` is the arithmetic shift of a value
that may be negative.

**Order.** `enum BattleMode` is declared in `Gen3Battle.h` before its includes, because `Gen3BattleLayout.h` (which
`Gen3Game.h` includes) takes it.

## Conventions added by step C (the popups)

**Sub-folders.** A Kotlin sub-package keeps its folder (`gen3/popup/Popups.kt` is `core/gen3/popup/Popups.c`); its
files are included by that path (`#include "popup/Popups.h"`) and the include guard names it
(`GEN3_POPUP_POPUPS_H`). Its tests stay in `core/tests/gen3/` (the runner's glob), named after the class.

**A result the caller keeps and compares** (`Popups.Shown`: the one shown and a new one, compared with `equals`): a
struct of the caller's with storage of its own, made once (`Popups_Shown_init`, freed by `Popups_Shown_free`) and
filled by the reader (`Popups_read(..., out)`); its layers point into that storage, never into the reader's. What
the Kotlin allocates as it goes and no game limit bounds exactly (the layers' pixels) is a pool of a named size
(`Popups_SHOWN_PIXELS`); what does not fit is left out, and the header says so.

**Window pictures.** `Pixels` is a view (`width`, `height`, `argb` on storage of the caller's; `Pixels_init` zeroes
it as `IntArray` does); a tile (`Frame.tiles`, a `Strip.Row`'s) is its 64 pixels, `uint32_t[64]`. A window wider or
taller than its BG's 32 x 32 tilemap is left out of `GameWindows.all` (no game has one), so every window picture fits
`GameWindows_MAX_PIXELS`.

**A generic class** (`Steady<T>`): the key is its bytes, compared as `==` (a `List<WindowKey>` its items, a
`String` its characters), copied into the object (at most `Steady_KEY_BYTES`).

**Scratch.** What a per-frame reader allocates on each call (its lists, the windows' pictures, the re-wrapped text)
is one scratch struct its constructor allocates (`Popups_init`, `Reflow_init`), declared in the `.c` when only the
`.c` uses it (`struct Popups_Scratch`).

## Conventions added by step D (the Bag)

**Nested enums.** A class's nested enum is `enum Outer_Inner` with entries `Outer_Inner_ENTRY` (`BagRelease_Kind_FRLG`,
`BagReader_Phase_LIST`), declared before the struct that holds it.

**Caches filled at load.** A cache the Kotlin fills on first use on the render thread (`BagArt.icon`) is filled whole in
the load function instead (`BagArt_load` decodes every icon): the same results, and no allocation after the game has
loaded (spec 6.5). The header says so where it happens.

**Texts built while drawing.** A `List<Int>` of text bytes a painter builds as it goes (`expand`, `wrap`, `number`) is
written into a `struct Text` of the painter's scratch, one per role so two such texts can be alive at once, and passed on
as a `struct ByteArray` view; a function that may hand its input back unchanged (`expand` with no placeholders) returns
the input's view. A `Map<Int, List<Int>>` of placeholders is a small struct of keys and views (`struct Vars`).

**Android drawing calls** (decision D24) are `gfx/Canvas.h`: `Canvas_drawColor` (a fill) and `Canvas_drawBitmap` (an
unscaled copy of a rectangle, clipped to the bitmap and the canvas), on a `struct Canvas` in game pixels. A `Bitmap` is
an array of the object's. Where the Kotlin scales a rectangle onto another, the C copies unscaled, repeated across the
destination where the source is one column (`BagPanel`'s spare columns), and says so at the place. `CanvasTest` tests
both calls (no Kotlin test draws through them).

**An interface method that takes a lambda** (`BottomTarget.draw(block)`) takes a function and one context for it, the
lambda's captures in a struct at the caller (`BagPanel`'s `DrawContext`).

**Threads.** The core has none: what the Kotlin runs on a thread of its own at load (`BagPanel.prepare`) runs at once
on the caller's thread, which calls it while the game loads. What the Kotlin then makes on first use (`take`'s
`Popups`) is made there too, in the loaded object.

**A `Steady` key of another type.** `BagPanel`'s `LIST` is the 4 bytes `"list"`: a `List<WindowKey>` key is a whole
number of 20-byte `WindowKey`s, so no popups' key has those bytes.

## Conventions added by step E (the party)

**A cache of what the ROM holds as it is** (`PartyArt`'s `icons` and `speciesBytes`: an icon is a pointer into the ROM,
its tiles not packed, and 16 colours; a species a view on its name and one byte) is not kept: the lookup is made again
on each call from the same ROM bytes (`PartyArt_icon`, `PartyArt_species`), so every call gives what the cache gives,
nothing is allocated and nothing is decoded. A cache of decoded art stays as step D has it (filled at load).

**A lambda parameter that is given a lambda** (`PartyScreen.render`'s `paint: ((Canvas) -> Unit) -> Unit`) is a
function with one context, given the block as a function with one context of its own (`PartyScreen_Paint`,
`PartyScreen_Block`, typedefs in the header). A private inline function with a lambda that only loops
(`PartyScreenBuilder.drawTile`) is the loop's body as a function (the pixel's colour index, -1 where the loop goes on),
the loop and the lambda's body at each caller; one whose lambda is called from deep inside (`glyphs`) takes a
function and a context.

**Overloads.** A second function of the same name gets a name that says what it takes (`MenuFade.of(fade, palette)`
is `MenuFade_ofFade`).

**Android drawing, more of it** (D18, D24): `Canvas.drawColor(color, PorterDuff.Mode.SRC)` is `Canvas_drawColor` (SRC
puts the colour, its alpha too, in place of every pixel: the plain fill is that exactly); `Canvas.drawColor(color)` with
a translucent colour (`MenuFade.paint`'s overlay) is `Canvas_drawColorOver`, the decision's blend
`(dst * (255 - a) + src * a + 127) / 255` per channel, opaque; `CanvasTest` checks it at the fade's 17 levels.

**A load the Kotlin makes on the first render** (`PartyScreen.readerFor`, on the render thread) stays where it is, and a
C-only `Class_prepare` calls it at once, for the core to call while the game loads (`PartyScreen_prepare`): render then
finds everything made and allocates nothing.

## Conventions added by step F (the shell)

**Interfaces with a value.** A Kotlin interface's `val` is a field of the struct beside its functions
(`FrontendSession.topFit`). A Kotlin `object` is one instance: a `const` struct (`PlainFrontend`, also as its session
`PlainFrontend_session`) or file statics (`Gen3Native`). A class that implements an interface holds the interface's
struct as its first field, `self` the object (`Gen3Bottom.painter`, `Gen3Frontend.frontend`, the `Session`'s
`session`).

**The screens.** `Frontend.start` and `screensChanged` take a `ScreenProfile` with only what the frontends read of it
(`topCanvas`, `hasBottom`, `bottomCanvas`): the core has its two canvases in game pixels, not Android's displays
(`libretro/frontend_run.c` makes it). A painter's `resize` gets the bottom canvas and scale 1.

**Made once, started again.** What the Kotlin makes per bottom screen opened (`newBottomPainter`: a new `LateBottom`,
which makes a new `Gen3Bottom` with a new `PartyScreen` and `BagPanel`) is made once in `start`, and "new" is a C-only
`restart` on the same storage (`Gen3Bottom_restart`, `PartyScreen_restart`, `BagPanel_restart`): every field at the
constructor's value, what was loaded for the same battle kept. What the Kotlin loads when the bottom screen first
appears (`Session.screensChanged`'s `Gen3Battle.load`) or on the painter's first frames (`newBandBuilder`, the Bag's
and the party's art) is loaded in `start` (`Gen3Bottom_prepare`): nothing is allocated once the game has loaded.

**The snapshot channel.** `Gen3Native` is the old `snapshot.c` without the copy: `snapshotPublish` (C only, called by
the core after each frame) makes the running game's `struct Gen3Mem` the newest snapshot while the channel is on, and
`snapshotAcquire` gives it once (`NULL`: none since the last call), as the slots did. The band in it is in mGBA's
order, as the slot held it; `Gen3Bottom` converts it as `Bitmap.copyPixelsFromBuffer` did.

**Android drawing in Gen3Bottom.** As in D and E: `drawColor` (SRC, or an opaque colour) is `Canvas_drawColor`,
`MenuFade.paint` blends, `drawBitmap` copies unscaled at the place `BottomFit` gives at scale 1. The mirrored frame,
which the Kotlin scaled to fit the screen (5.33 screen pixels a game pixel on the Retroid), goes where the target can
take it whole (`BottomTarget.drawFitted`, C only: a 240x160 surface the frontend scales, the coordinator's decision), and
else on the canvas, unscaled and centred (a canvas of 240x160 or more; the stacked test output cuts it). The padding
colour the Kotlin filled around it then lies outside the 240x160 surface: the frontend's border.

**A deliberate departure** (decision D11): `Gen3Frontend_widenFor` has no width test; the line says so.

## What steps A to E put here for step F

Parts of files whose step came later, each in the file it finally lives in. All are complete now:

| File | Steps | Now |
|---|---|---|
| `Snapshot.h/.c` | B, C | complete; step F: `Gen3Native` publishes the running game's memory as the slot |
| `bag/BagScreen.h` | C, D | complete |
| `Frontend.h` | A (`TopRequest`), D (`BottomTarget`) | complete (F: `LoadedGame`, `Frontend`, `FrontendSession`, `TopFit`, `BottomPainter`) |
| `MenuFade.h/.c` | D, E | complete |
| `Gen3Frontend.h/.c` | A (`BAND`, `TopRequests`) | complete (F: `Gen3Frontend`, `Session`, `LateBottom`, `detect`, `widenFor`) |
| `TopScreenController.h/.c` | A | complete; `NativeTopScreenCore` is in `libretro/frontend_run.c` (it calls `emu_*`, which `duo_gen3` does not link: the Gen III tests run without the core) |
| `gfx/ScreenFit.h/.c`, `gfx/AspectRatio.h` | A | dropped features kept for the oracle's tests (D20); in the core, the controller's `setAspectOverride` goes to a view that does nothing. `ScreenFit` is whole since the APK's follow-up: `prescale` and `isWholeNumber` are what the APK's top screen smooths a fractional scale by (`ScreenFitTest`) |

## Files of step F

| Kotlin | C | Notes |
|---|---|---|
| `gen3/Gen3Bottom.kt` | `Gen3Bottom.h/.c` | its Android drawing as above; the builder, the band's Bitmap and the menu's copy are the painter's own storage |
| `gen3/Gen3Frontend.kt` | `Gen3Frontend.h/.c` | the art in `start` |
| `frontend/Frontend.kt` | `Frontend.h` | interfaces as structs; `LoadedGame`'s `read8`, `read32` are `gen3_read8`, `gen3_read32` on its memory |
| `frontend/Frontends.kt` | `Frontends.h/.c` | the Gen III frontend made in the caller's storage |
| `frontend/plain/PlainFrontend.kt` | `plain/PlainFrontend.h/.c` | |
| `frontend/TopScreenController.kt` (`NativeTopScreenCore`) | `libretro/frontend_run.c` | |
| `gen3/Gen3Native.kt` | `Gen3Native.h/.c` | `romBytes` is `gen3_rom_bytes` |
| `emu/EmuThread.kt`, `screens/BottomSurface.kt` | `libretro/frontend_run.c`, `libretro/libretro.c` | not translated: their order of calls, as `core/README.md` lists it |

## What is verified, and how

- Steps A to E: every reference picture and text of the Kotlin tests (866 files) equal, by the translated tests.
- Step F: `Gen3FrontendTest` and `FrontendsTest` translated. No Kotlin test builds a picture through `Gen3Bottom`, so
  its pictures are checked in the running core: the walks (`tests/walks.cmake`, every screen of FireRed and Emerald,
  Ruby's and Sapphire's band, a plain game; sizes, `NULL` frames, CRCs recorded after looking), and `cross_check`,
  which rebuilds 14 of the running core's bottom canvases from the same frame's memory with the verified painters'
  calls and finds them equal pixel for pixel, at 213x160 and centred on 256x192.
- Not verified by any picture: LeafGreen in the running core (its tables are the reference tests' only), and the
  branches no walk reaches (`Gen3Bottom.renderMirror`'s plain mirror is seen on the summary screen but not compared;
  `darkGap`'s hold of a black picture; `PartyScreen`'s fill and new-session branches by eye only).

## Behaviour kept from the Kotlin that a reader may trip on

- `Gen3Assets.load`: Emerald's `windowTextPalette` is decompressed and read as 16 colours with no size check; a
  block shorter than 32 bytes throws in the Kotlin. The C returns `NULL` there (no release has such a block).
- `Gen3Assets.load`: a `string` is looked for in 64 bytes (32 for the stat names) read whole: a string that ends
  closer than that to the end of the ROM is null.
- `Lz77.decompress` checks the stream against the slice it is given (`maxPacked`), not the ROM.
