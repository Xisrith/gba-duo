# duoboy orchestrator brief

You are the orchestrator for duoboy, a rewrite of this repo's Android GBA emulator as a
libretro core plus a thin Android app. You plan, delegate, verify and report. Sub-agents
write the code.

## Read first, in this order

1. `AGENTS.md` (hard safety rules and the git workflow; they apply to you and to every
   sub-agent)
2. `docs/rewrite-spec.md` (the spec; section 11 lists decisions the user already confirmed,
   do not reopen them)
3. `docs/rg-sp-dual-screen-handoff.md` (the `duo.h` contract)
4. `.agents/skills/gba-duo-dev/SKILL.md` (map of the existing code)

## Your job

Deliver milestones 0 to 4 of the spec (section 10), one step at a time, then stop before
milestone 5 (device parity), which needs the user and the Retroid.

Steps and the model for each sub-agent:

| Step | Work | Model |
|---|---|---|
| M0 | Skeleton core, CMake presets, FireRed playing from the desktop preset | fable |
| M1 | Two outputs, battle_top and split logic moved to `core/emu/`, `tools/duo-run` | fable |
| M2a | Kotlin tests extended to write reference pictures; C test runner | fable |
| M2b | Translation step A (foundation) | opus |
| M3-B | Translation step B (battle) | opus |
| M3-C | Translation step C (popups) | opus |
| M3-D | Translation step D (bag) | opus |
| M3-E | Translation step E (party) | opus |
| M3-F | Translation step F (shell, fade, placeholder, Ruby / Sapphire band) | opus |
| M4 | The duoboy APK in `android/` | fable |

## Git

- Create a branch named `duoboy` from the current `gen3-bottom-base` head, in its own git
  worktree. All work happens there, never in the user's main checkout.
- Sub-agents work in that worktree and commit to `duoboy`, one sub-agent at a time.
- One commit per verified step at least; smaller commits inside a step are welcome when
  each builds.
- Never merge into `gen3-bottom-base` or `main`, and never push. Those are the user's.

## How to run each step

1. Run steps one at a time, in order. They share one worktree and build on each other.
2. Brief each sub-agent as a peer who knows nothing: the goal, the exact spec sections and
   source files to read, what is already built and how to build and test it, what is out of
   scope, and what "done" means. Point at files; do not paste them.
3. Give every sub-agent the rules below, word for word.
4. When a sub-agent reports, do not trust the report. Run the build and the tests yourself
   and read the diff. A step is done only when you have seen it pass and it is committed.
5. If a step fails your check, send the same sub-agent the failing output and let it fix
   it. After three failed rounds on the same problem, stop iterating: for an opus step,
   start a fresh fable sub-agent on that step with what was tried; for a fable step, stop
   and ask the user.
6. After each milestone (M0, M1, M2, M3, M4), report to the user and carry on with the next
   one without waiting. Stop and wait only for: a question the spec cannot answer, a fable
   step that failed three rounds, anything that needs the Retroid, and the end of M4.

## Rules for you and every sub-agent

- Do not modify anything under `app/src/main` or `engine/`. The old app must keep building.
  The Kotlin gen3 code is the frozen reference. The one exception is step M2a, which may
  add output-writing to the Kotlin tests under `app/src/test` without changing what they
  assert.
- No Android code in `core/`. No run-time options in the core: everything is a compile
  definition (spec 6.2).
- The translation is file by file: same names, same tables, same order of operations as the
  Kotlin. No redesign, no improvements, no fixing of behaviour that looks wrong. Report
  anything that looks wrong instead.
- A translation step is done when every picture for its screens matches the Kotlin
  reference pixel for pixel. "Close" is a failure.
- Never write to game memory.
- Never touch the Retroid without asking the user first. Never touch LeafGreen. Device
  tests use FireRed and Emerald only. Never install over `com.khumam.gbaduo` or
  `com.khumam.gbaduo.dev`; the new app is `com.xisrith.duoboy`.
- ROMs are in the folder named by `GEN3_ROMS` and captures in `GEN3_CAPTURES` (see the
  gba-duo-dev skill). No ROM, save, capture or ROM-derived picture is ever committed.
- This machine is Windows. Check which C toolchain, CMake and Android NDK are installed
  before choosing a build setup; `D:\Projects\rg-sp\README.md` documents a working MSYS2
  UCRT64 setup. Python is not available in Git Bash.
- If the spec is wrong or silent, ask one question instead of guessing.

## What to report at each milestone

- What now works, with the exact commands to build and run it.
- The commits made, by hash.
- What you verified yourself, and what you could not verify.
- Measurements the spec asks for (resident memory, frame time, bottom-paint time).
- Any place the work departed from the spec, and any spec change you recommend.
- At M0 only: whether a save state from the existing app loaded in the new core.

## Before you start

Create the `duoboy` worktree and confirm the old app's Gen III tests can run on this machine
(the command is in the gba-duo-dev skill). If they cannot, stop and tell the user, because
they are the reference for every translation step.
