/* PartyPolicyTest.c: app/src/test/java/com/khumam/gbaduo/gen3/party/PartyPolicyTest.kt translated. */
#include "t.h"

#include "party/PartyState.h"

#define DRAW PartyAction_DRAW
#define FILL PartyAction_FILL
#define MIRROR PartyAction_MIRROR

/** The bottom screen's choice for each step of the ways in and out of the party menu (as traced in the harness). */

/** One mirror session, snapshot by snapshot, the way PartyScreen keeps its two flags. */
struct Session {
	bool showing;
	bool involved;
};

/* fun step(mode, scene, fade = 0): C: fade given by every caller */
static enum PartyAction step(struct Session* s, enum PartyMode mode, struct PartyScene scene, int32_t fade) {
	if (mode != PartyMode_NONE || scene.inMenu) {
		s->involved = true;
	}
	enum PartyAction a = PartyPolicy_decide(mode, scene, s->showing, s->involved, fade);
	s->showing = a == DRAW;
	return a;
}

static const struct PartyScene menu = { .inMenu = true };
static const struct PartyScene elsewhere = { .inMenu = false };
static const struct PartyScene home = { .inMenu = false, .home = true };

TEST(fromTheBattleAndBackWithB) {
	struct Session s = { false, false };
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 16)); // the setup, black: drawn faded all the way
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 8)); // fading in
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 0)); // choosing
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_KEEP, menu, 6)); // B: the menu fades out, as it was
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, elsewhere, 16)); // the reshow, black
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, home, 14)); // the battle fading in: the battle UI takes over
}

TEST(theActionListAndShift) {
	struct Session s = { false, false };
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 0));
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, menu, 0)); // "Do what with this PKMN?"
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 0)); // B: choosing again
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, menu, 0)); // the list again
	// SHIFT: the game's frame fades out with the list on it, then black, then home.
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_KEEP, menu, 8));
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_KEEP, menu, 16));
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, elsewhere, 16));
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, home, 12));
}

TEST(theSummaryAndBack) {
	struct Session s = { false, false };
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 0));
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, menu, 0)); // the list
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_KEEP, menu, 8)); // SUMMARY: the game's frame fading out
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, elsewhere, 16)); // the summary's setup, black
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, elsewhere, 10)); // the summary fading in, its own frame
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, elsewhere, 0));
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, elsewhere, 16)); // B: black
	ASSERT_EQ_INT(FILL, step(&s, PartyMode_NONE, menu, 16)); // back on the menu with the list, its setup
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, menu, 8)); // the list fading in
	ASSERT_EQ_INT(DRAW, step(&s, PartyMode_SHOW, menu, 0)); // B: choosing
}

TEST(otherMenusAreLeftToTheMirror) {
	struct Session s = { false, false };
	// The Bag from the start menu: never on the party menu.
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, elsewhere, 16));
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, elsewhere, 0));
	ASSERT_EQ_INT(MIRROR, step(&s, PartyMode_NONE, home, 0));
}
