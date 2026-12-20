# Fix Electric type badge color on move screen

Date: 2026-12-18

Adjust the Electric type badge color in the bottom-screen move menu so it renders as yellow rather than appearing orange.

## Original note

Log issue for: electric badge color in move screen looks more orange than yellow

## Grill notes (2026-12-20)

### Root cause
`core/gen3/Gen3Assets.c` only loads a single 16-color palette (`menuInfoPalette`, 32 bytes — `gMenuInfoElements2_Pal`) and `core/gen3/BattleButtons.c` (`typeIcon`) renders every move type icon with that one palette. In Gen III, type badges use 3 16-color palettes (`gMoveTypes_Pal` / `gMenuInfoElements1..3_Pal`) with a per-type palette index (`gTypeIconPaletteNums`), so types belonging to another palette bank (like Electric) get wrong colors (orange instead of yellow).

### Decisions
- **Fix approach:** Switch move-button type badges to load all 3 ROM type-icon palettes and look up each type's proper palette bank from the ROM (staying 100% ROM art across FireRed, LeafGreen, and Emerald — fixes Electric and any other mistinted types at once).
- **No custom color overrides:** Keep the strict "game art only, from the ROM's own tiles and palettes" invariant.

### Implementation pointers
- Update `Gen3UiAddresses` and `Gen3Assets` (`core/gen3/Gen3Assets.h`, `Gen3Assets.c`) to load all 3 type-icon palettes (48 colors / 96 bytes) and per-type palette indices for FireRed 1.1, LeafGreen 1.1, and Emerald (verify addresses from `pokefirered` / `pokeemerald`).
- Update `typeIcon()` in `core/gen3/BattleButtons.c` to index into the type's palette bank.
- Update affected move-screen reference PNGs in `GEN3_REFERENCE` and re-run `ctest` (`gen3_coverage` + battle tests).
