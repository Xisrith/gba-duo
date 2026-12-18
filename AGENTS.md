# GBADuo Project Guide

## Git workflow

- Commit and push are reserved for the user. Only run `git commit` or `git push` when the user explicitly asks.
- Work on isolated feature branches/worktrees (one idea or bug per thread) rather than piling unrelated changes into one long thread.

## Hard safety rules

- **Never write to GBA game memory.** The Gen III frontend is strictly read-only.
- **Never touch LeafGreen on the Retroid.** The user's real playthrough save lives in `com.khumam.gbaduo.dev` (`leafgreen [BPGE-DAFFECEC]`). Test on FireRed and Emerald only, and never run `push-dev.sh --saves`.
- **Ask before touching the Retroid** unless the user already confirmed it's free in this thread — `adb install` and `am force-stop` close the running game.

## Project skills (`.agents/skills/`)

Load these before starting work:

- `gba-duo-dev` — Architecture map, visual/pixel invariants, and Gradle build/test commands.
- `retroid-device-test` — Device lock (`D:\projects\gba-duo-research\coord\device.lock`), `play-dev.sh`, ADB install, and dual-screen screenshot workflow.
- `quick-feature` — Lightweight 1-idea-per-thread workflow (build + unit-test in isolation, park cleanly until the device is free).
