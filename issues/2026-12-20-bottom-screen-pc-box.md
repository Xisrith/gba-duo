# Rebuild PC Box (Pokémon Storage System) as a bottom screen

Date: 2026-12-20

Rebuild the in-game PC Box / Pokémon Storage System as a native 213×160 bottom-screen interface for Pokémon FireRed, LeafGreen, and Emerald while holding the overworld on the top screen, using the game's own ROM art, box wallpapers, Pokémon icons, fonts, and palettes (strictly read-only against GBA memory).

## Scope

- Detect Pokémon Storage System callbacks (Withdraw, Deposit, Move Pokémon, Move Items in Emerald, and transitions to/from Summary screen) per release (FireRed 1.1, LeafGreen 1.1, Emerald) and hold the top screen cleanly while open.
- Rebuild the storage grid (box header, wallpaper, 6×5 Pokémon grid, party tray, cursor/hand + held Pokémon, selected Pokémon info strip, and context popups like Move/Summary/Release/Mark) at the native 213×160 canvas without 240×160 mirroring.
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.

## Original note

additionally log issues to get the pokedex/trainer card/PC box work, log an issue for each
