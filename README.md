# GBADuo (dual-screen fork)

A Game Boy Advance, Game Boy Color and Game Boy emulator for dual-screen Android handhelds, with a frontend for
Pokémon FireRed, LeafGreen and Emerald that uses both screens.

The game always plays on the top screen. For Pokémon FireRed, LeafGreen and Emerald the bottom screen shows the
game's own menus rebuilt from the game's art: the battle text box, the command and move menus, the Bag, the party
and the party between battles, while the top screen keeps the battle scene or the world. Every other game plays on
the top screen with the bottom screen black.

This is a fork of [GBADuo](https://github.com/khumam/gba-duo) by khumam. It drops upstream's companion packs, Lua
scripts and Wide view, and keeps the player, library, saves, controls, shaders and RetroAchievements. It is a
separate project now: upstream's releases and packs do not apply to it.

## Devices

| Device                   | Status                                                         |
| ------------------------ | -------------------------------------------------------------- |
| Retroid Pocket Duo Lite  | Tested, made for it (top 1920x1080, bottom 1280x960)           |
| Other dual-screen phones | Should run on Android 11+ (arm64); the bottom layout adapts    |
| One-screen devices       | The game plays on the screen; nothing is drawn anywhere else   |

## How the two screens work

- **One pixel size.** The top screen shows the game at its own shape, as tall as the screen. The bottom screen draws
  with whole-number pixels chosen so that one game pixel is the same physical size on both screens (6x on the Duo
  Lite, a 213x160 canvas). The size is measured from both displays; **Settings > Screens > Bottom pixel size** can
  override it.
- **Pokémon FireRed, LeafGreen, Emerald (Gen III frontend).**
  - In battle the top shows the scene, widened to the top screen's shape; the bottom shows the message box (two
    lines, typed in step with the game), FIGHT / BAG / POKéMON / RUN and the move list, all driven by the normal
    buttons.
  - The Bag, the party and the summary open on the bottom screen while the top keeps its picture.
  - Outside battles and menus the bottom shows your party. Before you have a Pokémon it is black.
  - Nothing is ever written to the game's memory: the frontend only reads it. The game runs unchanged.
  - Aspect ratio and integer scaling do not apply to these games (the pixel size has to match the bottom screen).
- **Pokémon Ruby and Sapphire** keep a live battle text band on the bottom screen.
- **Every other game:** the top screen, with the bottom screen black.
- **The library:** the bottom screen is black.
- **Settings > Screens > Bottom screen: Off** leaves the second screen to Android (other apps can use it) and plays
  every game on the top screen alone.
- The bottom screen can be switched off or removed and brought back while a game runs; the game carries on and the
  frontend follows.

## Install and build

There are no releases of this fork yet. Build it from source: JDK 17, the Android SDK and NDK `27.2.12479018`, and
the submodules:

```sh
git clone --recurse-submodules https://github.com/Xisrith/gba-duo.git
cd gba-duo
./gradlew assembleRelease
```

The APK lands in `app/build/outputs/apk/release/`. The app id is still `com.khumam.gbaduo` (and `.dev` for debug
builds), so it installs over upstream's app and keeps its saves; it also means upstream's APK would replace it.

Open GBADuo and add a ROM folder. Every `.gba`, `.gbc` and `.gb` file in it (and in `.zip` archives) shows up in the
library. **No games are included.** Use your own legally dumped ROMs.

## Features

### The player (top screen)

- **Save states** - 9 slots per game, each showing when it was saved, plus the auto state.
- **In-game saves** - kept per game, next to its save states.
- **Save folder** - optionally mirror every game's saves to a folder you pick (SD card, a synced folder).
- **Fast-forward** - hold **R2**; 2x, 3x or 4x, picked in the menu.
- **Rewind** - hold **L2** to play the last ~15 seconds backwards (1x to 4x); let go to carry on from there.
- **Shaders** - Off, LCD Grid, Scanlines and Scale2x built in, plus the libretro slang shader library, downloaded on
  request (translated to OpenGL ES with glslang and SPIRV-Cross). Shaders apply to the top screen only.
- **Tilt-shift**, **color correction**, **aspect ratio** and **integer scaling** (games outside the Gen III frontend).
- **Performance overlay** - FPS, or FPS and CPU, over the game.
- **Cheats** and **RetroAchievements** (with hardcore mode).

Press **BACK** in a game for the quick menu: resume, save state, load state, fast-forward speed, rewind speed,
achievements, shader, tilt-shift, integer scaling (not for the Gen III games) and quit.

### Your saves

Each game has its own folder, named by platform and ROM checksum, so it follows the game wherever the ROM file is:

```
<platform>/<Title> [<code>-<CRC32>]/
    game.sav          the game's own save
    states/slotN.ss   save states
    settings.json     the game's own settings (shader, color)
```

They live in the app's private storage. **Settings > Save folder** keeps a copy of all of them in a folder you
choose:

- Games still play from the private copy. It's copied to the folder after each in-game save and save state, on pause
  and on quit, and newer saves already in the folder (from another device) are taken in when a game starts.
- If a save changed in both places, the newer one is kept and the other is saved next to it as
  `game.sav.conflict-<time>`. Nothing is overwritten silently.
- If the folder can't be reached, the game plays from the private copy and the folder catches up once it's back.

### Controls

These are the defaults. Change them in **Settings > Controller**.

| Button    | Game                |
| --------- | ------------------- |
| D-pad     | D-pad               |
| A / B     | A / B               |
| L1 / R1   | L / R               |
| Start     | Start               |
| Select    | Select              |
| R2 (hold) | Fast-forward        |
| L2 (hold) | Rewind              |
| BACK      | Quick menu (always) |

- **Button mapping** lists every game button and the button that presses it. A button used elsewhere swaps places.
- **Hotkeys**: quick menu, fast-forward (hold or toggle), rewind, quick save and load, next and previous slot, exit.
  Each is one button, or the hotkey button plus a button.
- Nothing on the bottom screen takes touch or focus: the controller always drives the game.

### Artwork

Every game is drawn as a cartridge with a text label. **Settings > Scraping** puts cover art on it, from an artwork
folder another launcher filled (read only) or from SteamGridDB with your own API key.

## Privacy

No accounts, ads or analytics. GBADuo only goes online when you ask it to: RetroAchievements while you're logged in,
SteamGridDB when you search or scrape artwork (game titles only), and shader or cheat downloads. Your games and saves
never leave your device, unless you pick a save folder that syncs somewhere.

<details>
<summary><strong>AI tooling note</strong></summary>

This fork is developed with AI-assisted tools (Claude Code) for code, research and documentation. Changes are
reviewed and tested on the device before they are kept.

</details>

## Credits

- [GBADuo](https://github.com/khumam/gba-duo) by khumam: the app this fork is built on (player, library, saves,
  controls, shaders, RetroAchievements), GPL-3.
- [mGBA](https://mgba.io) by Vicki Pfau (endrift) and contributors runs the games (MPL 2.0; source in
  [`engine/mgba`](https://github.com/mgba-emu/mgba)).
- [rcheevos](https://github.com/RetroAchievements/rcheevos) (MIT, in `engine/rcheevos`) for RetroAchievements.
- [glslang](https://github.com/KhronosGroup/glslang) (BSD-3 / Apache 2.0 / MIT, in `engine/glslang`) and
  [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (Apache 2.0, in `engine/spirv-cross`) translate
  libretro's slang shaders for OpenGL ES. The shaders are downloaded on request from
  [khumam/gba-duo-slang-shaders](https://github.com/khumam/gba-duo-slang-shaders), a copy of
  [libretro/slang-shaders](https://github.com/libretro/slang-shaders), each under its own license.
- The Gen III frontend's memory addresses and data layouts come from the [pret](https://github.com/pret)
  decompilations of Pokémon FireRed, LeafGreen, Emerald, Ruby and Sapphire.
- AndroidX, Material Components and Kotlin (Apache 2.0).

## License

GBADuo is free software under the [GNU GPL v3](LICENSE): you can share and change it, and anything built from it must
stay open source under the same license. This fork keeps upstream's license and copyright notices.

GBADuo is a fan project, not affiliated with or endorsed by Nintendo, Game Freak, Creatures or The Pokémon Company.
Pokémon and all related names are trademarks of their respective owners; Game Boy, Game Boy Color and Game Boy
Advance are trademarks of Nintendo. No games, BIOS or game art are included: the bottom screen's art is read from
your own ROM at run time. Use your own legally dumped ROMs.
