# Render switch-Pokémon prompt as stacked bottom-screen buttons

Date: 2026-12-18

Show the "will player change Pokémon" battle prompt on the bottom screen by replacing the action grid with two stacked wide buttons ("Yes" over "No") instead of a system popup dialog. Consider using fuller labels like "Swap out (<Pokémon>)" and "Keep (<Pokémon>)" to make use of the available width.

## Original note

Idea: “will player change Pokemon” prompt needs to be a dialog on the bottom but instead of using system popup dialog let’s make the grid turn into two options, a wide “yes” stacked on top of a wide “no” maybe even do “swap out (Pokemon)” or “keep (pokemon)” since we’ll have room to fill

## Grill notes (2026-12-20)

### Decisions
- **Scope:** Handle **all** in-battle Yes/No prompts (trainer switch-Pokémon prompt, "Use next Pokémon?", move-learning confirmations, etc.) uniformly across FireRed, LeafGreen, and Emerald.
- **Bottom-screen layout:** Replace the 2×2 action grid (`lowerArea`) with two stacked full-width slot-box buttons: **YES** on top, **NO** on bottom, using the ROM's own `YES` / `NO` strings (100% ROM text and slot-box art, cursor highlight matching the game's `gBattleCommunication` / Yes/No cursor).
- **Top screen:** Hold/freeze the top battle screen while Yes/No is open (same mechanism as `Gen3Battle_levelUpPopup` via `MenuMirror`'s `popup` flag) so the duplicate GBA Yes/No box drawn on rows 64..112 does not appear on top.

### Implementation pointers
- Add a `BattleMode_YES_NO` mode (or similar) to `Gen3Battle` / `BandState`, reading the active Yes/No prompt state and cursor from battle RAM (verify addresses for FR 1.1, LG 1.1, Emerald from `pokefirered`/`pokeemerald`, e.g. `HandleYesNoBattleInput` / `gBattleMainFunc` / `sYesNoCursor`).
- Add a 2-row stacked layout helper in `Gen3BattleLayout` (splitting `lowerArea` into two wide boxes with `GAP` between them) and render via `BattleButtons` with ROM `YES`/`NO` strings.
- Feed Yes/No active into `MenuMirror`'s `popup` flag in `Gen3Battle_stepMenus` so the top screen holds cleanly before the GBA draws `B_WIN_YESNO`.
- Add unit tests and a `duo-run` walk for FireRed and Emerald battle Yes/No prompts.
