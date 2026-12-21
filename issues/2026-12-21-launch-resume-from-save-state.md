# Launch or resume from save state (APK UI + frontend launch param)

Date: 2026-12-21

Allow starting a game directly into its saved state, both from duoboy's own ROM list UI and from external Android launchers/frontends (such as Cocoon / GammaOS shell, ES-DE, Daijisho).

## Desired behavior

### 1. In-app ROM list UI (`MainActivity.java`)
- When picking a game in the file list:
  - If a save state exists (`files/states/<ROM name without .gba>.ss`), show a compact popup/prompt with **Resume** (boot and immediately load the save state) and **Launch** (cold boot from in-game `.sav` as today).
  - If no save state exists for that ROM, launch directly as today.
  - D-pad / A / B navigable (consistent with the rest of the controller-driven shell).

### 2. Frontend launch intent parameter (`Launch.java`, `MainActivity.java`, `main.c`)
- Support a release-build launch intent extra so external frontends can request launching directly from a save state (not gated behind `DebugExtras`):
  - e.g. boolean extra `resume` (`--ez resume true`) to auto-load the game's default `files/states/<ROM>.ss` if present, and/or string extra `state` (`--es state <path-or-name>`) to load a specific `.ss` file.
  - Gracefully fall back to normal cold boot if the requested state file does not exist or fails to load.
- Keep `DebugExtras` working for scripted device tests (`--es state`, `--es keys`, `--ei frames`, etc.) without breaking existing test commands.

## Relevant files

- `android/app/src/main/java/com/xisrith/duoboy/MainActivity.java` (ROM list click handler, `play()`, `stateFile`)
- `android/app/src/main/java/com/xisrith/duoboy/Launch.java` (intent parameter parsing)
- `android/app/src/main/c/main.c` (initial state load on start, currently only via debug extra hook)

## Original note

> smaller feature: ability to launch from save state, in the APK UI this is like clicking a game and then getting a popup to launch or resume, but it also needs to be something that can be passed in as a launch param for frontends

## Grill notes (2026-12-21)

### Decisions
- **Separate auto-resume slot:** Auto-save state on Quit and Home/background into a dedicated slot (`files/states/<ROM>.auto.ss`), keeping the manual Save state (`files/states/<ROM>.ss`) completely separate and untouched.
- **APK ROM list UI:** Clicking a game when `<ROM>.auto.ss` exists opens a compact **Resume / Launch** popup (Resume loads `<ROM>.auto.ss`; Launch cold-boots from `.sav` without deleting either state). If no `.auto.ss` exists, launch directly.
- **Frontend launch intent contract (release + debug):** Explicit opt-in:
  - `--ez resume true` loads `<ROM>.auto.ss` if present, gracefully falling back to cold boot if missing/unreadable.
  - `--es state <path|name>` loads a specific `.ss` file (available in release builds too, without breaking `DebugExtras`).

