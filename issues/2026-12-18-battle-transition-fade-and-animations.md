# Add battle transition fade and themed animations

Date: 2026-12-18

Add a fade-to-black and reappear transition animation when entering/exiting Pokémon battles on the dual-screen frontend. As a stretch goal, use themed transition animations such as Poké Ball black bars for trainer battles and distinct transitions for wild battles.

## Original note

Idea: do a fade to black and reappear animation for battles, bonus points if we can animate it like with the pokeball black bars for trainer battles or other things for wild battles

## Grill notes (2026-12-20)

### Decisions
- **Screen scope:** Bottom screen only — leave the GBA's own battle transition animation on the top screen untouched.
- **Two-phase approach:**
  1. **Phase 1 (fade-to-black):** Detect when a battle transition starts in overworld (reading the game's `BattleTransition` task / `gBattleTransitionData` state, read-only) and smoothly fade the bottom overworld party screen to black in sync with the game's transition, then fade the battle UI in cleanly on battle start (and symmetrically on battle exit back to overworld party).
  2. **Phase 2 (stretch / themed wipes):** Add procedural GBA-pixel-grid wipes (213×160) on the bottom screen synced to the transition progress — e.g. black horizontal bars / Poké Ball silhouette wipe for trainer battles (`BATTLE_TYPE_TRAINER`), and a distinct wild-battle wipe for wild encounters.
- **Games:** FireRed, LeafGreen, and Emerald.

### Implementation pointers
- Check `gBattleTransitionData` / `Task_BattleTransition` addresses in `pokefirered` and `pokeemerald` (plus `gBattleTypeFlags` for wild vs trainer).
- Hook into `Gen3Bottom.c` alongside `MenuFade` so the bottom screen doesn't sit statically on the overworld party during the GBA's ~1–2s battle transition wipe.
