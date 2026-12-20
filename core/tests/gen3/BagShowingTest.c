/* BagShowingTest.c: app/src/test/java/com/khumam/gbaduo/gen3/bag/BagShowingTest.kt translated. */
#include "t.h"

#include "bag/BagShowing.h"

/** When the rebuilt Bag shows and when the mirror takes over. */

TEST(aScreenTheBagOpensThroughItsExitFadeGoesToTheMirror) {
	// FR / LG TM Case: the item menu's OPEN, the Bag's exit fade, then the TM Case's own screen (a mirrored one).
	struct BagShowing s;
	BagShowing_init(&s);
	BagShowing_step(&s, BagReader_Phase_LIST, true, true);
	BagShowing_step(&s, BagReader_Phase_POPUP, true, true);
	BagShowing_step(&s, BagReader_Phase_KEEP, true, true);
	t_context("the Bag's fade: what shows stays");
	ASSERT_TRUE(s.showing);
	BagShowing_step(&s, BagReader_Phase_OTHER, false, true);
	t_context("the TM Case: the mirror");
	ASSERT_FALSE(s.showing);
	BagShowing_step(&s, BagReader_Phase_LIST, true, true);
	t_context("back on the Bag");
	ASSERT_TRUE(s.showing);
}

TEST(theWayHomeKeepsWhatShows) {
	struct BagShowing s;
	BagShowing_init(&s);
	BagShowing_step(&s, BagReader_Phase_LIST, true, true);
	BagShowing_step(&s, BagReader_Phase_KEEP, true, true);
	BagShowing_step(&s, BagReader_Phase_OTHER, false, false); // the battle or the field coming back
	ASSERT_TRUE(s.showing);
}
