/* FrontendsTest.c: translated from app/src/test/java/com/khumam/gbaduo/frontend/FrontendsTest.kt, all four tests.
 *
 * C: LoadedGame's read8 and read32 ({ 0 }, { 0L }) are a zeroed memory with no ROM; topOnly is the ScreenProfile of
 * the Kotlin's, made by ScreenProfile_init. withoutABottomScreenAGenIIIGameStaysWholeOnTheTop: the Kotlin's comment
 * says no art is read until a bottom screen comes; the C reads it in start (Gen3Frontend.h), here from no ROM, so there
 * is none, and nothing reaches the core either way. */
#include "t.h"

#include "Frontends.h"
#include "Gen3Frontend.h"
#include "ScreenProfile.h"
#include "SplitGate.h"
#include "plain/PlainFrontend.h"

#include <string.h>

static struct LoadedGame game(const char* code, int32_t revision) {
	struct LoadedGame g;
	memset(&g, 0, sizeof(g));
	memcpy(g.gameCode, code, strlen(code) < 4 ? strlen(code) : 4);
	g.revision = revision;
	g.mem = &t_capture_blank()->mem;
	return g;
}

static struct ScreenProfile topOnly(void) {
	struct ScreenInfo top = { 0, 1920, 1080, 320.0f, 320.0f, 60.0f };
	struct ScreenProfile profile;
	ScreenProfile_init(&profile, &top, NULL, NULL);
	return profile;
}

TEST(aKnownGenIIIReleaseGetsTheGenIIIFrontend) {
	static const struct {
		const char* code;
		int32_t revision;
	} releases[] = { { "BPRE", 1 }, { "BPGE", 1 }, { "BPEE", 0 }, { "AXVE", 2 }, { "AXPE", 2 } };
	for (size_t i = 0; i < sizeof(releases) / sizeof(releases[0]); ++i) {
		struct LoadedGame g = game(releases[i].code, releases[i].revision);
		struct Gen3Frontend gen3;
		t_context("%s", releases[i].code);
		ASSERT_TRUE(Frontends_forGame(&g, &gen3) == &gen3.frontend); /* is Gen3Frontend */
	}
}

TEST(everyOtherGameGetsThePlainOne) {
	struct Gen3Frontend gen3;
	struct LoadedGame fireRed10 = game("BPRE", 0);
	ASSERT_TRUE(Frontends_forGame(&fireRed10, &gen3) == &PlainFrontend); // FireRed 1.0: not mapped
	struct LoadedGame other = game("AGBJ", 0);
	ASSERT_TRUE(Frontends_forGame(&other, &gen3) == &PlainFrontend);
	struct LoadedGame gb = game("", 0);
	ASSERT_TRUE(Frontends_forGame(&gb, &gen3) == &PlainFrontend); // GB / GBC
}

TEST(withoutABottomScreenAGenIIIGameStaysWholeOnTheTop) {
	// (no art is read and no snapshot taken until a bottom screen comes: nothing here reaches the native core)
	struct LoadedGame g = game("BPRE", 1);
	struct Gen3Frontend gen3;
	const struct Frontend* frontend = Frontends_forGame(&g, &gen3);
	struct ScreenProfile screens = topOnly();
	const struct FrontendSession* session = frontend->start(frontend->self, &g, &screens);
	ASSERT_NOT_NULL(session);
	for (int i = 0; i < 3; ++i) {
		const struct TopRequest* request = session->afterFrames(session->self);
		ASSERT_EQ_INT(SplitGate_NONE, request->band);
		ASSERT_FALSE(request->hold || request->mirror || request->keepTop);
	}
	ASSERT_EQ_INT(TopFit_FIT_HEIGHT, session->topFit);
	session->screensChanged(session->self, &screens);
	session->stop(session->self);
}

TEST(plainGamesKeepThePlayersPictureSettings) {
	struct LoadedGame g = game("AGBJ", 0);
	struct ScreenProfile screens = topOnly();
	ASSERT_EQ_INT(TopFit_USER_SETTINGS, PlainFrontend.start(PlainFrontend.self, &g, &screens)->topFit);
}
