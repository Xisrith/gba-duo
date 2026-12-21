# Animate Pokémon sprites on bottom party overworld screen

Date: 2026-12-18

Animate the Pokémon party sprites displayed on the bottom screen during overworld exploration instead of rendering them statically.

## Original note

animate Pokemon sprites on bottom party overworld screen

## Grill notes (2026-12-20)

### Current state
`PartyReader_readIdle()` (`core/gen3/party/PartyState.c`) calls `defaultIcon(art, i, false)`, locking every overworld party icon to frame `0`. `PartyArt_icon()` already loads both 32×32 4bpp animation frames (`ICON_BYTES = 0x400`) from the ROM.

### Decisions
- **Animation rules:** Match Gen III's real party menu (`sMonIconAnimCmds`) — toggle each Pokémon icon between its 2 ROM frames at HP-based speeds:
  - Green HP (> 50%): fast (8 frames per toggle)
  - Yellow HP (20%–50%): medium (16 frames per toggle)
  - Red HP (< 20%): slow (32 frames per toggle)
  - Fainted (0 HP) or Egg: static (frame 0)
- **Phase:** Synced to the game's frame counter in lockstep (no artificial per-slot stagger), matching the GBA party menu.
- **Games:** FireRed, LeafGreen, and Emerald.

### Implementation pointers
- Drive `slot->icon.frame` (0 or 1) in `PartyReader_readIdle()` from `PartyReader_frame(r, snapshot)` (or `gMain.vblankCounter1`) using the slot's HP ratio and egg flag.
- Make sure `PartyScreen_renderIdle()`'s `viewDiffers` check notices `icon.frame` changes (verify `SpriteView` equality includes `frame`) so redraws only fire when an icon actually toggles frame, keeping idle CPU cheap.
- Update idle party tests (`core/tests/gen3/`) to cover frame-toggling at different HP thresholds and fainted/egg slots.
