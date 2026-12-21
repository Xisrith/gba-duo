# Rebuild Trainer Card as a bottom screen

Date: 2026-12-20

Rebuild the in-game Trainer Card as a native 213×160 bottom-screen menu for Pokémon FireRed, LeafGreen, and Emerald while holding the overworld on the top screen, using the game's own ROM art, fonts, and palettes (strictly read-only against GBA memory).

## Scope

- Detect Trainer Card callbacks (Start menu entry, front & back flip animation/state) per release (FireRed 1.1, LeafGreen 1.1, Emerald) and hold the top screen cleanly while open.
- Rebuild both the front (name, ID, money, Pokédex count, play time, trainer sprite, star rank, gym badges) and back (Hall of Fame / link stats / stickers where applicable) at the native 213×160 canvas without 240×160 mirroring.
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.

## Original note

additionally log issues to get the pokedex/trainer card/PC box work, log an issue for each
