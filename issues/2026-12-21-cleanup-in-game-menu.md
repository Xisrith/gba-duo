# Clean up the in-game pause menu

Date: 2026-12-21

Polish the in-game menu opened with `BACK` (`MainActivity.java`: Resume, Save state, Load state, Fast-forward speed, Quit) so it looks and feels clean and intentional on-device.

## Current state

- `android/app/src/main/java/com/xisrith/duoboy/MainActivity.java` renders a minimal text list overlay (`MENU = {"Resume", "Save state", "Load state", "Fast-forward speed: %dx", "Quit"}`).
- Minimal visual hierarchy, spacing, focus indicator, and feedback (e.g. whether a save state exists before Load state, clearer confirmation on Save/Load, cleaner visual framing over the paused game).

## Scope

- Improve visual layout, typography, padding, backdrop dimming, and selection highlight for the `BACK` pause menu (still pure Android View / zero AndroidX, matching the thin APK design).
- Show clear state context (e.g. grey out or note when no save state exists for Load state, clear non-intrusive toast/status feedback on Save/Load).
- Verify crisp D-pad / A / B / Back navigation and clean return to gameplay on both top and bottom screens.

## Relevant files

- `android/app/src/main/java/com/xisrith/duoboy/MainActivity.java` (`openMenu()`, `drawMenu()`, `MENU` actions)

## Original note

> even smaller feature: clean up the in game menu with save/load and the like

## Grill notes (2026-12-21)

### Decisions
- **Presentation:** Centered dark card over dimmed top screen (pure Android `View`, zero AndroidX), showing the game name as title, a highlight pill on the active row, and a subtle inline status banner instead of Android `Toast`s.
- **Items:** Stick to the 5 core items (`Resume`, `Save state`, `Load state`, `Fast-forward speed`, `Quit`) — lean and fast to navigate.
- **Item behavior:**
  - `Load state`: greyed out when no manual `.ss` exists; shows saved timestamp when present.
  - `Fast-forward speed`: cycles `2x → 3x → 4x` inline without auto-closing the menu.
  - `Save state` / `Load state`: show confirmation in the inline status banner.

