/* SplitGateTest.c: app/src/test/java/com/khumam/gbaduo/emu/SplitGateTest.kt translated. */
#include "t.h"

#include "SplitGate.h"

/** game.lua's split band: steady on the screens even when a frame or two answers differently. */

/* The class's fields, made again for each test as JUnit does. */
static struct SplitGate gate;
static int32_t battle;

static void setUp(void) {
	SplitGate_init(&gate);
	battle = SplitGate_pack(112, 48);
}

TEST(packsYAndRows) {
	setUp();
	ASSERT_EQ_INT(112, SplitGate_y(battle));
	ASSERT_EQ_INT(48, SplitGate_rows(battle));
}

TEST(aBandIsTakenAfterTwoLoopsInARow) {
	setUp();
	SplitGate_step(&gate, battle);
	ASSERT_EQ_INT(SplitGate_NONE, gate.band);
	SplitGate_step(&gate, battle);
	ASSERT_EQ_INT(battle, gate.band);
}

TEST(aSingleLoopNeverSplits) {
	setUp();
	for (int it = 0; it < 5; ++it) {
		SplitGate_step(&gate, battle);
		SplitGate_step(&gate, SplitGate_NONE);
	}
	ASSERT_EQ_INT(SplitGate_NONE, gate.band);
}

TEST(aBandStaysThroughTwoOddLoopsAndGoesAfterThree) {
	setUp();
	for (int it = 0; it < 2; ++it) SplitGate_step(&gate, battle);
	for (int it = 0; it < 2; ++it) SplitGate_step(&gate, SplitGate_NONE);
	ASSERT_EQ_INT(battle, gate.band);
	SplitGate_step(&gate, battle);
	for (int it = 0; it < 2; ++it) SplitGate_step(&gate, SplitGate_NONE);
	ASSERT_EQ_INT(battle, gate.band); // the streak started over
	SplitGate_step(&gate, SplitGate_NONE);
	ASSERT_EQ_INT(SplitGate_NONE, gate.band);
}

TEST(anotherBandReplacesItAfterThreeLoops) {
	setUp();
	int32_t other = SplitGate_pack(120, 40);
	for (int it = 0; it < 2; ++it) SplitGate_step(&gate, battle);
	for (int it = 0; it < 3; ++it) SplitGate_step(&gate, other);
	ASSERT_EQ_INT(other, gate.band);
}

TEST(resetDropsTheBand) {
	setUp();
	for (int it = 0; it < 2; ++it) SplitGate_step(&gate, battle);
	SplitGate_reset(&gate);
	ASSERT_EQ_INT(SplitGate_NONE, gate.band);
}
