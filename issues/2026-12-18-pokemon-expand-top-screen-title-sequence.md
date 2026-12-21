# Expand top screen for Pokémon title sequence

Date: 2026-12-18

Expand the top-screen presentation during the Pokémon (Gen III) title sequence to widen/fill the top display, similar to how the battle scene is widened on dual-screen handhelds.

## Original note

Pokemon expand top screen for title sequence

## Grill notes (2026-12-20)

### Decisions
- **Scope:**
  - **Title screen (`PRESS START`):** Extend to **284×160** (adapting to the top canvas width like `battle_top.c`) by extending the tiling/scrolling background layers (flames/leaves/sky in FireRed & LeafGreen, clouds/lightning/sky in Emerald) into the +22px left/right margins while keeping the logo and mascot (Charizard/Venusaur/Rayquaza) centered.
  - **Main Menu (`CONTINUE / NEW GAME / OPTION`):** Also extend its solid/gradient backdrop to 284×160 so pressing Start flows smoothly into the Main Menu (and into the widened overworld once Issue #11 lands) with no jarring snap to 240×160.
  - **Boot intro cutscene** (Game Freak logo, Gengar vs Nidorino / cycling intro): Out of scope — stays at 240×160.
- **Games:** FireRed, LeafGreen, and Emerald (strictly read-only against GBA memory).

### Implementation pointers
- Detect title screen (`CB2_InitTitleScreen` / title `MainCB2`) and Main Menu (`CB2_InitMainMenu` / `MainCB2_MainMenu`) callbacks per release (FR 1.1, LG 1.1, Emerald) from `pokefirered`/`pokeemerald`.
- Reuse `battle_top.c`'s scanline-register capture (`REG_DISPCNT`, `REG_BG*CNT/HOFS/VOFS`, `REG_BLDCNT/BLDALPHA/BLDY`, `REG_WIN*`) to tile the scrolling background layers into the side margins and follow fades/flashes pixel-for-pixel.
- Add `duo-run` visual checks on the title screen and Main Menu for FireRed and Emerald.
