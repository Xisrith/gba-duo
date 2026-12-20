# duoboy

A Game Boy Advance emulator for dual-screen handhelds, with a frontend for Pokémon FireRed, LeafGreen and Emerald
that uses both screens. It is a libretro core (mGBA plus the frontend, in C) and a thin Android app around it.

The game always plays on the top screen. For Pokémon FireRed, LeafGreen and Emerald the bottom screen shows the
game's own menus rebuilt from the game's art: the battle text box, the command and move menus, the Bag, the party
and the party between battles, while the top screen keeps the battle scene or the world. Every other game plays on
the top screen with the bottom screen black.

duoboy is the rewrite of this repository's earlier Kotlin app, a fork of [GBADuo](https://github.com/khumam/gba-duo)
by khumam. The Kotlin app was removed when the rewrite reached parity on 2026-12-20; its last commit is `0afa124`.
The rewrite's spec is [docs/rewrite-spec.md](docs/rewrite-spec.md) and the choices made along the way are in
[docs/duoboy-decisions.md](docs/duoboy-decisions.md).

## Devices

| Device | Status |
|---|---|
| Retroid Pocket Duo Lite (GammaOS, Android 14) | Tested, made for it (top 1920x1080, bottom 1280x960) |
| Other dual-screen Android devices | Should run on Android 11+ (arm64); the scales follow the screens |
| One-screen devices | The game plays whole on the one screen |
| Anbernic RG DS Plus (Linux) | Planned: the core is built for it by the rg-sp launcher ([docs/rg-sp-dual-screen-handoff.md](docs/rg-sp-dual-screen-handoff.md)) |

## How the two screens work

- **One pixel size.** The top screen shows the game at its own shape, as tall as the screen (6.75x on the Duo Lite).
  The bottom screen draws with whole-number pixels chosen so that one game pixel is the same physical size on both
  screens (6x on the Duo Lite, a 213x160 canvas).
- **Pokémon FireRed, LeafGreen, Emerald (Gen III frontend).**
  - In battle the top shows the scene, widened to the top screen's shape; the bottom shows the message box, FIGHT /
    BAG / POKéMON / RUN and the move list, all driven by the normal buttons.
  - The Bag and the party open on the bottom screen while the top keeps its picture.
  - Outside battles and menus the bottom shows your party.
  - Menus that are not rebuilt yet (the summary, the Pokédex) are shown whole on the bottom screen, a little smaller.
  - Nothing is ever written to the game's memory: the frontend only reads it. The game runs unchanged.
- **Pokémon Ruby and Sapphire** keep a live battle text band on the bottom screen.
- **Every other game:** the top screen, with the bottom screen black.

## Layout

| Path | Contents |
|---|---|
| [`core/`](core/README.md) | the libretro core: mGBA behind `retro_*`, the Gen III frontend, the headless runner `duo-run`, the tests |
| [`android/`](android/README.md) | the duoboy APK: a Java shell and a C libretro frontend |
| `engine/mgba` | mGBA 0.10.5, a submodule |
| `docs/` | the spec, the decisions log, the two-screen contract shared with rg-sp |

## Build and install

No releases yet. Build from source with the submodule:

```sh
git clone --recurse-submodules https://github.com/Xisrith/gba-duo.git
```

The core's build, tests and runner are in [core/README.md](core/README.md); the APK's build, install and launch
commands are in [android/README.md](android/README.md). The app id is `com.xisrith.duoboy` (`.dev` for debug
builds).

**No games are included.** Use your own legally dumped ROMs. Opened on its own, the app lists the `.gba` files of
`/storage/emulated/0/ROMs/gba`; a launcher can also start it with a game.

## In the app

| Button | Does |
|---|---|
| D-pad, A, B, L1, R1, Start, Select | the GBA's buttons |
| R2 (hold) | fast-forward at the menu's speed (2x, 3x, 4x) |
| BACK | the menu: Resume, Save state, Load state, Fast-forward speed, Quit |

- **In-game saves** are kept in the app's storage, or in a folder you choose in the file list's first row.
- **Save states:** one per game.
- GBA color correction is always on. There are no other settings.

## Privacy

No accounts, ads or analytics, and no network access at all. Your games and saves never leave your device.

<details>
<summary><strong>AI tooling note</strong></summary>

This project is developed with AI-assisted tools (Claude Code) for code, research and documentation. Changes are
reviewed and tested on the device before they are kept.

</details>

## Credits

- [GBADuo](https://github.com/khumam/gba-duo) by khumam: the app the earlier Kotlin version was forked from, GPL-3.
- [mGBA](https://mgba.io) by Vicki Pfau (endrift) and contributors runs the games (MPL 2.0; source in
  [`engine/mgba`](https://github.com/mgba-emu/mgba)).
- The Gen III frontend's memory addresses and data layouts come from the [pret](https://github.com/pret)
  decompilations of Pokémon FireRed, LeafGreen, Emerald, Ruby and Sapphire.

## License

duoboy is free software under the [GNU GPL v3](LICENSE): you can share and change it, and anything built from it must
stay open source under the same license. It keeps upstream's license and copyright notices.

duoboy is a fan project, not affiliated with or endorsed by Nintendo, Game Freak, Creatures or The Pokémon Company.
Pokémon and all related names are trademarks of their respective owners; Game Boy Advance is a trademark of
Nintendo. No games, BIOS or game art are included: the bottom screen's art is read from your own ROM at run time. Use
your own legally dumped ROMs.
