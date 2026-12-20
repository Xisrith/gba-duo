# Fix L/R help screen locking input while top screen is frozen

Date: 2026-12-18

When the top screen is frozen while input is routed to the bottom screen (e.g., FireRed/LeafGreen menus), pressing L or R triggers the in-game Help system invisibly behind the frozen top screen, leaving the bottom screen unable to receive input. Prevent or handle L/R help activation so the UI does not soft-lock.

## Original note

Idea: bug where pressing L/R when the top screen is frozen to give input to bottom screen causes help info to “appear” but it doesn’t appear cause top screen is frozen and then bottom screen can’t get input

## Grill notes (2026-12-20)

### Root cause
In FireRed/LeafGreen, pressing L or R invokes the Help System inside `AgbMain` before `gMain.callback2`, leaving `gMain.callback2` unchanged (e.g., `CB2_BagMenuRun`, `CB2_UpdatePartyMenu`, `BattleMainCB2`). Because `MenuMirror` only watches `callback2` and fade/menu flags, the top screen stays frozen (`hold = true`) and the bottom screen keeps rendering the previous menu while the game awaits Help System input on the hidden GBA frame.

### Decisions
- **Behavior in frozen-top menus (Bag, Party, mirrored menus):** Detect when the FireRed/LeafGreen Help System is active (read-only via `Gen3Mem`) and mirror the Help System frame onto the bottom screen while keeping the top screen frozen (`hold = true`). Return to the previous screen once Help closes.
- **Behavior in battle:** Same — freeze the top battle scene and mirror Help on the bottom screen (avoids cropping/widening Help on the split top screen).
- **Behavior in overworld:** Same — freeze the overworld on the top screen and mirror Help on the bottom screen for full consistency across all game states.
- **Scope:** FireRed and LeafGreen only (Emerald has no L/R Help System). Strictly read-only against GBA memory.

### Implementation pointers
- Find the FireRed/LeafGreen Rev 1 RAM symbol(s) for active Help System state from `pokefirered` (e.g. `gHelpSystemEnabled` / `sHelpSystemState` / `gHelpSystemState`).
- Surface Help-active in `Gen3Battle_stepMenus` / `MenuMirror` (and bypass rebuilt Bag/Party painters in `Gen3Bottom.c` `renderMirror` while Help is active so the mirrored Help frame renders instead of Bag/Party).
- Add a `duo-run` walk / test pressing L/R in FireRed (overworld, battle, and Bag/Party) and verifying Help renders on bottom and closes cleanly.
