# Keep top battle screen animating during Bag and Party menus

Date: 2026-12-18

Explore ways to keep the top-screen battle scene animating (instead of freezing on a static frame) while the player navigates the Bag or Party menus on the bottom screen.

## Original note

somehow keep top battle screen animating while in the bag or party menus

## Grill notes (2026-12-20)

### Constraint
When Bag or Party opens in battle, the GBA switches `gMain.callback2` away from `BattleMainCB2` and overwrites VRAM/OAM, so mGBA is no longer rendering the battle scene.

### Decisions
- **Approach:** Capture a short ring buffer of the last ~16–32 top battle frames (allocated at load time to respect the no-runtime-heap-allocation invariant; ~2–4 MB RAM, or RGB565 for ~2 MB to stay friendly to the 1 GB RG DS Plus) and play it back in a loop on the top screen while `hold = true` during battle Bag/Party menus.
- **Scope:** **Battle only** (not overworld Bag/Party).
- **Recording & fallback:** Record frames into the ring buffer only during settled `BattleMode_ACTION` (when `MenuMirror.keep` is true and the battle scene is in its clean idle bob cycle). If the player opens Bag/Party before a full idle loop is captured, fall back cleanly to the current static frame hold.

### Implementation pointers
- Match the ring buffer length to Gen III's idle HP-bar / Pokémon bob cycle (~32 frames in FR/LG & Emerald) so the loop seam is invisible (or detect identical frame / ping-pong if needed).
- Implement the ring buffer inside `core/emu/picture.c` alongside `emu_hold_top` / `emu_keep_top`, resetting the buffer whenever `keep` drops or `BattleMode_ACTION` exits.
- Keep allocation inside `retro_load_game` (or static storage) so no heap allocation happens during `retro_run`.
