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

## What step A put here for later steps

Parts of files whose step comes later, each in the file it will finally live in, the rest of the file to come in
its order:

| File | Has | Rest from |
|---|---|---|
| `Gen3BattleLayout.h/.c` | `BandWindow` (fields), `BandWindow_BAND_ROWS`, `BattleWindows`, `BattleWindows_FRLG` / `_EMERALD` / `_RS` | step B |
| `Frontend.h` | `TopRequest` | step F |
| `Gen3Frontend.h/.c` | `Gen3Frontend_BAND`, `Gen3Frontend_TopRequests` (`_init`, `_of`, `_whole`) | step F |
| `TopScreenController.h` | all but `NativeTopScreenCore` (the `TopScreenCore` on `emu_*`) | step F |
| `gfx/ScreenFit.h/.c`, `gfx/AspectRatio.h` | `ViewportSize`, `ScreenFit_viewport`; the entries of `AspectRatio`, their ratio and names | not needed further |

## Behaviour kept from the Kotlin that a reader may trip on

- `Gen3Assets.load`: Emerald's `windowTextPalette` is decompressed and read as 16 colours with no size check; a
  block shorter than 32 bytes throws in the Kotlin. The C returns `NULL` there (no release has such a block).
- `Gen3Assets.load`: a `string` is looked for in 64 bytes (32 for the stat names) read whole: a string that ends
  closer than that to the end of the ROM is null.
- `Lz77.decompress` checks the stream against the slice it is given (`maxPacked`), not the ROM.
