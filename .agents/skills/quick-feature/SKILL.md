---
name: quick-feature
description: Lightweight workflow for ad-hoc duoboy ideas and bug fixes without a heavy backlog. Keeps threads small (<60K tokens), isolates code in a branch/worktree, and parks changes cleanly until the Retroid device is free.
---

# Quick Feature & Bug Fix Workflow

Use this when the user drops a 1-sentence idea or bug report instead of a formal spec.

## 1. Keep threads short and isolated

- **One idea or bug = one thread = one branch/worktree.** Start a new thread for an unrelated feature.
- If a thread grows past ~80K tokens, summarize remaining state and start a fresh thread.
- Work in a dedicated branch/worktree branched from the current integration branch (e.g., `gen3-bottom-base` or `main`).

## 2. Build & verify in isolation (no device needed)

1. Read the `gba-duo-dev` skill if not already loaded.
2. Inspect only the relevant `core/gen3/`, `core/emu/` or `android/` files (grep first).
3. Implement the smallest clean change, with a test when logic or memory parsing changed: a `core/tests/gen3/*Test.c` test for a painter or reader, a `duo-run` walk in `core/tests/walks.cmake` for behaviour in the running game.
4. Build the three core presets, run `ctest` on both desktop presets, build the APK (`gba-duo-dev` has the commands).
5. Look at the changed screen: `duo-run` writes the top and bottom pictures of any frame (`core/README.md`, "Pictures of each screen").

## 3. Park cleanly if the Retroid is unavailable

If the user is playing or hasn't cleared the device yet:

- Stop after builds and tests pass.
- Report in 4 short lines:
  1. **What changed** (files + brief summary)
  2. **Builds & tests** (pass/fail)
  3. **Branch / APK path** (`android/app/build/outputs/apk/debug/app-debug.apk`)
  4. **Exact device test checklist** to run once the Retroid is free (FireRed & Emerald checks).

## 4. Device test & wrap up

- Once the user says the device is free, follow `retroid-device-test` (lock → install → FireRed & Emerald screenshots → release lock).
- Commit verified steps to your own branch without waiting for the user. Only merge or `git push` when the user explicitly asks (see repo `AGENTS.md`).
- After the user confirms on the device, merge into the main working branch and remove the temporary worktree/branch.
