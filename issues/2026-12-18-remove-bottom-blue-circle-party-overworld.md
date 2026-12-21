# Remove bottom blue circle from Pokémon party overworld screen

Date: 2026-12-18

Remove the blue circle element shown at the bottom of the Pokémon party display on the bottom screen during overworld exploration.

## Original note

Another idea to remove the bottom blue circle from the Pokemon party overworld screen

## Grill notes (2026-12-20)

### Root cause
`PartyScreenBuilder_build()` (`core/gen3/party/PartyScreenBuilder.c`) skips `drawCancel()` and `sprite(cancelBall)` when `view->idle` is true, leaving the raw `gPartyMenuBg` background's empty blue CANCEL button pill visible in the bottom-right corner. `PartyScreenBuilder_placeholder()` already erases this exact region by copying the panel stripes from beside it (`PILL_SHIFT`).

### Decisions
- **Fix:** Extract and reuse the exact same background stripe-fill from `PartyScreenBuilder_placeholder()` whenever `view->idle` is true in `PartyScreenBuilder_build()`, seamlessly replacing the empty CANCEL pill with the panel stripes across FireRed, LeafGreen, and Emerald.
- **Slot layout:** Keep all 6 party slots in their current positions (no vertical re-centering).

### Implementation pointers
- Factor the CANCEL-pill stripe-fill loop in `core/gen3/party/PartyScreenBuilder.c` into a small helper (e.g. `eraseCancelPill`) and call it in both `PartyScreenBuilder_placeholder()` and the `view->idle` branch of `PartyScreenBuilder_build()`.
- Update idle-party reference PNGs in `GEN3_REFERENCE` and re-run `ctest`.
