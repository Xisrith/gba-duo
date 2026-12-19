---
name: quick-feature
description: Lightweight workflow for ad-hoc GBADuo ideas and bug fixes without a heavy backlog. Keeps threads small (<60K tokens), isolates code in a branch/worktree, and parks changes cleanly until the Retroid device is free.
---

# Quick Feature & Bug Fix Workflow

Use this when the user drops a 1-sentence idea or bug report instead of a formal spec.

## 1. Keep threads short and isolated

- **One idea or bug = one thread = one branch/worktree.** Do not chain unrelated features into an existing long thread.
- If a thread grows past ~80K tokens, summarize remaining state and start a fresh thread.
- Work in a dedicated branch/worktree branched from the current integration branch (e.g., `gen3-bottom-base` or `main`), never directly on `upstream/main`.

## 2. Build & verify in isolation (no device needed)

1. Read `gba-duo-dev` skill if not already loaded.
2. Inspect only the relevant `gen3/` or `screens/` files (grep first; avoid reading huge unrelated files).
3. Implement the smallest clean change + add or update a unit test when logic/memory parsing changed.
4. Run `./gradlew assembleDebug` and the Gen III + SplitGate unit tests.

## 3. Park cleanly if the Retroid is unavailable

If the user is playing or hasn't cleared the device yet:

- Stop after build + unit tests pass.
- Report in 4 short lines:
  1. **What changed** (files + brief summary)
  2. **Build & unit tests** (pass/fail)
  3. **Branch / APK path** (`app/build/outputs/apk/debug/app-debug.apk`)
  4. **Exact device test checklist** to run once the Retroid is free (FireRed & Emerald checks).

## 4. Device test & wrap up

- Once the user says the device is free, follow `retroid-device-test` (lock → install → FireRed & Emerald screenshots → release lock).
- Commit verified steps to your own branch without waiting for the user. Only merge or `git push` when the user explicitly asks (see repo `AGENTS.md`).
- After the user confirms on the device, merge into the main working branch and remove the temporary worktree/branch.
