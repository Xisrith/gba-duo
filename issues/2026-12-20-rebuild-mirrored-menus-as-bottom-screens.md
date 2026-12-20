# Rebuild every mirrored menu as a proper bottom screen

Date: 2026-12-20

Full-screen menus that duoboy does not rebuild (the summary screen and the Pokédex are the known ones) are mirrored: the emulator's own 240x160 frame is copied to the bottom screen. Recreate each of them as a real bottom screen, drawn by our own screen logic from the game's art and memory with some padding, the way the Bag and the party menu are, so nothing is mirrored any more.

## Why

- The game's frame is 240 wide and the Retroid's bottom canvas is 213, so a mirrored menu cannot be shown at the bottom screen's 6x. Today the core sends it as a separate 240x160 frame and the APK scales it to 5.333x, with black bars above and below (decision D27 / D29 in `docs/duoboy-decisions.md` on the `duoboy` branch).
- That bends the two-screen contract ("the bottom frame is always the canvas") and is the one place where the bottom screen does not use one physical pixel size.

## Scope

- List every screen the frontend mirrors (the menu tables in `Gen3Menus` and `MenuMirror` decide this), for FireRed, LeafGreen and Emerald.
- Rebuild each as a 213x160 layout in `core/gen3/`, with a reference picture test per screen.
- When none is left, delete the mirror path: the 240x160 bottom frame in `core/libretro`, the APK's fit-to-screen blit for it, and the compile-time check for small `FIXED` canvases. The handoff's rule 3 then holds without exception.

## Original note

for the mirrored screens, log an issue to recreate every mirrored screen as a proper bottom screen, just recreating the menu with some padding but using our screen logic instead of mirroring the emulator

## Grill notes (2026-12-20)

### Decisions
- **Exact screen inventory (5 screens):**
  1. **Pokémon Summary Screen** (FR/LG & Emerald — all pages, move details, move-replace).
  2. **TM Case** (FR/LG).
  3. **Berry Pouch** (FR/LG).
  4. **Pokéblock Case** (Emerald).
  5. **FR/LG Help System** (added by `2026-12-18-fix-lr-help-lock-when-top-screen-frozen.md`).
  - Pokédex, Trainer Card, Options, PC Box, etc. remain on the top screen (not in scope).
- **End state:** Once all 5 screens are rebuilt as native 213×160 bottom screens (100% ROM art/palettes, adapted horizontally to 213px like Bag and Party), delete the mirror path completely (240×160 bottom frame in `core/libretro`, APK fit-to-screen blit, and compile-time check for small `FIXED` canvases).
- **Delivery strategy:** Keep on one umbrella branch (with verified commits + reference picture tests per screen) until all 5 screens are complete and the mirror path is deleted together.
