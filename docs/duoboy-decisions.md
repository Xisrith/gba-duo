# duoboy decisions log

Decisions the orchestrator made while working unattended (see
[duoboy-orchestrator.md](duoboy-orchestrator.md)). Newest last. Times are local PC time.

Each entry: the question, the options seen, the choice and why, and how to undo it.

---

## D1. 2026-12-19: where the brief was read from

- **Question:** the thread's own worktree is branched from `main`, which has no
  `docs/duoboy-orchestrator.md`. The file exists only on `gen3-bottom-base`.
- **Options:** (a) stop and ask; (b) read it from `gen3-bottom-base` with `git show`.
- **Chose:** (b). The brief says to branch `duoboy` from `gen3-bottom-base`, so that branch
  is where it was meant to be read.
- **Undo:** nothing to undo. The thread's worktree
  (`xisrith/configure-duoboy-orchestrator-thr_fuj4jwtgi8`) was left untouched and holds no
  work.

## D2. 2026-12-19: where the `duoboy` worktree lives

- **Question:** which folder holds the `duoboy` worktree.
- **Options:** (a) next to the thread's worktree under the bb worktrees folder on drive C:;
  (b) `D:\Projects\gba-duo-duoboy`.
- **Chose:** (b). Drive C: had 3.9 GB free at the start, too little for CMake, NDK and
  Gradle build output, and the C: path is about 95 characters long before the repo starts,
  which risks Windows path-length failures in native builds. D: had 412 GB free.
- **Undo:** `git worktree remove D:\Projects\gba-duo-duoboy` from the main checkout (the
  `duoboy` branch and its commits stay).

## D3. 2026-12-19: committing without asking

- **Question:** `main`'s `AGENTS.md` says commits are the user's; `gen3-bottom-base`'s
  `AGENTS.md` and the brief say agents commit on their own branch.
- **Options:** (a) leave everything uncommitted; (b) commit on `duoboy` only.
- **Chose:** (b). The user's instruction in the thread was to follow the brief, the brief
  asks for a commit per verified step, and `duoboy` is branched from `gen3-bottom-base`
  whose rules allow it. Nothing is merged or pushed.
- **Undo:** delete the `duoboy` branch; no other branch is changed.

## D4. 2026-12-19: mGBA submodule in the new worktree

- **Question:** the new worktree had an empty `engine/mgba`.
- **Options:** (a) clone from GitHub; (b) `git submodule update --init --reference` the
  main checkout's existing clone.
- **Chose:** (b), same pin (0.10.5, `26b7884`). No download, and it only reads the main
  checkout's objects.
- **Undo:** `git submodule deinit engine/mgba` in the `duoboy` worktree.
