# Dual 4:3 screen support (vertical top extension and pixel-scale policy)

Date: 2026-12-21

Support DS-style dual 4:3 devices (both top and bottom screens 4:3, e.g. `640×480` RG DS or `1280×960`) without vertical black bars on the top screen and with an explicit scaling policy between the 3:2 top game and 4:3 bottom UI.

## Current behavior

- `EMU_PICTURE_H` is hardcoded to `160` (`284×160`) in `core/emu/emu.h`.
- On a 4:3 top canvas (`240×180` or `256×192`), `core/libretro/libretro.c` crops horizontally to `240` (safe, no glitches) and centers the `160px` height, leaving `10px` black bars above and below (`16px` on `256×192`).
- In `core/gfx/ScreenProfile.c`, `topScale = min(widthPx / 240, heightPx / 160)` is width-limited on 4:3 (`2.667×` on `640×480`, `5.333×` on `1280×960`), and `bottomScale` rounds `topScale` to the nearest integer:
  - `640×480` dual 4:3: `topScale = 2.667×` (`240×180`), `bottomScale = 3×` (`213×160` full-bleed, bottom pixels 12.5% larger than top).
  - `1280×960` dual 4:3: `topScale = 5.333×` (`240×180`), `bottomScale = 5×` (`256×192` canvas — bottom pixels 6.25% smaller than top, leaving ~11% margin around the `213×160` bottom UI).

## Open design decision

On two equal-sized 4:3 screens, you cannot have both identical physical pixel size and a full-bleed `213×160` bottom screen (since `213/240 = 0.8875`):

1. **Fill both 4:3 screens (recommended):** Top at `widthPx / 240` (`240×180` with vertical extension), bottom at `heightPx / 160` (`213×160` full-bleed, `3×` on `640×480` / `6×` on `1280×960`). Zero wasted border on either panel; bottom pixels are 12.5% larger than top pixels.
2. **Strict 1:1 physical pixel size:** Use `topScale` on both screens (with the area-average shader on bottom too). Pixels match physically, at the cost of an ~11% border around `213×160` on the bottom screen (unless wider `240×180` bottom layouts are built).

## Scope for vertical top-screen extension (zero impact on 16:9)

Raise `EMU_PICTURE_H` from `160` to `192`, pass the runtime `topH` (`160` on 16:9, `180` on 4:3, `192` on RG DS Plus) to `core/emu/`, and extend all four top renderers vertically:

1. **Native menus & Help (`core/emu/picture.c`, `TITLE_TOP_EDGE_EXTEND`):** Repeat row `0` upward and row `159` downward across the top/bottom bars (after stripping any full-width black margins).
2. **Overworld (`core/emu/overworld_top.c`):** Render real map tiles, border tiles, and NPCs for rows above `0` and below `159`, and extend full-width BG0 bars (such as FR/LG's Start-menu blue help bar) downward.
3. **Battle (`core/emu/battle_top.c`):** Add extra sky stripe rows above `BATTLE_TOP_SKY` and extra ground rows below using the existing stripe `period`.
4. **Title / Main Menu (`core/emu/battle_top.c`, `title_top_compose`):** Extend top/bottom background rows across the vertical margins.

## Original note

> awesome, i also plan to run this on a DS style screen where both top and bottom will be 4:3 can you look into making sure our extension code for the top screen works when theres black bars above and below instead of left and right?
>
> here's something concerning for you to consider: fitting the 3:2 screen into a 4:3 space that is the same size as the bottom screen means the top screens pixels will be smaller than the bottom screens pixels

## Grill notes (2026-12-21)

### Decisions
- **Pixel scaling invariant:** Top and bottom screens MUST share identical physical pixel scaling (`bottomScaleExact == topScale`, using the area-average shader on bottom too when `topScale` is fractional, e.g. `2.667×` on `640×480` or `5.333×` on `1280×960`). Both canvases are `240×180` on equal-sized 4:3 screens.
- **Top screen (`240×180`):** Fill top and bottom `10px` bars properly across all four renderers (menus/Help edge extension, overworld extra map tiles/NPCs + extended BG0 bars, title/Main Menu, and battle).
- **Top battle vertical framing:** Split the extra `20px` evenly: `+10px` sky above and `+10px` ground below (`22px` sky / `112px` scene / `46px` ground), preserving the same horizon balance as 16:9 (`12px` / `112px` / `36px`).
- **Bottom screen (`240×180` rebuilt layouts):** Rebuild the 3 slim-v1 bottom screens natively for `240×180` (keeping `213×160` untouched for 16:9×4:3):
  - **Battle:** Full `240px`-wide text box (no clipping) + taller/roomier Fight/Bag/Pokémon/Run, Move, and Yes/No buttons.
  - **Idle Party HUD:** Full `240px` GBA-width party slots centered vertically in `180px` with the striped backdrop above and below.
  - **Placeholder:** Striped backdrop + centered Poké Ball at `240×180`.

