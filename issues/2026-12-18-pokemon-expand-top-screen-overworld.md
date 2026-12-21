# Expand top screen for Pokémon overworld

Date: 2026-12-18

Expand the top-screen presentation during Pokémon (Gen III) overworld exploration to widen/fill the top display, extending the expanded top-screen treatment beyond battles.

## Original note

Pokemon expand top screen for overworld

## Grill notes (2026-12-20)

### Decisions
- **Approach:** True widescreen **284×160** (matching the 16:9 Retroid Pocket Duo Lite top canvas at 6.75×, +22px left and +22px right of the 240×160 GBA frame — adapting to the top canvas width just like `battle_top.c`).
- **Two-phase plan:**
  1. **Phase 1 (Map tiles & overlays):** Render the extra left/right ~22px columns read-only from `gBackupMapLayout` (plus connected map borders) and the loaded primary/secondary tilesets & palettes (BG1/BG2/BG3 layers), synced to camera scroll, palette fades/brightness, weather/blends, and Flash dark-cave circle. Indoor/small maps naturally extend their black border metatiles. Keep the widened 284×160 world visible behind centered 240×160 overworld UI overlays (dialogue boxes, Start menu, shop menu, map-name popups) so the screen doesn't jump width when opening a dialogue or Start menu.
  2. **Phase 2 (Side-margin NPCs):** Render active `gObjectEvents` whose world coordinates fall in the 22px left/right margins (since the GBA culls OAM sprites at the 240px boundary) so NPCs walk smoothly onto screen instead of popping in at x=0 / x=240.
- **Games:** FireRed, LeafGreen, and Emerald (strictly read-only against GBA memory).

### Implementation pointers
- Follow `core/emu/battle_top.c`'s scanline-register capture pattern (`REG_DISPCNT`, `REG_BG*HOFS/VOFS`, `REG_BLDCNT/BLDALPHA/BLDY`, `REG_WIN*`) so fades, blends, and Flash windows match the center 240×160 frame pixel-for-pixel.
- Verify `gBackupMapLayout`, `gMapHeader`, `gCamera`, `gObjectEvents`, and tileset pointers for FR 1.1, LG 1.1, and Emerald from `pokefirered`/`pokeemerald`.
- Add `duo-run` visual tests in outdoor towns/routes, indoors, dark caves, and with Start menu / dialogue open.
