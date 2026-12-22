/* BattleTransitionTest.c: unit tests for BattleTransition (detection, state machine, wild & trainer procedural wipes). */
#include "t.h"

#include "BattleTransition.h"
#include "Canvas.h"
#include "Gen3Game.h"
#include "Snapshot.h"

#include <string.h>

static void put8(struct T_Capture* c, int64_t addr, uint8_t v) {
	int32_t at = Snapshot_ramOffset(addr);
	ASSERT_TRUE(at >= 0);
	c->bytes[at] = v;
}

static void put16(struct T_Capture* c, int64_t addr, int16_t v) {
	int32_t at = Snapshot_ramOffset(addr);
	ASSERT_TRUE(at >= 0);
	c->bytes[at] = (uint8_t) ((uint16_t) v & 0xFFu);
	c->bytes[at + 1] = (uint8_t) (((uint16_t) v >> 8) & 0xFFu);
}

static void put32(struct T_Capture* c, int64_t addr, uint32_t v) {
	int32_t at = Snapshot_ramOffset(addr);
	ASSERT_TRUE(at >= 0);
	c->bytes[at] = (uint8_t) (v & 0xFFu);
	c->bytes[at + 1] = (uint8_t) ((v >> 8) & 0xFFu);
	c->bytes[at + 2] = (uint8_t) ((v >> 16) & 0xFFu);
	c->bytes[at + 3] = (uint8_t) ((v >> 24) & 0xFFu);
}

static void setTask(struct T_Capture* c, const struct Gen3BattleTransition* cfg, int32_t slot, bool active,
                    int64_t func, int16_t state, int16_t transitionId) {
	int64_t base = cfg->tasks + (int64_t) slot * 0x28;
	put32(c, base, (uint32_t) func);
	put8(c, base + 4, active ? 1 : 0);
	put16(c, base + 8, state);
	put16(c, base + 10, transitionId);
}

TEST(releaseTablesPopulated) {
	const struct Gen3Game* fr = Gen3Game_detect("BPRE", 1);
	const struct Gen3Game* lg = Gen3Game_detect("BPGE", 1);
	const struct Gen3Game* em = Gen3Game_detect("BPEE", 0);
	const struct Gen3Game* ru = Gen3Game_detect("AXVE", 2);
	const struct Gen3Game* sa = Gen3Game_detect("AXPE", 2);
	ASSERT_NOT_NULL(fr);
	ASSERT_NOT_NULL(lg);
	ASSERT_NOT_NULL(em);
	ASSERT_NOT_NULL(fr->battleTransition);
	ASSERT_NOT_NULL(lg->battleTransition);
	ASSERT_NOT_NULL(em->battleTransition);
	ASSERT_NOT_NULL(ru->battleTransition);
	ASSERT_NOT_NULL(sa->battleTransition);
	// Task_BattleTransitionMain, the same in both.
	ASSERT_EQ_INT((int) 0x0811AB71, (int) ru->battleTransition->transitionTask);
	ASSERT_EQ_INT((int) 0x0811AB71, (int) sa->battleTransition->transitionTask);
}

TEST(detectsWildAndTrainerTransitions) {
	const char* codes[3] = { "BPRE", "BPGE", "BPEE" };
	const int32_t revs[3] = { 1, 1, 0 };
	for (int i = 0; i < 3; ++i) {
		const struct Gen3Game* game = Gen3Game_detect(codes[i], revs[i]);
		const struct Gen3BattleTransition* cfg = game->battleTransition;
		struct T_Capture* snap = t_capture_blank();

		/* Inactive by default */
		struct BattleTransition_Probe p = BattleTransition_probe(cfg, &snap->mem);
		ASSERT_FALSE(p.active);
		ASSERT_EQ_INT(0, p.phase);
		ASSERT_FALSE(p.trainer);

		/* Inactive slot with matching func is ignored */
		setTask(snap, cfg, 4, false, cfg->transitionTask, 1, 9);
		p = BattleTransition_probe(cfg, &snap->mem);
		ASSERT_FALSE(p.active);

		/* Active Phase 1, wild */
		setTask(snap, cfg, 4, true, cfg->transitionTask, 1, 9);
		put32(snap, cfg->battleTypeFlags, 0);
		p = BattleTransition_probe(cfg, &snap->mem);
		ASSERT_TRUE(p.active);
		ASSERT_EQ_INT(1, p.phase);
		ASSERT_FALSE(p.trainer);

		/* Active Phase 2, trainer */
		setTask(snap, cfg, 4, true, cfg->transitionTask, 3, 2);
		put32(snap, cfg->battleTypeFlags, BattleTransition_FLAG_TRAINER | 0x04u);
		p = BattleTransition_probe(cfg, &snap->mem);
		ASSERT_TRUE(p.active);
		ASSERT_EQ_INT(2, p.phase);
		ASSERT_TRUE(p.trainer);
	}

	/* Null safety */
	struct BattleTransition_Probe p = BattleTransition_probe(NULL, NULL);
	ASSERT_FALSE(p.active);
}

TEST(stateMachineFullLifecycle) {
	const struct Gen3BattleTransition* cfg = Gen3Game_detect("BPRE", 1)->battleTransition;
	struct T_Capture* snap = t_capture_blank();
	struct BattleTransition bt;
	BattleTransition_init(&bt);
	ASSERT_EQ_INT(BattleTransition_IDLE, bt.stage);

	/* Starting directly inside a battle stays IDLE (does not falsely fade in mid-battle save states) */
	BattleTransition_step(&bt, cfg, &snap->mem, true);
	ASSERT_EQ_INT(BattleTransition_IDLE, bt.stage);
	ASSERT_EQ_INT(0, BattleTransition_fadeIn(&bt).level);

	/* Phase 1 starts in overworld */
	setTask(snap, cfg, 4, true, cfg->transitionTask, 1, 9);
	BattleTransition_step(&bt, cfg, &snap->mem, false);
	ASSERT_EQ_INT(BattleTransition_OUT, bt.stage);
	ASSERT_EQ_INT(1, bt.phase);
	ASSERT_FALSE(bt.trainer);

	/* Advance Phase 1 for 5 frames */
	for (int f = 0; f < 5; ++f) {
		BattleTransition_step(&bt, cfg, &snap->mem, false);
	}
	ASSERT_EQ_INT(BattleTransition_OUT, bt.stage);
	ASSERT_EQ_INT(5, bt.frame);

	/* Enter Phase 2 */
	setTask(snap, cfg, 4, true, cfg->transitionTask, 3, 9);
	BattleTransition_step(&bt, cfg, &snap->mem, false);
	ASSERT_EQ_INT(2, bt.phase);
	ASSERT_EQ_INT(0, bt.phase2Frame);

	for (int f = 0; f < BattleTransition_OUT_FRAMES + 5; ++f) {
		BattleTransition_step(&bt, cfg, &snap->mem, false);
	}
	ASSERT_EQ_INT(BattleTransition_OUT_FRAMES, bt.phase2Frame);

	/* Task finishes -> BLACK while CB2_InitBattle runs */
	setTask(snap, cfg, 4, false, cfg->transitionTask, 3, 9);
	BattleTransition_step(&bt, cfg, &snap->mem, false);
	ASSERT_EQ_INT(BattleTransition_BLACK, bt.stage);

	/* BattleMainCB2 becomes ready -> IN fade from 16 down to 0 */
	BattleTransition_step(&bt, cfg, &snap->mem, true);
	ASSERT_EQ_INT(BattleTransition_IN, bt.stage);
	ASSERT_EQ_INT(MenuFade_FULL, BattleTransition_fadeIn(&bt).level);

	int32_t prev = MenuFade_FULL;
	for (int f = 1; f < BattleTransition_IN_FRAMES; ++f) {
		BattleTransition_step(&bt, cfg, &snap->mem, true);
		ASSERT_EQ_INT(BattleTransition_IN, bt.stage);
		int32_t lvl = BattleTransition_fadeIn(&bt).level;
		ASSERT_TRUE(lvl <= prev && lvl > 0);
		prev = lvl;
	}
	BattleTransition_step(&bt, cfg, &snap->mem, true);
	ASSERT_EQ_INT(BattleTransition_IDLE, bt.stage);
	ASSERT_EQ_INT(0, BattleTransition_fadeIn(&bt).level);
}

TEST(blackTimeoutResetsToIdle) {
	const struct Gen3BattleTransition* cfg = Gen3Game_detect("BPEE", 0)->battleTransition;
	struct T_Capture* snap = t_capture_blank();
	struct BattleTransition bt;
	BattleTransition_init(&bt);

	setTask(snap, cfg, 5, true, cfg->transitionTask, 1, 8);
	BattleTransition_step(&bt, cfg, &snap->mem, false);
	setTask(snap, cfg, 5, false, cfg->transitionTask, 1, 8);
	BattleTransition_step(&bt, cfg, &snap->mem, false);
	ASSERT_EQ_INT(BattleTransition_BLACK, bt.stage);

	for (int f = 0; f < BattleTransition_BLACK_MAX; ++f) {
		BattleTransition_step(&bt, cfg, &snap->mem, false);
	}
	ASSERT_EQ_INT(BattleTransition_IDLE, bt.stage);
}

TEST(wildWipePixelsAndCompletion) {
	enum { W = 213, H = 160 };
	uint32_t* pixels = t_alloc(W * H * sizeof(uint32_t));
	struct Canvas canvas = { pixels, W, H };
	struct BattleTransition bt;
	BattleTransition_init(&bt);

	/* Phase 1 pulse dims pixels without turning them solid black */
	bt.stage = BattleTransition_OUT;
	bt.phase = 1;
	bt.frame = 8;
	bt.trainer = false;
	Canvas_drawColor(&canvas, 0xFF80C0E0u);
	BattleTransition_paint(&bt, &canvas);
	ASSERT_TRUE(pixels[0] != 0xFF80C0E0u);
	ASSERT_TRUE(pixels[0] != 0xFF000000u);

	/* Phase 2 early: alternating left/right 8px bands */
	bt.phase = 2;
	bt.phase2Frame = 12;
	Canvas_drawColor(&canvas, 0xFF80C0E0u);
	BattleTransition_paint(&bt, &canvas);
	/* Band 0 (y=0..7, even): wipes from left -> x=0 is black, x=W-1 is not black */
	ASSERT_EQ_HEX(0xFF000000u, pixels[0 * W + 0]);
	ASSERT_TRUE(pixels[0 * W + (W - 1)] != 0xFF000000u);
	/* Band 1 (y=8..15, odd): wipes from right -> x=W-1 is black, x=0 is not black */
	ASSERT_EQ_HEX(0xFF000000u, pixels[8 * W + (W - 1)]);
	ASSERT_TRUE(pixels[8 * W + 0] != 0xFF000000u);

	/* Phase 2 complete: 100% solid black */
	bt.phase2Frame = BattleTransition_OUT_FRAMES;
	Canvas_drawColor(&canvas, 0xFF80C0E0u);
	BattleTransition_paint(&bt, &canvas);
	for (int32_t i = 0; i < W * H; ++i) {
		ASSERT_EQ_HEX(0xFF000000u, pixels[i]);
	}
}

TEST(trainerWipePokeballAndBars) {
	enum { W = 213, H = 160 };
	uint32_t* pixels = t_alloc(W * H * sizeof(uint32_t));
	struct Canvas canvas = { pixels, W, H };
	struct BattleTransition bt;
	BattleTransition_init(&bt);

	/* Phase 2 mid: top/bottom bars + Poké Ball silhouette with open band & ring */
	bt.stage = BattleTransition_OUT;
	bt.phase = 2;
	bt.phase2Frame = 20;
	bt.trainer = true;
	Canvas_drawColor(&canvas, 0xFF80C0E0u);
	BattleTransition_paint(&bt, &canvas);

	int32_t cx = W / 2;
	int32_t cy = H / 2;
	/* Top and bottom black bars */
	ASSERT_EQ_HEX(0xFF000000u, pixels[0 * W + cx]);
	ASSERT_EQ_HEX(0xFF000000u, pixels[(H - 1) * W + cx]);
	/* Center Poké Ball button dot is black */
	ASSERT_EQ_HEX(0xFF000000u, pixels[cy * W + cx]);
	/* Horizontal divider slot to the side of the button is open (not black) */
	ASSERT_TRUE(pixels[cy * W + cx + 40] != 0xFF000000u);
	/* Upper hemisphere above the ring is black */
	ASSERT_EQ_HEX(0xFF000000u, pixels[(cy - 40) * W + cx]);

	/* Phase 2 complete: 100% solid black */
	bt.phase2Frame = BattleTransition_OUT_FRAMES;
	Canvas_drawColor(&canvas, 0xFF80C0E0u);
	BattleTransition_paint(&bt, &canvas);
	for (int32_t i = 0; i < W * H; ++i) {
		ASSERT_EQ_HEX(0xFF000000u, pixels[i]);
	}
}
