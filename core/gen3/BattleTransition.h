/* BattleTransition.h: bottom-screen battle transition fade and themed procedural wipes (GBA pixel grid).
 *
 * Strictly read-only against GBA memory: watches Task_BattleTransition in gTasks and BATTLE_TYPE_TRAINER in
 * gBattleTypeFlags, syncing a bottom-screen transition so the overworld idle party does not sit statically during
 * the GBA's ~1.5s battle transition animation, then smoothly fading the battle UI in on battle start. */
#ifndef GEN3_BATTLE_TRANSITION_H
#define GEN3_BATTLE_TRANSITION_H

#include "Gen3Game.h"
#include "MenuFade.h"
#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

struct Canvas;

/** BATTLE_TYPE_TRAINER bit in gBattleTypeFlags. */
#define BattleTransition_FLAG_TRAINER 0x0008u

/** Phase 2 wipe duration in frames (reaches 100% black slightly before the GBA's ~45-55 frame Phase 2 ends). */
#define BattleTransition_OUT_FRAMES 40

/** Battle UI fade-in duration in frames after entering BattleMainCB2 (~0.33s smooth fade from black). */
#define BattleTransition_IN_FRAMES 20

/** Safety cap on frames spent waiting in BLACK between Task_BattleTransition ending and BattleMainCB2 starting. */
#define BattleTransition_BLACK_MAX 90

enum BattleTransition_Stage {
	BattleTransition_IDLE,
	BattleTransition_OUT,
	BattleTransition_BLACK,
	BattleTransition_IN,
};

/** One snapshot's read-only observation of Task_BattleTransition and gBattleTypeFlags. */
struct BattleTransition_Probe {
	bool active;
	/** 0 when inactive, 1 during Phase 1 (flash/blink intro), 2 during Phase 2 (wipe to black). */
	int32_t phase;
	/** True when BATTLE_TYPE_TRAINER is set in gBattleTypeFlags. */
	bool trainer;
};

struct BattleTransition {
	enum BattleTransition_Stage stage;
	/** Frames elapsed since Task_BattleTransition started (used for Phase 1 pulse). */
	int32_t frame;
	/** 1 during Phase 1, 2 during Phase 2. */
	int32_t phase;
	/** Frames elapsed in Phase 2 (0..BattleTransition_OUT_FRAMES). */
	int32_t phase2Frame;
	/** Frames spent in BLACK waiting for BattleMainCB2. */
	int32_t blackFrames;
	/** Frames elapsed in IN (0..BattleTransition_IN_FRAMES). */
	int32_t inFrame;
	/** Latched trainer flag for the current transition. */
	bool trainer;
};

void BattleTransition_init(struct BattleTransition* t);

/** Read-only probe of Task_BattleTransition in gTasks and gBattleTypeFlags from snapshot. */
struct BattleTransition_Probe BattleTransition_probe(const struct Gen3BattleTransition* config,
                                                     const struct Gen3Mem* snapshot);

/**
 * Advance the transition state machine by one snapshot.
 * If config or snapshot is NULL, the state is unchanged (or stays IDLE when config is NULL).
 * hasBattleState: true when the bottom screen is ready to draw the battle UI (BattleMainCB2 steady).
 */
void BattleTransition_step(struct BattleTransition* t, const struct Gen3BattleTransition* config,
                           const struct Gen3Mem* snapshot, bool hasBattleState);

/**
 * Paint the procedural GBA-pixel-grid wipe/fade overlay onto canvas during OUT or BLACK.
 * Does nothing in IDLE or IN.
 */
void BattleTransition_paint(const struct BattleTransition* t, const struct Canvas* canvas);

/** Fade level (16 -> 0, toward black) to lay over the battle UI during IN; MenuFade_CLEAR otherwise. */
struct MenuFade BattleTransition_fadeIn(const struct BattleTransition* t);

#endif
