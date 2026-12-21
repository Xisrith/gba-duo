# Bring Pokémon Ruby and Sapphire to parity with Emerald

Date: 2026-12-20

> **Sequencing constraint:** This is the **last** feature work to do. Do **not** start this issue until **all other feature issues** (battle UI, menus, overworld/title widening, Pokédex, Trainer Card, PC Box, etc.) are complete on FireRed, LeafGreen, and Emerald so we only port the final, settled feature set once.

## Scope

Today Ruby and Sapphire only get a live battle text band on the bottom screen (`BattleScreen_composeLive`). Bring both Ruby and Sapphire (all supported US revisions) to full feature parity with Emerald:

- Map ROM/RAM addresses, UI assets, fonts, palettes, menu callbacks, and battle/overworld symbols from `pokeruby` (Ruby/Sapphire decomp).
- Full rebuilt battle UI (text box, action/move buttons, Yes/No prompts, level-up panel, transitions, widened top battle scene, animating top battle loop).
- Full rebuilt bottom-screen menus (Bag, Party, Summary, Pokéblock Case, Pokédex, Trainer Card, PC Box) and overworld idle party screen.
- Widened 284×160 top screen for overworld, title screen, and main menu.
- Reference picture tests and `duo-run` walks covering Ruby and Sapphire.

## Original note

log an issue to bring ruby/sapphire to parity with emerald, it will be the last thing we do though and make a note in the issue that it should wait for all other feature issues to be complete

## Grill notes (2026-12-20)

### Decisions
- **Sequencing:** Strictly the **last** feature issue — wait until all other feature issues (including Pokédex, Trainer Card, PC Box, mirrored-menu rebuilds, and overworld/title widening) are complete on FireRed, LeafGreen, and Emerald.
- **Target ROM revisions:** **USA Rev 2 (v1.2)** for both Ruby and Sapphire (matching local ROMs `Pokemon - Ruby Version (USA, Europe) (Rev 2).gba` and `Pokemon - Sapphire Version (USA, Europe) (Rev 2).gba`, testable with `duo-run` and on Retroid, matching how FR/LG target Rev 1).
- **Cleanup:** Once Ruby and Sapphire have full rebuilt battle UI, delete the legacy `BattleScreen_composeLive` / `Gen3BattleLayout_live` fallback path (per `gba-duo-dev`'s "Delete dead code cleanly" rule).

### Implementation pointers
- Extract Rev 2 symbol addresses for Ruby (`AXVE` rev 2) and Sapphire (`AXPE` rev 2) from `pokeruby` (`pokeruby_rev2.map` / `pokesapphire_rev2.map`).
- Note Ruby/Sapphire's UI differences vs Emerald (e.g., Party menu uses the older Ruby/Sapphire layout rather than Emerald/FRLG's redesigned party menu, Bag layout differs slightly, no Battle Frontier on Trainer Card, no Move Items in PC Box) — handle those cleanly per release.
- Add Ruby and Sapphire test saves, `GEN3_REFERENCE` PNGs, and `duo-run` walks.
