# Rebuild Pokédex as a bottom screen

Date: 2026-12-20

Rebuild the in-game Pokédex as a native 213×160 bottom-screen menu for Pokémon FireRed, LeafGreen, and Emerald while holding the overworld on the top screen, using the game's own ROM art, sprites, fonts, and palettes (strictly read-only against GBA memory).

## Scope

- Detect Pokédex callbacks (`CB2_Pokedex` / Start menu entry) per release (FireRed 1.1, LeafGreen 1.1, Emerald) and hold the top screen cleanly while the Pokédex is open.
- Rebuild the Pokédex views at the bottom screen's native 213×160 canvas (no 240×160 mirroring, adapted horizontally to 213px like Bag and Party):
  - Main list / category view (seen/caught counts, cursor, scrolling list, Pokémon preview).
  - Entry info page (description, species, height/weight, sprite, footprint).
  - Area / Cry / Size sub-screens (and Search/Filter UI).
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.

## Original note

additionally log issues to get the pokedex/trainer card/PC box work, log an issue for each

## Grill notes (2026-12-20)

### Decisions
- **Two-screen DS-style split:**
  - **List / Category / Search views:** Bottom screen (213×160) renders the rebuilt scrolling Pokémon list, seen/caught counters, categories, and Search controls; Top screen renders a live preview of the currently highlighted Pokémon (front sprite, Dex #, name, species, height/weight, Pokédex entry — respecting seen/caught flags so unseen entries show `?`/placeholder and seen-only entries hide the description, using 100% ROM art/text).
  - **Entry / Area / Cry / Size sub-screens:** Top screen shows the GBA's own live Entry / Area map / Cry / Size screen; Bottom screen shows the dimmed Pokédex list or a tab bar (`INFO` / `AREA` / `CRY` / `SIZE`) reflecting the active sub-screen.
- **Games:** FireRed, LeafGreen, and Emerald (strictly read-only against GBA memory).

### Implementation pointers
- Note that custom top-screen rendering (during Pokédex list preview) will need a clean top-screen painter hook in `core/libretro/frontend_run.c` (similar to how `battle_top.c` overrides the top frame in `core/emu/`).
- Read Pokédex list state, cursor, active category/search, and `gSaveBlock2` seen/caught bitfields from RAM (verify addresses for FR 1.1, LG 1.1, Emerald from `pokefirered`/`pokeemerald`).
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.
