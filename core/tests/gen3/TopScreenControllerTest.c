/* TopScreenControllerTest.c: app/src/test/java/com/khumam/gbaduo/frontend/TopScreenControllerTest.kt translated. */
#include "t.h"

#include "Gen3Frontend.h"
#include "Gen3Menus.h"
#include "SplitGate.h"
#include "TopScreenController.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/**
 * The order of the core calls that keeps the top screen's changes free of a flash: a fake core (behaving as core.c does)
 * records every call, loop by loop, while a Gen III game's state goes through a battle and its menus.
 */

/** What one loop of the game shows, as the Gen III frontend reads it from game memory. */
struct Loop {
	bool scene;   /* default false */
	bool menu;    /* default false */
	bool opening; /* default false */
	bool home;    /* default true */
	bool settled; /* default true */
	bool popup;   /* default false */
};

/* Loop(...) with every field given, in the data class's order. */
static struct Loop loop(bool scene, bool menu, bool opening, bool home, bool settled, bool popup) {
	return (struct Loop) { scene, menu, opening, home, settled, popup };
}

/* The MutableList<String> the fake core logs to: one loop's calls at most (a loop makes 7 at most). */
#define LOG_MAX 16
struct Log {
	char items[LOG_MAX][32];
	int size;
};

static void log_add(struct Log* log, const char* format, ...) __attribute__((format(printf, 2, 3)));
static void log_add(struct Log* log, const char* format, ...) {
	if (log->size >= LOG_MAX) {
		FAIL("more than %d calls in one loop", LOG_MAX);
	}
	va_list args;
	va_start(args, format);
	vsnprintf(log->items[log->size++], sizeof(log->items[0]), format, args);
	va_end(args);
}

/* log.joinToString(" ") */
static const char* log_joined(const struct Log* log) {
	char joined[LOG_MAX * 33] = "";
	for (int i = 0; i < log->size; ++i) {
		if (i > 0) {
			strcat(joined, " ");
		}
		strcat(joined, log->items[i]);
	}
	return t_format("%s", joined);
}

static bool log_contains(const struct Log* log, const char* item) {
	for (int i = 0; i < log->size; ++i) {
		if (strcmp(log->items[i], item) == 0) {
			return true;
		}
	}
	return false;
}

/** core.c's split, mirror and hold, as far as the calls' answers go. */
struct FakeCore {
	struct Log* log;
	int32_t period;
	int32_t splitY;
	bool widened;
	int32_t titleMode;
	bool mirror;
	bool hold;
	struct TopScreenCore core; /* the interfaces it implements, self = the fake */
	struct TopScreenView view;
};

static void fake_setBattleTop(void* self, int32_t period, int32_t dx, int32_t dy) {
	struct FakeCore* f = self;
	f->period = period;
	log_add(f->log, "battleTop(%d,%d,%d)", (int) period, (int) dx, (int) dy);
}

static void fake_setSplit(void* self, int32_t y, int32_t h) {
	struct FakeCore* f = self;
	log_add(f->log, "split(%d,%d)", (int) y, (int) h);
	if (f->mirror || f->hold) {
		return;
	}
	if (y > 0) {
		if (f->splitY == 0) {
			f->widened = f->period > 0 && y == 112;
		}
		f->splitY = y;
	} else {
		f->splitY = 0;
		f->widened = false;
	}
}

static bool fake_splitOn(void* self) {
	struct FakeCore* f = self;
	return f->splitY > 0;
}

static void fake_setMirror(void* self, bool on) {
	struct FakeCore* f = self;
	f->mirror = on;
	log_add(f->log, "mirror(%s)", on ? "true" : "false");
}

static void fake_holdTop(void* self, bool on) {
	struct FakeCore* f = self;
	f->hold = on;
	log_add(f->log, "hold(%s)", on ? "true" : "false");
}

static void fake_keepTop(void* self) {
	struct FakeCore* f = self;
	log_add(f->log, "keep");
}

static int32_t fake_videoWidth(void* self) {
	struct FakeCore* f = self;
	return f->widened || f->titleMode != TitleTop_NONE ? 284 : 240;
}

static int32_t fake_videoHeight(void* self) {
	struct FakeCore* f = self;
	return f->widened ? 160 : f->splitY > 0 ? f->splitY : 160;
}

static void fake_setTitleTop(void* self, int32_t mode) {
	struct FakeCore* f = self;
	f->titleMode = mode;
	log_add(f->log, "titleTop(%d)", (int) mode);
}

static void fake_setVideoSize(void* self, int32_t width, int32_t height) {
	struct FakeCore* f = self;
	log_add(f->log, "size(%dx%d)", (int) width, (int) height);
}

static void fake_setAspectOverride(void* self, const enum AspectRatio* aspect) {
	struct FakeCore* f = self;
	log_add(f->log, "aspect(%s)", aspect ? AspectRatio_name(*aspect) : "null");
}

static void FakeCore_init(struct FakeCore* f, struct Log* log) {
	*f = (struct FakeCore) { .log = log };
	f->core = (struct TopScreenCore) { f, fake_setBattleTop, fake_setSplit, fake_splitOn, fake_setMirror, fake_holdTop,
	                                   fake_keepTop, fake_videoWidth, fake_videoHeight, NULL, fake_setTitleTop };
	f->view = (struct TopScreenView) { f, fake_setVideoSize, fake_setAspectOverride };
}

/* The class's fields, made again for each test as JUnit does. */
static struct Log log_; /* log (math.h has a log) */
static struct FakeCore core;
static struct TopScreenController controller;
static struct MenuMirror menus;
static struct Gen3Frontend_TopRequests requests;

static void setUp(void) {
	memset(&log_, 0, sizeof(log_));
	FakeCore_init(&core, &log_);
	TopScreenController_init(&controller, &core.core, &core.view);
	MenuMirror_init(&menus);
	Gen3Frontend_TopRequests_init(&requests, &BattleTop_FRLG);
}

/** One loop as EmuThread runs it: apply, the frames, then the frontend's request. Its calls, in order. */
static const char* run(struct Loop loop) {
	log_.size = 0;
	TopScreenController_apply(&controller);
	MenuMirror_step(&menus, loop.menu, loop.opening, loop.home, loop.settled, loop.popup, false);
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_of(&requests, loop.scene, &menus));
	return log_joined(&log_);
}

/* runAll(loop to times, ...): the calls of every loop, in order. */
struct Times {
	struct Loop loop;
	int times;
};

struct Calls {
	const char* items[64];
	int size;
};

static struct Calls runAll(const struct Times* loops, int count) {
	struct Calls calls = { .size = 0 };
	for (int i = 0; i < count; ++i) {
		for (int k = 0; k < loops[i].times; ++k) {
			if (calls.size >= 64) {
				FAIL("runAll: more than 64 loops");
			}
			calls.items[calls.size++] = run(loops[i].loop);
		}
	}
	return calls;
}

#define RUN_ALL(...) \
	runAll((const struct Times[]) { __VA_ARGS__ }, \
	       (int) (sizeof((const struct Times[]) { __VA_ARGS__ }) / sizeof(struct Times)))

/* assertEquals(listOf(...), calls) */
static void assert_calls(const char* const* expected, int expectedSize, const struct Calls* actual) {
	for (int i = 0; i < expectedSize && i < actual->size; ++i) {
		if (strcmp(expected[i], actual->items[i]) != 0) {
			FAIL("loop %d of %d: expected \"%s\", actual \"%s\"", i, expectedSize, expected[i], actual->items[i]);
		}
	}
	if (expectedSize != actual->size) {
		FAIL("expected %d loops, actual %d", expectedSize, actual->size);
	}
}

#define ASSERT_CALLS(actual, ...) \
	assert_calls((const char* const[]) { __VA_ARGS__ }, \
	             (int) (sizeof((const char* const[]) { __VA_ARGS__ }) / sizeof(const char*)), (actual))

/* calls.filter { it.isNotEmpty() }.distinct() */
static struct Calls distinct_calls(const struct Calls* calls) {
	struct Calls out = { .size = 0 };
	for (int i = 0; i < calls->size; ++i) {
		if (calls->items[i][0] == 0) {
			continue;
		}
		bool seen = false;
		for (int k = 0; k < out.size; ++k) {
			seen = seen || strcmp(out.items[k], calls->items[i]) == 0;
		}
		if (!seen) {
			out.items[out.size++] = calls->items[i];
		}
	}
	return out;
}

static int index_of(const struct Calls* calls, const char* item) {
	for (int i = 0; i < calls->size; ++i) {
		if (strcmp(calls->items[i], item) == 0) {
			return i;
		}
	}
	return -1;
}

#define overworld loop(false, false, false, true, true, false)
#define battle loop(true, false, false, true, true, false)
#define battleFading loop(true, false, false, true, false, false)
static const char* const splitOn = "battleTop(4,108,-46) split(112,48) size(284x160) aspect(ORIGINAL)";
static const char* const splitOff = "battleTop(0,0,0) split(0,0) size(240x160) aspect(null)";

static void inBattle(void) {
	RUN_ALL({ overworld, 3 }, { battleFading, 3 }, { battle, 4 });
}

TEST(enteringABattle) {
	setUp();
	struct Calls calls = RUN_ALL({ overworld, 3 }, { battleFading, 3 }, { battle, 4 });
	ASSERT_CALLS(&calls,
		"", "keep", "keep", // the overworld, steady: its picture kept for a later hold
		"", "", splitOn, // the battle's scene for 2 loops, then split (widened) from the next loop on
		"", "keep", "keep", "keep", // its fade in done: the scene kept
	);
}

TEST(leavingABattle) {
	setUp();
	inBattle();
	struct Loop leaving = loop(false, false, false, false, false, false);
	struct Calls calls = RUN_ALL({ battleFading, 1 }, { leaving, 4 }, { loop(false, false, false, true, false, false), 1 },
	                             { overworld, 4 });
	struct Calls dropped = { .size = calls.size - 1 }; /* .drop(1) */
	memcpy(dropped.items, calls.items + 1, sizeof(calls.items[0]) * (size_t) dropped.size);
	ASSERT_CALLS(&dropped, "", "", "", splitOff, "", "", "keep", "keep", "keep");
}

TEST(aLevelUpHoldsTheTopUntilTheWindowIsGone) {
	setUp();
	inBattle();
	struct Calls calls = RUN_ALL({ loop(true, false, false, true, true, true), 4 }, { battle, 6 });
	ASSERT_CALLS(&calls,
		"", "hold(true)", "", "", "", "", // the popup coming: the top holds, the split as it is
		"keep", "hold(false) keep", "keep", "keep", // gone 3 loops: kept (refused: still held), then let go
	);
}

TEST(theBagFromABattleAndBack) {
	setUp();
	inBattle();
	struct Loop bag = loop(false, true, false, false, true, false);
	struct Loop bagUnsettled = bag; /* bag.copy(settled = false) */
	bagUnsettled.settled = false;
	struct Calls calls = RUN_ALL(
		{ loop(true, false, true, true, false, false), 3 },
		{ loop(false, false, false, false, false, false), 1 }, { bagUnsettled, 2 }, { bag, 3 },
		{ battleFading, 4 }, { battle, 5 });
	ASSERT_CALLS(&calls,
		"", "hold(true)", "", // the command fades out to the Bag: the top holds from the next loop on
		"", "", "", "mirror(true)", "", "", // the Bag's screen for 2 loops: mirrored
		"", "", "", "mirror(false)", // home for 3 loops: the mirror ends; the hold until the fade is done
		"", "", "keep", "hold(false) keep", "keep",
	);
	// The split stayed on through it all: no call put the picture back whole.
	ASSERT_FALSE(log_contains(&log_, splitOff));
}

TEST(thePartyFromABattleAndBack) {
	setUp();
	inBattle();
	struct Loop party = loop(false, true, false, false, true, false);
	struct Loop partyUnsettled = party; /* party.copy(settled = false) */
	partyUnsettled.settled = false;
	struct Calls calls = RUN_ALL(
		{ loop(true, false, true, true, false, false), 2 }, { partyUnsettled, 3 }, { party, 4 },
		{ battleFading, 4 }, { battle, 5 });
	struct Calls distinct = distinct_calls(&calls);
	ASSERT_CALLS(&distinct, "hold(true)", "mirror(true)", "mirror(false)", "keep", "hold(false) keep");
	ASSERT_EQ_INT(1, index_of(&calls, "hold(true)"));
}

TEST(theBagAndThePartyFromTheOverworld) {
	setUp();
	RUN_ALL({ overworld, 4 });
	struct Loop menu = loop(false, true, false, false, true, false);
	struct Loop menuUnsettled = menu; /* menu.copy(settled = false) */
	menuUnsettled.settled = false;
	struct Calls calls = RUN_ALL(
		{ loop(false, false, true, true, false, false), 3 }, { menuUnsettled, 2 }, { menu, 6 },
		{ loop(false, false, false, true, false, false), 3 }, { overworld, 5 });
	ASSERT_CALLS(&calls,
		"", "hold(true)", "",
		"", "", "mirror(true)", "", "", "", "", "",
		"", "", "", "mirror(false)",
		"", "keep", "hold(false) keep", "keep",
	);
}

TEST(bagToPartyToSummaryKeepsTheMirror) {
	setUp();
	RUN_ALL({ overworld, 4 });
	struct Loop menu = loop(false, true, false, false, true, false);
	struct Loop between = loop(false, false, false, false, false, false); // the one-frame steps and setups between the screens
	struct Calls calls = RUN_ALL(
		{ loop(false, false, true, true, false, false), 2 }, { menu, 4 }, { between, 2 }, { menu, 4 }, { between, 1 },
		{ menu, 4 }, { loop(false, false, false, true, false, false), 3 }, { overworld, 5 });
	struct Calls distinct = distinct_calls(&calls);
	ASSERT_CALLS(&distinct, "hold(true)", "mirror(true)", "mirror(false)", "keep", "hold(false) keep");
	int count = 0;
	for (int i = 0; i < calls.size; ++i) {
		count += strcmp(calls.items[i], "mirror(true)") == 0;
	}
	ASSERT_EQ_INT(1, count);
}

/** EmuThread's applyMirror / applySplit / readSplit before the frontend boundary. */
struct OldLoop {
	struct FakeCore* core;
	struct SplitGate splitGate;
	int32_t splitApplied;
	struct MenuMirror menuMirror;
	bool mirrorApplied;
	bool holdApplied;
	const struct BattleTop* battleTop;
};

#define GEN3_BAND SplitGate_pack(112, 48)

static void OldLoop_init(struct OldLoop* old, struct FakeCore* core) {
	old->core = core;
	SplitGate_init(&old->splitGate);
	old->splitApplied = SplitGate_NONE;
	MenuMirror_init(&old->menuMirror);
	old->mirrorApplied = false;
	old->holdApplied = false;
	old->battleTop = &BattleTop_FRLG;
}

static void OldLoop_applySplit(struct OldLoop* old) {
	struct FakeCore* core = old->core;
	if (old->holdApplied) {
		return;
	}
	int32_t wanted = old->splitGate.band;
	if (wanted == old->splitApplied) {
		return;
	}
	const struct BattleTop* top = wanted == GEN3_BAND ? old->battleTop : NULL;
	fake_setBattleTop(core, top ? top->period : 0, top ? top->dx : 0, top ? top->dy : 0);
	fake_setSplit(core, SplitGate_y(wanted), SplitGate_rows(wanted));
	old->splitApplied = wanted != SplitGate_NONE && !fake_splitOn(core) ? SplitGate_NONE : wanted;
	bool on = old->splitApplied != SplitGate_NONE;
	int32_t width = fake_videoWidth(core);
	int32_t height = fake_videoHeight(core);
	fake_setVideoSize(core, width, height);
	static const enum AspectRatio original = AspectRatio_ORIGINAL;
	fake_setAspectOverride(core, on ? &original : NULL);
}

static void OldLoop_applyMirror(struct OldLoop* old) {
	struct FakeCore* core = old->core;
	bool hold = old->menuMirror.hold;
	bool mirror = old->menuMirror.mirror;
	if (hold == old->holdApplied && mirror == old->mirrorApplied) {
		return;
	}
	if (hold && !old->holdApplied) {
		fake_holdTop(core, true);
	}
	if (mirror != old->mirrorApplied) {
		fake_setMirror(core, mirror);
	}
	if (!hold && old->holdApplied) {
		fake_holdTop(core, false);
	}
	old->holdApplied = hold;
	old->mirrorApplied = mirror;
}

static void OldLoop_loop(struct OldLoop* old, struct Loop loop) {
	OldLoop_applyMirror(old);
	OldLoop_applySplit(old);
	SplitGate_step(&old->splitGate, loop.scene ? GEN3_BAND : SplitGate_NONE);
	MenuMirror_step(&old->menuMirror, loop.menu, loop.opening, loop.home, loop.settled, loop.popup, false);
	if (old->menuMirror.keep) {
		fake_keepTop(old->core);
	}
}

/** The same calls, in the same order, as the loop had before it moved out of EmuThread (kept here verbatim).
 * C: the Kotlin generates its loops with Random(5) and writes them, with the old loop's calls, to the reference
 * (loops.txt); here the loops are read from there. Each is run through the old loop and through run(), which must
 * make the same calls (the Kotlin's assertion); and the text rebuilt from the C old loop's calls must be the Kotlin's,
 * byte for byte. */
TEST(anyRunMakesTheCallsTheOldLoopMade) {
	setUp();
	static const char* const key = "TopScreenControllerTest/anyRunMakesTheCallsTheOldLoopMade/any/loops";
	size_t size = 0;
	const char* text = t_reference_text(key, &size);
	struct Log oldLog = { .size = 0 };
	struct FakeCore oldCore;
	FakeCore_init(&oldCore, &oldLog);
	struct OldLoop reference;
	OldLoop_init(&reference, &oldCore);
	char* recorded = t_alloc(size + 1);
	size_t recordedLength = 0;
	unsigned lines = 0;
	for (const char* at = text; *at;) {
		const char* end = strchr(at, '\n');
		if (!end || end - at < 12 || at[11] != '|') {
			FAIL("%s.txt, line %u: not \"<6 flags>|<calls>\"", key, lines + 1);
		}
		bool flags[6];
		for (int i = 0; i < 6; ++i) {
			if ((at[i * 2] != '0' && at[i * 2] != '1') || (i < 5 && at[i * 2 + 1] != ' ')) {
				FAIL("%s.txt, line %u: not \"<6 flags>|<calls>\"", key, lines + 1);
			}
			flags[i] = at[i * 2] == '1';
		}
		struct Loop loop = { flags[0], flags[1], flags[2], flags[3], flags[4], flags[5] };
		++lines;
		t_context("line %u: %.*s", lines, (int) (end - at), at);
		oldLog.size = 0;
		OldLoop_loop(&reference, loop);
		const char* expected = log_joined(&oldLog);
		ASSERT_EQ_STR(expected, run(loop));
		/* recorded.append(the flags).append('|').append(oldLog.joinToString(" ")).append('\n') */
		recordedLength += (size_t) snprintf(recorded + recordedLength, size + 1 - recordedLength, "%.11s|%s\n", at, expected);
		if (recordedLength > size) {
			FAIL("the C old loop's calls are longer than the reference's");
		}
		at = end + 1;
	}
	t_context(NULL);
	expect_text(key, recorded);
}

static void fake_recordTop(void* self, bool active) {
	struct FakeCore* f = self;
	log_add(f->log, "record(%s)", active ? "true" : "false");
}

TEST(recordTopOnlyActivatesDuringSettledBattleAction) {
	setUp();
	core.core.recordTop = fake_recordTop;

	/* Overworld settled: never records even if battleAction were accidentally true. */
	MenuMirror_step(&menus, false, false, true, true, false, false);
	MenuMirror_step(&menus, false, false, true, true, false, false);
	ASSERT_TRUE(menus.keep);
	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, false, &menus, true));
	ASSERT_EQ_STR("keep record(false)", log_joined(&log_));

	/* Battle scene settled, non-ACTION mode (e.g. MESSAGE/MOVES): does not record. */
	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, true, &menus, false));
	ASSERT_EQ_STR("keep record(false)", log_joined(&log_));

	/* Battle scene settled, ACTION mode: records. */
	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, true, &menus, true));
	ASSERT_EQ_STR("keep record(true)", log_joined(&log_));

	/* Battle scene fading out to Bag (opening): hold=true, keep=false -> stops recording. */
	MenuMirror_step(&menus, false, true, true, false, false, false);
	ASSERT_TRUE(menus.hold);
	ASSERT_FALSE(menus.keep);
	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, true, &menus, true));
	ASSERT_EQ_STR("record(false)", log_joined(&log_));
}

TEST(titleSequenceAndMainMenuWidenWithoutSnapping) {
	setUp();
	/* Intro (whole) -> Title screen -> Main Menu -> Overworld (whole): stays 284x160 across title & Main Menu. */
	log_.size = 0;
	TopScreenController_apply(&controller);
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_title(&requests, TitleTop_FRLG_MODE));
	ASSERT_EQ_STR("", log_joined(&log_));

	log_.size = 0;
	TopScreenController_apply(&controller);
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_title(&requests, TitleTop_MAIN_MENU_MODE));
	ASSERT_EQ_STR("titleTop(1) size(284x160)", log_joined(&log_));

	log_.size = 0;
	TopScreenController_apply(&controller);
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_whole(&requests));
	ASSERT_EQ_STR("titleTop(3) size(284x160)", log_joined(&log_));

	log_.size = 0;
	TopScreenController_apply(&controller);
	ASSERT_EQ_STR("titleTop(0) size(240x160)", log_joined(&log_));
}

/* Not in the Kotlin: the Help System (edge-extended, 284 wide) closing back to a battle. The battle's split is taken
 * on the first loop that asks for it, not after SplitGate_ON_FRAMES: waiting would show the whole frame, the battle's
 * own windows in it, on the top. It then stays while the gate settles on it, and the gate still steadies a split
 * asked for from a top that is not widened. */
TEST(aBattleComingBackToAWidenedTopSplitsAtOnce) {
	setUp();
	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_title(&requests, TitleTop_EDGE_EXTEND_MODE));
	TopScreenController_apply(&controller);
	ASSERT_EQ_STR("titleTop(4) size(284x160)", log_joined(&log_));

	log_.size = 0;
	TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, true, &menus, false));
	TopScreenController_apply(&controller);
	ASSERT_EQ_STR("battleTop(4,108,-46) split(112,48) size(284x160) aspect(ORIGINAL) titleTop(0) size(284x160)",
	              log_joined(&log_));

	for (int i = 0; i < SplitGate_ON_FRAMES; ++i) {
		log_.size = 0;
		TopScreenController_step(&controller, Gen3Frontend_TopRequests_ofBattle(&requests, true, &menus, false));
		TopScreenController_apply(&controller);
		ASSERT_EQ_STR("", log_joined(&log_)); /* the gate settles on the split already in effect */
	}
}
