# Handoff to rg-sp: two-screen support in the launcher

**Date:** 2026-12-19
**From:** gba-duo
**For:** the rg-sp launcher (`launcher/`)

## What we are asking for

Teach the rg-sp launcher to drive **two screens from one libretro core**, and prove it
**virtually** (Windows desktop build and QEMU). No dual-screen Linux hardware is available to
either team yet, so nothing here depends on a device.

When this is done, gba-duo's new core can be dropped into the launcher and run on two screens
without launcher changes.

## Background

gba-duo is being rebuilt as an mGBA-based libretro core. For Pokémon FireRed, LeafGreen and
Emerald it draws a second picture (battle menus, Bag, party) from the game's own art. The
game runs unmodified; the core only reads its memory.

| Target | Frontend | How the second picture travels |
|---|---|---|
| GammaOS (Retroid Pocket Duo Lite) | a thin Android APK (gba-duo's job) | two frames |
| Linux (Anbernic RG DS Plus) | **the rg-sp launcher (this handoff)** | two frames |
| Desktop test, RetroArch | any standard libretro frontend | one stacked frame (fallback) |

The stacked frame is a separate build of the core for desktop testing. It needs nothing
from the launcher: both pictures arrive in the one standard frame.

## Target device (from reviews; not verified on hardware)

Anbernic RG DS Plus: Rockchip RK3568 (4x Cortex-A55, Mali-G52), **1 GB RAM**, two 4.3"
**1024x768** panels, Linux on microSD, touch on the lower panel only.

At 4x, each panel is **256x192 game pixels** (GBA's 240x160 centred, 8 columns and 16 rows
of border each side). Compile both panel sizes into the launcher (`config.h`), per device
build.

Unknown until a device exists: whether the panels are one DRM device with two connectors or
two devices, which connector is the top panel, and whether either panel is rotated. Keep
the three as compiled-in settings that are easy to change once a device is on the bench.

## The contract

**Everything is fixed at build time.** The core has no run-time options and asks the
frontend nothing while a game runs. A two-screen build of the core is compiled for one
device's panel sizes and exports one extra function. Everything else is standard libretro.

```c
/* duo.h: two-screen extension for libretro. Shared verbatim by the core and the frontend. */
#ifndef DUO_H
#define DUO_H
#include <stddef.h>

/* The second screen's frame. Same pixel format as the standard video callback.
 * data == NULL: the picture has not changed since the last call (skip the work). */
typedef void (*retro_duo_refresh_t)(const void *data, unsigned width, unsigned height, size_t pitch);

/* Exported by a two-screen build of the core. Call once, after retro_init and before
 * retro_load_game. */
void retro_duo_set_bottom_refresh(retro_duo_refresh_t cb);

#endif
```

For the RG DS Plus the core is built with both canvases at **256x192 game pixels**
(1024x768 at 4x). The launcher compiles in the same numbers; neither side sends them to the
other.

Rules both sides follow:

1. **Finding out a core has two screens.** At build time if the launcher is built for one
   core; otherwise one symbol lookup for `retro_duo_set_bottom_refresh` when the core is
   loaded. Never per frame.
2. **Top frame.** Through the standard `retro_video_refresh_t`, as today. Its size may change
   from one frame to the next (240x160 normally, up to 256x160 in a battle) with no
   `SET_GEOMETRY` call. It is never larger than the compiled top canvas. The frontend
   centres it.
3. **Bottom frame.** Through the callback, at most once per `retro_run`, **before** the
   standard video callback of that run. Always exactly the compiled bottom canvas, or `NULL`
   for unchanged. The bottom picture is static most of the time, so expect mostly `NULL`.
4. **Presenting.** The frontend shows both panels when the standard video callback arrives,
   so the two pictures belong to the same emulated frame.
5. **Scale.** One whole-number scale per panel, compiled into the launcher. The core never
   scales.
6. **Single-screen cores** (gpSP today) do not export the function. The second panel stays
   black and nothing else changes.
7. **Nothing else is new.** Input, audio, SRAM and save states are untouched. The second
   picture is derived from game memory, so a state needs no extra data.
8. **No core options.** The core never asks for variables; the launcher's "the core's
   defaults are fine" path stays as it is.

Since the launcher already runs its core in-process, linking the core statically into the
launcher is open to you (no `dlopen`, and the compiler can optimise across the boundary).
That is your call; the contract is the same either way.

If something in the contract is awkward to implement, change it and tell us; the core does
not exist yet, so the contract is cheap to move now and expensive later.

## Work for rg-sp

1. **Add `duo.h`** to `launcher/src/` exactly as above.
2. **Second output in the video layer** (`video.h`). A second canvas and a way to present
   both together.
   - `video_sdl.c`: a second window, or one window with the two panels one above the other
     (a flag picks; the single window is easier to screenshot).
   - `video_drm.c`: a second connector and CRTC with its own dumb buffers. Which
     one is the top is a compiled-in setting.
3. **Register the callback in `retro.c`** after `retro_init`. It scales into the bottom
   canvas through the same color table (`color.c`) and LCD effect (`lcd.c`) as the top.
4. **Variable top frame size.** The top scaler must accept a new width and height on any
   frame and centre it.
5. **In-game menu, FF indicator, volume bar:** top panel only. While the menu is open, dim
   the bottom panel's last picture.
6. **Sleep and resume:** both panels off and on together.
7. **A test core, `duotest_libretro`,** in the rg-sp repo, so none of this waits for
   gba-duo. No ROM needed (`RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME`). It should:
   - draw a frame counter and a moving bar on the top;
   - switch the top between 240x160 and 256x160 every 5 s;
   - draw a 1-pixel border at the bottom frame's edges plus a counter, sending a new bottom
     frame every 30th run and `NULL` otherwise;
   - have a second build (a compile flag) that stacks both into one frame, for the
     single-window desktop view.
8. **QEMU script, `scripts/qemu-duo.ps1`:** boots the image with two displays, runs
   `duotest`, takes a screendump of each, checks them.

## Testing virtually

| Layer | Setup | Proves |
|---|---|---|
| Windows build | SDL, two panels in one window | the contract, scaling, menus, `NULL` frames |
| `--selftest` | no window | canvas CRCs for both panels at a fixed frame |
| QEMU | two virtual displays | KMS enumeration, two sets of buffers, page flips |

For QEMU, two options; we have verified neither:

- one `virtio-gpu-pci` with `max_outputs=2` (one DRM device, two connectors). The second
  output may report as disconnected with `-display none`.
- two `virtio-gpu-pci` devices (two DRM devices). Always connected, and it also exercises
  the "two devices" topology.

Supporting both covers the unknown hardware topology. QMP `screendump` takes `device` and
`head` arguments to capture each one.

QEMU cannot show the real cost of the second panel, panel timing, or tearing between the two
panels. Early reviews of the original RG DS reported the two screens going out of step, so
log both panels' flip times from the start (as `video_flip_stats` does for one).

## Done when

1. `duotest` on Windows shows both panels; the bottom border is exactly 1 pixel on all four
   edges (no crop, no off-by-one).
2. The top frame changing size causes no flicker and no stale pixels at the sides.
3. A run of `NULL` bottom frames costs no bottom-panel work (visible in the stats line).
4. gpSP games run exactly as before with a second display attached: same frame CRCs, second
   panel black.
5. `qemu-duo.ps1` passes with screendumps of both displays.
6. Sleep and wake in QEMU bring both panels back.
7. The launcher's resident memory with two panels at 1024x768 is recorded. The device has
   1 GB; each extra XRGB8888 buffer at that size is 3 MB.

## Not in scope

- RG DS Plus board bring-up (kernel, device tree, panels, U-Boot). No device yet.
- Touch input on the lower panel.
- The gba-duo core itself, and any mGBA work. The launcher keeps loading cores by path.
- The stacked single-frame fallback (it lives entirely in the core).

## What gba-duo will send next

A `duoboy_libretro` core built to the contract above, with the real Gen III frontend. It is
GBA only and mGBA-based, so it is slower than gpSP; expect to want per-core frame-time
numbers in the stats line.

**Timing:** the core arrives only after its Android app passes its ship gate on GammaOS
(about 7–9 weeks from 2026-12-19, an estimate). Until then, `duotest_libretro` is the only
two-screen core, so nothing in this handoff waits for us.

## Open questions back to gba-duo

Raise these if they matter to your design:

- Should the bottom panel show anything for single-screen cores (the game list, a clock)?
  We assume black.
- Is one whole-number scale per panel enough, or do you want the core to accept a border
  color for the unused area? We assume black borders drawn by the launcher.

## Sources for the device facts

- https://anbernic.com/blogs/news/rg-ds-plus-vs-rg-ds
- https://www.notebookcheck.net/Anbernic-RG-DS-Plus-full-spec-sheet-and-pricing-revealed-ahead-of-launch.1394454.0.html
- https://retrohandhelds.gg/anbernic-rg-ds-plus-unboxing-reveals-full-specs-and-more/
