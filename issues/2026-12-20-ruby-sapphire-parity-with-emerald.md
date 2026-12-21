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
