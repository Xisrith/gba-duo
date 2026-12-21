# Rebuild Trainer Card as a bottom screen

Date: 2026-12-20

Rebuild the in-game Trainer Card as a native 213×160 bottom-screen menu for Pokémon FireRed, LeafGreen, and Emerald while holding the overworld on the top screen, using the game's own ROM art, fonts, and palettes (strictly read-only against GBA memory).

## Scope

- Detect Trainer Card callbacks (Start menu entry, front & back flip animation/state) per release (FireRed 1.1, LeafGreen 1.1, Emerald) and hold the top screen cleanly while open.
- Rebuild both the front (name, ID, money, Pokédex count, play time, trainer sprite, star rank, gym badges) and back (Hall of Fame / link stats / stickers where applicable) at the native 213×160 canvas without 240×160 mirroring.
- Add unit tests, reference picture tests in `GEN3_REFERENCE`, and `duo-run` walks for FireRed and Emerald.

## Original note

additionally log issues to get the pokedex/trainer card/PC box work, log an issue for each

## Grill notes (2026-12-20)

### Decisions
- **Two-screen layout:** Show both sides of the Trainer Card simultaneously — **Front on top** and **Back on bottom** initially.
- **Flip on A:** When the player presses A to flip the card in-game, swap the two screens: Top shows the GBA's live flip animation into the **Back**, and Bottom swaps to our rebuilt 213×160 **Front** (so pressing A feels responsive and neither side is ever duplicated).
- **Art & games:** 100% ROM art, fonts, badges, trainer sprites, stickers, and palettes across FireRed, LeafGreen, and Emerald (strictly read-only against GBA memory).

### Implementation pointers
- Because the GBA renders the active side natively on the top screen, the bottom screen only needs to render the *opposite* side (Back when `sData->isShowingBack == false`, Front when `isShowingBack == true`) on the 213×160 canvas (compacted horizontally to 213px).
- Read `gTrainerCard` / `sData` state (`isShowingBack`, card color/star count, badges, stats, stickers) from RAM per release (FR 1.1, LG 1.1, Emerald).
- Add unit tests, reference PNGs in `GEN3_REFERENCE`, and `duo-run` walks covering both Front-on-top and flipped Back-on-top states.
