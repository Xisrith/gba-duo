# Rebuild PC Box (Pokémon Storage System) as a bottom screen

Date: 2026-12-20

Rebuild the in-game PC Box / Pokémon Storage System as a native 213×160 bottom-screen interface for Pokémon FireRed, LeafGreen, and Emerald while holding the overworld on the top screen, using the game's own ROM art, box wallpapers, Pokémon icons, fonts, and palettes (strictly read-only against GBA memory).

## Scope

- Detect Pokémon Storage System callbacks (Withdraw, Deposit, Move Pokémon, Move Items in Emerald, and transitions to/from Summary screen) per release (FireRed 1.1, LeafGreen 1.1, Emerald) and hold the top screen cleanly while open.
- Rebuild the storage grid (box header, wallpaper, 6×5 Pokémon grid, party tray, cursor/hand + held Pokémon, selected Pokémon info strip, and context popups like Move/Summary/Release/Mark) at the native 213×160 canvas without 240×160 mirroring.
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.

## Original note

additionally log issues to get the pokedex/trainer card/PC box work, log an issue for each

## Grill notes (2026-12-20)

### Decisions
- **Two-screen DS-style split:**
  - **Bottom screen (213×160):** Interactive workspace — rebuilt 6×5 Box grid, wallpaper, box header, cursor/hand + held Pokémon, context popups (Move/Summary/Release/Mark/etc.), and the sliding **Party tray** (sliding over the left edge of the box grid during Deposit/Withdraw/Move Pokémon so the cursor/hand never jumps screens).
  - **Top screen:** Expanded **Selected Pokémon inspector** (front sprite, name, level, gender, types, ability, nature, held item, moves/markings — plus compact party overview when nothing is selected), using 100% ROM art/text.
- **Summary transition:** Selecting Summary from PC Box transitions cleanly to the rebuilt Summary screen (`2026-12-20-rebuild-mirrored-menus-as-bottom-screens.md`).
- **Modes & games:** Cover Withdraw, Deposit, Move Pokémon, and Move Items (Emerald) across FireRed, LeafGreen, and Emerald (strictly read-only against GBA memory).

### Implementation pointers
- Shares the custom top-screen painter hook in `core/libretro/frontend_run.c` introduced for the DS-style Pokédex.
- Read `gStorage` (`sStorage` pointer) state, current box, cursor/hand position, held Pokémon, party tray open state, and box wallpapers from RAM per release (FR 1.1, LG 1.1, Emerald from `pokefirered`/`pokeemerald`).
- Add unit tests, reference PNGs in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald (including Deposit, Withdraw, Move Pokémon, and Move Items).
