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
