# Match battle text box padding and height to original

Date: 2026-12-18

Increase the padding on the bottom-screen battle text box so its height matches the regular in-game battle text box.

## Original note

Idea give the text box in battle more padding, basically make it the same height as the regular text box in battle

## Grill notes (2026-12-20)

### Current state
`Gen3BattleLayout_topBox()` (`core/gen3/Gen3BattleLayout.c`) computes height as `borderTop + TEXT_ROWS (32) + borderBottom`: 46px in FR/LG (`border = 7`) and 42px in Emerald (`border = 5`), with 0px inner vertical padding. The original GBA battle band (`BandWindow_BAND_ROWS`) is 48px tall.

### Decisions
- **Height:** Set `topBox` total height to `BandWindow_BAND_ROWS` (48px) across FR/LG and Emerald, matching the original GBA battle text box and `Gen3BattleLayout_live`.
- **Vertical centering:** Vertically center the 32px text block inside `topBox`'s interior (adding 1px top/bottom inner padding in FR/LG and 3px top/bottom in Emerald).
- **Horizontal padding:** Keep the current 8px horizontal border/padding (`borderX = 8`) so battle messages don't wrap prematurely on the 213px canvas.
- **Lower area:** Let `Gen3BattleLayout_lowerArea` and `Gen3BattleLayout_cells` continue deriving from `topBox.bottom + GAP` automatically.

### Implementation pointers
- Update `Gen3BattleLayout_topBox()` in `core/gen3/Gen3BattleLayout.c` and center `text` vertically in `BattleScreen_compose()` (`core/gen3/BattleScreen.c`).
- Update battle layout unit tests (`core/tests/gen3/`) and regenerate affected battle reference PNGs in `GEN3_REFERENCE`.
