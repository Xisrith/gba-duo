# duoboy Project Guide

## Git workflow

- **Every agent works on its own branch in its own git worktree** (one idea, bug or task per thread), branched from the current integration branch. Never edit files in the user's main checkout or in another agent's worktree.
- **Commit freely on your own branch.** Do not wait for the user: commit each verified step (it builds and its tests pass), with a message that says what changed and why.
- **Never commit to `main`, to an integration branch, or to another agent's branch.** Never rewrite history that is not yours (no force push, no rebase or reset of shared branches).
- **Merging and pushing stay with the user.** Only merge into an integration branch or run `git push` when the user explicitly asks.
- An orchestrating agent may let its own sub-agents commit to its branch in its worktree, one at a time.

## Hard safety rules

- **Never write to GBA game memory.** The Gen III frontend is strictly read-only.
- **Never touch the LeafGreen saves on the Retroid.** The user's real playthrough is in duoboy's storage (`com.xisrith.duoboy.dev`, `files/saves/Pokemon - LeafGreen Version (USA, Europe) (Rev 1).sav` and the `.ss` beside it in `files/states`); the old app `com.khumam.gbaduo.dev` still holds the original it was copied from (`leafgreen [BPGE-DAFFECEC]`). Test on FireRed and Emerald only.
- **Keep duoboy's data on the Retroid.** Install with `adb install -r`. `adb uninstall` and `pm clear` of a duoboy package delete the saves.
- **Ask before touching the Retroid** unless the user already confirmed it's free in this thread — `adb install` and `am force-stop` close the running game.

## Project skills (`.agents/skills/`)

Load these before starting work:

- `gba-duo-dev` — Code map of `core/` and `android/`, the pixel invariants, and the build and test commands.
- `retroid-device-test` — Device lock (`D:\projects\gba-duo-research\coord\device.lock`), installing and launching duoboy over ADB, and screenshots of both displays.
- `quick-feature` — One idea per thread: build and test without the device, park cleanly until it is free.
