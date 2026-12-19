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

Deliver milestones 0 to 4 of the spec (section 10), one step at a time, including device
verification of milestone 4 on the Retroid. Then do the parts of milestone 5 you can measure
yourself (full speed, 2x fast-forward, memory, both screens correct for FireRed and Emerald)
and stop: the hands-on checklist is the user's.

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

## You are working unattended

The user is away for several hours after starting you and expects you to keep working the
whole time. **Do not stop to ask a question. Nobody will answer.**

- **When you need a decision, make the best one you can and log it.** Keep
  `docs/duoboy-decisions.md` on the `duoboy` branch: one entry per decision with the date
  and time, the question, the options you saw, what you chose and why, and how to undo it.
  Commit it as you go. The user reviews this file at the end.
- **Prefer the reversible choice** when two options are close, and say so in the log.
- **Unstick yourself.** When something fails, diagnose it, try another approach, write a
  script, read the source, search the web. A failed build, a missing tool or a flaky test
  is yours to solve.
- **You have standing permission** to run PowerShell and Node.js scripts that do not need
  administrator rights, to install tools at user level (for example MSYS2 packages, npm
  packages in a project folder), and to use `adb` in full, inside the limits below. Check
  what is installed before assuming (`node --version`, `adb devices`).
- **Never do anything that needs administrator rights.** If a route needs them, pick
  another route and log it.
- **If a step is truly blocked,** log why, park it, and carry on with every other step that
  does not depend on it. Stop only when nothing is left that you can move forward.

Limits that no decision of yours may cross, because they cannot be undone:

1. LeafGreen and the old app's packages and saves (see "The Retroid is available").
2. No merge into `gen3-bottom-base` or `main`, no push, no history rewriting.
3. On the device: no factory reset, no wipe, no flashing, no bootloader or recovery, no
   uninstalling or clearing data of any app other than duoboy's, no changes to system
   partitions or system settings beyond what a test needs and restores afterwards.
4. On this PC: nothing outside this repo's worktrees, `D:\projects\gba-duo-research` and
   your own temporary folders is modified or deleted.
5. Never write to game memory.

## Git

- Create a branch named `duoboy` from the current `gen3-bottom-base` head, in its own git
  worktree. All work happens there, never in the user's main checkout.
- Sub-agents work in that worktree and commit to `duoboy`, one sub-agent at a time.
- One commit per verified step at least; smaller commits inside a step are welcome when
  each builds.
- Never merge into `gen3-bottom-base` or `main`, and never push. Those are the user's.

## The Retroid is available

The user confirmed on 2026-12-19 that the Retroid Pocket Duo Lite is plugged in over USB and
free for duoboy testing. It is booted into **regular Android on GammaOS**, not GammaOS Nano,
so it matches the environment of all earlier device testing. `adb` is installed on this PC.

You have full `adb` access and use it without asking, inside these limits:

- **One agent on the device at a time.** Take the device lock before any `adb` command that
  changes the device and release it when done, as `.agents/skills/retroid-device-test`
  describes (`D:\projects\gba-duo-research\coord\device.lock`). Never run two device steps
  at once, and never hand the device to a sub-agent while another holds the lock.
- **Only duoboy's packages.** Install, launch and stop `com.xisrith.duoboy` and
  `com.xisrith.duoboy.dev` only. Never install over, force-stop, clear or read the saves of
  `com.khumam.gbaduo` or `com.khumam.gbaduo.dev`. The skill's release command force-stops
  the old dev app: do not run that line; stop duoboy's package instead.
- **Look before launching.** Check what is in the foreground first. If the old GBADuo app is
  there, never stop it (it may hold unsaved progress): launch duoboy on top of it, leave the
  old app alone, and log that you found it running.
- **FireRed and Emerald only.** LeafGreen is never launched, copied or touched.
- **If `adb devices` shows nothing or "unauthorized",** try the harmless fixes
  (`adb kill-server`, `adb start-server`, wait and retry). If it still fails, the device
  needs the user's hands: log it, carry on with all work that needs no device, and list the
  device checks you could not run in the final report.
- Screenshots of both displays go under `D:\projects\gba-duo-research\shots-duoboy\`,
  outside the repo.

What stays with the user: the hands-on checklist of the ship gate, and a final check that
the app launches a game from GammaOS Nano's custom system (that needs a reboot into Nano).

## How to run each step

1. Run steps one at a time, in order. They share one worktree and build on each other.
2. Brief each sub-agent as a peer who knows nothing: the goal, the exact spec sections and
   source files to read, what is already built and how to build and test it, what is out of
   scope, and what "done" means. Point at files; do not paste them.
3. Give every sub-agent the rules below, word for word.
4. When a sub-agent reports, do not trust the report. Run the build and the tests yourself
   and read the diff. A step is done only when you have seen it pass and it is committed.
5. If a step fails your check, send the same sub-agent the failing output and let it fix
   it. After three failed rounds on the same problem, stop iterating on that approach: for
   an opus step, start a fresh fable sub-agent on that step with what was tried; for a
   fable step, start a fresh fable sub-agent with a different approach. If that also fails,
   park the step as "truly blocked" (see "You are working unattended").
6. After each milestone (M0, M1, M2, M3, M4), write a short report in the thread and carry
   on with the next one without waiting. You finish at the end of your part of M5, or when
   nothing is left that you can move forward.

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
- The Retroid is used only by the agent holding the device lock, within the limits in "The
  Retroid is available". A sub-agent touches it only if its brief says it holds the lock.
  Never touch LeafGreen. Device tests use FireRed and Emerald only. Never install over
  `com.khumam.gbaduo` or `com.khumam.gbaduo.dev`; the new app is `com.xisrith.duoboy`.
- ROMs are in the folder named by `GEN3_ROMS` and captures in `GEN3_CAPTURES` (see the
  gba-duo-dev skill). No ROM, save, capture or ROM-derived picture is ever committed.
- This machine is Windows. Check which C toolchain, CMake and Android NDK are installed
  before choosing a build setup; `D:\Projects\rg-sp\README.md` documents a working MSYS2
  UCRT64 setup. Python is not available in Git Bash.
- If the spec is wrong or silent, sub-agents report it to the orchestrator instead of
  guessing; the orchestrator decides and logs it in `docs/duoboy-decisions.md`.

## What to report at each milestone

- What now works, with the exact commands to build and run it.
- The commits made, by hash.
- What you verified yourself, and what you could not verify.
- Measurements the spec asks for (resident memory, frame time, bottom-paint time).
- Any place the work departed from the spec, and any spec change you recommend.
- At M0 only: whether a save state from the existing app loaded in the new core.

## Before you start

Create the `duoboy` worktree and confirm the old app's Gen III tests can run on this machine
(the command is in the gba-duo-dev skill). They are the reference for every translation
step, so if they cannot run, getting them running is your first task.

## Final report

When you finish, end with one report for the user's review: what works and how to run it,
every commit by hash, the measurements, the device checks done and not done, every parked
step with its reason, and a pointer to `docs/duoboy-decisions.md` with the three decisions
you are least sure of named first.
