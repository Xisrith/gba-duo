/* Gen3MenusPartyTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3MenusPartyTest.kt translated. */
#include "t.h"

#include "Gen3Game.h"
#include "kotlin.h"

/** The party menu and the summary in each release's mirrored screens (values traced in a headless mGBA). */

/* Gen3Game.detect(code, revision)!! */
static const struct Gen3Game* game(const char* code, int32_t revision) {
	const struct Gen3Game* g = Gen3Game_detect(code, revision);
	if (!g) {
		FAIL("Gen3Game.detect(\"%s\", %d) is null", code, (int) revision);
	}
	return g;
}

/* menus!! */
static const struct Gen3Menus* menus(const struct Gen3Game* g) {
	if (!g->menus) {
		FAIL("%s: menus is null", g->name);
	}
	return g->menus;
}

/** Party menu running, summary running, and the battle's way back (CB2_ReshowBattleScreenAfterMenu). */
struct Release {
	const char* code;
	int32_t revision;
	int64_t party;
	int64_t summary;
	int64_t reshow;
};

static const struct Release releases[] = {
	{ "BPRE", 1, .party = 0x0811EC19, .summary = 0x08137F61, .reshow = 0x080777FD },
	{ "BPGE", 1, .party = 0x0811EBF1, .summary = 0x08137F39, .reshow = 0x080777FD },
	{ "BPEE", 0, .party = 0x081B01B1, .summary = 0x081BFAB5, .reshow = 0x080A933D },
};

#define RELEASES (sizeof(releases) / sizeof(releases[0]))

TEST(thePartyMenuAndTheSummaryAreMirrored) {
	for (size_t i = 0; i < RELEASES; ++i) {
		const struct Release* r = &releases[i];
		t_context("%s", r->code);
		const struct MenuScreens* callbacks = &menus(game(r->code, r->revision))->screens;
		int32_t padding = 0;
		ASSERT_TRUE(MenuScreens_callbacksGet(callbacks, r->party, &padding)); /* callbacks[r.party] is not null */
		ASSERT_EQ_INT(19, padding);
		ASSERT_TRUE(MenuScreens_callbacksGet(callbacks, r->summary, NULL));
	}
}

TEST(theBattleSceneAndItsWayBackAreNot) {
	for (size_t i = 0; i < RELEASES; ++i) {
		const struct Release* r = &releases[i];
		t_context("%s", r->code);
		const struct Gen3Game* g = game(r->code, r->revision);
		const struct MenuScreens* callbacks = &menus(g)->screens;
		ASSERT_FALSE(MenuScreens_callbacksGet(callbacks, g->battleMainCb2, NULL));
		ASSERT_FALSE(MenuScreens_callbacksGet(callbacks, menus(g)->overworldCb2, NULL));
		ASSERT_FALSE(MenuScreens_callbacksGet(callbacks, r->reshow, NULL));
	}
}

TEST(choosingAPokemonInBattleHoldsTheTop) {
	for (size_t i = 0; i < RELEASES; ++i) {
		const struct Release* r = &releases[i];
		t_context("%s", r->code);
		const struct MenuScreens* screens = &menus(game(r->code, r->revision))->screens;
		ASSERT_TRUE(kt_contains_i32(screens->battleCommands, screens->battleCommandsSize, 22));
	}
}

TEST(everyPartyStepIsAThumbCallback) {
	for (size_t i = 0; i < RELEASES; ++i) {
		const struct Release* r = &releases[i];
		t_context("%s", r->code);
		const struct MenuScreens* screens = &menus(game(r->code, r->revision))->screens;
		for (int32_t k = 0; k < screens->callbacksSize; ++k) {
			ASSERT_EQ_INT(1, screens->callbacks[k].key & 1);
		}
	}
}
