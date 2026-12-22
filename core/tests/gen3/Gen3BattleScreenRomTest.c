/* Gen3BattleScreenRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3BattleScreenRomTest.kt translated.
 *
 * Not translated (tests/README.md): write(), the GEN3_MOCKUPS picture of each screen; every picture it would write is
 * compared with the Kotlin's (compose's expect_picture). */
#include "t.h"

#include "BattleBand.h"
#include "BattleScreen.h"
#include "Gen3Battle.h"
#include "Gen3BattleLayout.h"
#include "Gen3Game.h"

#include <stdlib.h>
#include <string.h>

/**
 * The bottom screen's battle picture from the games' own art, at one GBA pixel per 6 bottom pixels. Needs the player's
 * ROMs (and the level-up captures for those screens; environment: GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't.
 * With GEN3_MOCKUPS set to a folder it writes the bottom screen's picture (1280 x 960) for each screen there.
 */

struct Release {
	const char* code;
	int32_t revision;
	const char* tag; /* also the ROM's release for t_rom */
	const char* mon;
	int32_t moves[4];
	int32_t pps[4];
	int32_t maxPps[4];
};

static const struct Release releases[] = {
	// FLAMETHROWER, WING ATTACK, DRAGON CLAW (low on PP), EARTHQUAKE
	{ "BPRE", 1, "firered", "CHARIZARD", { 53, 17, 337, 89 }, { 15, 35, 3, 10 }, { 15, 35, 15, 10 } },
	// SURF, ICE BEAM, THUNDERBOLT, PSYCHIC (one PP left)
	{ "BPEE", 0, "emerald", "SWAMPERT", { 57, 58, 85, 94 }, { 15, 10, 15, 1 }, { 15, 10, 15, 10 } },
};
#define RELEASES 2

/* The battle and builder the last call made (freed by the next: a test may end at a failed assertion). */
static struct Gen3Battle* loaded;
static struct BattleBandBuilder* loadedBuilder;

static struct Gen3Battle* battle(const struct Release* r) {
	BattleBandBuilder_free(loadedBuilder);
	loadedBuilder = NULL;
	Gen3Battle_free(loaded);
	loaded = NULL;
	const struct T_Rom* bytes = t_rom(r->tag);
	if (!bytes) {
		return NULL;
	}
	const struct Gen3Game* game = Gen3Game_detect(r->code, r->revision);
	ASSERT_NOT_NULL(game);
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	loaded = Gen3Battle_load(game, &read->mem, &read->mem);
	return loaded;
}

/* battle.newBandBuilder()!! */
static struct BattleBandBuilder* newBuilder(struct Gen3Battle* b) {
	loadedBuilder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(loadedBuilder);
	return loadedBuilder;
}

static struct T_Capture* snapshot(const char* name) {
	return t_capture_ram("%s", name);
}

/* enc(s): appended to out at *size. */
static void enc(const char* s, uint8_t* out, int32_t* size) {
	for (const char* c = s; *c; ++c) {
		if (*c == ' ') {
			out[(*size)++] = 0x00;
		} else if (*c == '?') {
			out[(*size)++] = 0xAC;
		} else if (*c == '!') {
			out[(*size)++] = 0xAB;
		} else if (*c >= 'A' && *c <= 'Z') {
			out[(*size)++] = (uint8_t) (0xBB + (*c - 'A'));
		} else if (*c >= 'a' && *c <= 'z') {
			out[(*size)++] = (uint8_t) (0xD5 + (*c - 'a'));
		} else {
			FAIL("%c", *c);
		}
	}
}

/* prompt(r, frame = 0, cursor = 0) */
static struct BandState prompt(const struct Release* r, int32_t frame, int32_t cursor) {
	struct BandState s;
	BandState_init(&s, BattleMode_ACTION, frame);
	enc("What will", s.text, &s.textSize);
	s.text[s.textSize++] = 0xFE;
	enc(t_format("%s do?", r->mon), s.text, &s.textSize);
	s.printed = s.textSize;
	s.actionCursor = cursor;
	return s;
}

/* moves(r, cursor, frame = 0) */
static struct BandState moves(const struct Release* r, int32_t cursor, int32_t frame) {
	struct BandState s;
	BandState_init(&s, BattleMode_MOVES, frame);
	memcpy(s.moves, r->moves, sizeof(r->moves));
	s.movesSize = 4;
	s.moveCursor = cursor;
	memcpy(s.pps, r->pps, sizeof(r->pps));
	s.ppsSize = 4;
	memcpy(s.maxPps, r->maxPps, sizeof(r->maxPps));
	s.maxPpsSize = 4;
	return s;
}

/* BandState(BattleMode.MESSAGE, 0, text = text, printed = printed) (printed < 0: its default, text.size) */
static struct BandState message(const uint8_t* text, int32_t size, int32_t printed) {
	struct BandState s;
	BandState_init(&s, BattleMode_MESSAGE, 0);
	memcpy(s.text, text, (size_t) size);
	s.textSize = size;
	s.printed = printed >= 0 ? printed : size;
	return s;
}

/**
 * Gen3Bottom.drawState: the picture for [state], [commands] the command screen as the game last showed it. [name]
 * ("<test>/<release>/<case>") keys the two bands and the picture for the C translation to match ([Reference]).
 * C: the picture is the test's own copy (copyOf), kept until the test ends.
 */
static const uint32_t* compose(struct Gen3Battle* b, struct BattleBandBuilder* builder, const struct BandState* state,
                               const struct BandState* commands, const char* name) {
	size_t bandBytes = BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS * sizeof(uint32_t);
	uint32_t* band = t_alloc(bandBytes);
	memcpy(band, BattleBandBuilder_build(builder, state), bandBytes);
	uint32_t* menu = t_alloc(bandBytes);
	memcpy(menu, BattleBandBuilder_build(builder, commands), bandBytes);
	expect_picture(t_format("Gen3BattleScreenRomTest/%s.band", name), band, BattleBandBuilder_WIDTH,
	               BattleBandBuilder_ROWS);
	expect_picture(t_format("Gen3BattleScreenRomTest/%s.commands", name), menu, BattleBandBuilder_WIDTH,
	               BattleBandBuilder_ROWS);
	struct BattleScreen* screen = t_alloc(sizeof(*screen));
	BattleScreen_init(screen, b->game->windows);
	size_t pictureBytes = Gen3BattleLayout_WIDTH * Gen3BattleLayout_HEIGHT * sizeof(uint32_t);
	uint32_t* picture = t_alloc(pictureBytes);
	memcpy(picture, BattleScreen_compose(screen, state, builder->backdrop, band, menu, builder, commands), pictureBytes);
	expect_picture(t_format("Gen3BattleScreenRomTest/%s", name), picture, Gen3BattleLayout_WIDTH,
	               Gen3BattleLayout_HEIGHT);
	return picture;
}

/* assertEquals(region(a, b), region(c, b)): the same pixels in the box. */
static bool sameRegion(const uint32_t* a, const uint32_t* c, const struct Box* b) {
	for (int32_t y = b->top; y < b->bottom; ++y) {
		for (int32_t x = b->left; x < b->right; ++x) {
			if (a[y * Gen3BattleLayout_WIDTH + x] != c[y * Gen3BattleLayout_WIDTH + x]) {
				return false;
			}
		}
	}
	return true;
}

TEST(theScreensAtOnePixelSize) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		for (int32_t c = 0; c < 4; ++c) {
			struct BandState p = prompt(r, 0, c);
			compose(b, builder, &p, &p, t_format("theScreensAtOnePixelSize/%s/commands_%d", r->tag, (int) c));
		}
		for (int32_t c = 0; c < 4; ++c) {
			struct BandState m = moves(r, c, 0);
			struct BandState p = prompt(r, 0, 0);
			compose(b, builder, &m, &p, t_format("theScreensAtOnePixelSize/%s/moves_%d", r->tag, (int) c));
		}
		uint8_t text[64];
		int32_t size = 0;
		enc("Wild POOCHYENA appeared!", text, &size);
		text[size++] = 0xFB;
		enc(t_format("Go! %s!", r->mon), text, &size);
		struct BandState msg = message(text, size, 24);
		struct BandState p1 = prompt(r, 0, 1);
		compose(b, builder, &msg, &p1, t_format("theScreensAtOnePixelSize/%s/message", r->tag));
		for (int page = 1; page <= 2; ++page) {
			struct T_Capture* snap = snapshot(t_format("lvup_%s_pg%d", r->tag, page));
			if (!snap) {
				continue;
			}
			struct BandState s;
			ASSERT_TRUE(Gen3Battle_bandState(b, &snap->mem, &s));
			struct BandState p = prompt(r, 0, 0);
			compose(b, builder, &s, &p, t_format("theScreensAtOnePixelSize/%s/levelup_pg%d", r->tag, page));
		}
		static const int32_t frames[] = { 3, 9 };
		for (int f = 0; f < 2; ++f) {
			struct BandState p = prompt(r, frames[f], 0);
			compose(b, builder, &p, &p,
			        t_format("theScreensAtOnePixelSize/%s/frame%d_commands", r->tag, (int) frames[f]));
		}
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		struct Box top = Gen3BattleLayout_topBox(b->game->windows);
		struct BandState p = prompt(r, 0, 0);
		const uint32_t* commands = compose(
			b, builder, &p, &p, t_format("theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/%s/commands", r->tag));
		for (int32_t c = 0; c < 4; ++c) {
			struct BandState m = moves(r, c, 0);
			const uint32_t* picture = compose(
				b, builder, &m, &p,
				t_format("theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/%s/moves_%d", r->tag, (int) c));
			t_context("%s: move %d", r->tag, (int) c);
			ASSERT_TRUE(sameRegion(commands, picture, &top));
			t_context(NULL);
		}
		// a message: the same box (its frame, its inside) with other words
		uint8_t text[8];
		int32_t size = 0;
		enc("Go!", text, &size);
		struct BandState msg = message(text, size, -1);
		const uint32_t* m = compose(
			b, builder, &msg, &p, t_format("theTextBoxStaysPutAndKeepsThePromptOnTheMoveScreen/%s/message", r->tag));
		struct Box left = { top.left, top.top, top.left + 8, top.bottom };
		ASSERT_TRUE(sameRegion(commands, m, &left));
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

/* theButtonUnderTheGamesCursorIsHighlighted's local function edge(picture, cell): the box's edge, half way down its
 * left side */
static uint32_t edge(const uint32_t* picture, const struct Box* cell) {
	return picture[(cell->top + Box_height(cell) / 2) * Gen3BattleLayout_WIDTH + cell->left];
}

TEST(theButtonUnderTheGamesCursorIsHighlighted) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		struct Box cells[4];
		Gen3BattleLayout_cells(b->game->windows, cells);
		// the box's edge, half way down its left side: the current-selection colour on the cursor's button only
		for (int32_t c = 0; c < 4; ++c) {
			struct BandState pc = prompt(r, 0, c);
			struct BandState m = moves(r, c, 0);
			struct BandState p = prompt(r, 0, 0);
			/* listOf(compose(commands_c), compose(moves_c)): both made before the loop */
			const uint32_t* pictures[2] = {
				compose(b, builder, &pc, &pc,
				        t_format("theButtonUnderTheGamesCursorIsHighlighted/%s/commands_%d", r->tag, (int) c)),
				compose(b, builder, &m, &p,
				        t_format("theButtonUnderTheGamesCursorIsHighlighted/%s/moves_%d", r->tag, (int) c)),
			};
			for (int k2 = 0; k2 < 2; ++k2) {
				const uint32_t* picture = pictures[k2];
				uint32_t chosen = edge(picture, &cells[c]);
				for (int32_t i = 0; i < 4; ++i) {
					if (i != c) {
						t_context("%s: cursor %d, button %d", r->tag, (int) c, (int) i);
						ASSERT_NE_INT(chosen, edge(picture, &cells[i]));
					}
				}
				t_context(NULL);
				int count = 0;
				for (int32_t i = 0; i < 4; ++i) {
					if (edge(picture, &cells[i]) == chosen) {
						count++;
					}
				}
				ASSERT_EQ_INT(1, count);
			}
		}
		// while the battle talks no button is chosen, all four dimmed alike
		uint8_t text[8];
		int32_t size = 0;
		enc("Go!", text, &size);
		struct BandState msg = message(text, size, -1);
		struct BandState p = prompt(r, 0, 0);
		const uint32_t* m =
			compose(b, builder, &msg, &p, t_format("theButtonUnderTheGamesCursorIsHighlighted/%s/message", r->tag));
		/* assertEquals(1, cells.map { edge(message, it) }.toSet().size) */
		int distinct = 0;
		for (int32_t i = 0; i < 4; ++i) {
			bool seen = false;
			for (int32_t j = 0; j < i; ++j) {
				seen = seen || edge(m, &cells[j]) == edge(m, &cells[i]);
			}
			if (!seen) {
				distinct++;
			}
		}
		ASSERT_EQ_INT(1, distinct);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(everyMoveAndCommandFitsItsButton) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		struct Box cells[4];
		Gen3BattleLayout_cells(b->game->windows, cells);
		const struct Box* cell = &cells[0];
		/* (1 until 355).filter { builder.buttons.moveWidth(it) > cell.width }: must be empty */
		int over[355];
		int overSize = 0;
		for (int32_t id = 1; id < 355; ++id) {
			if (BattleButtons_moveWidth(&builder->buttons, id) > Box_width(cell)) {
				over[overSize++] = (int) id;
			}
		}
		t_context("%s: moves wider than %d", r->tag, (int) Box_width(cell));
		ASSERT_EQ_INTS(over, 0, over, overSize);
		t_context(NULL);
		ASSERT_EQ_INT(4, builder->buttons.labelsSize);
		for (int32_t c = 0; c < 4; ++c) {
			ASSERT_TRUE(BattleButtons_labelWidth(&builder->buttons, c) + 16 <= Box_width(cell));
		}
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(theLevelUpStatsFitTheGrid) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		struct Box area = Gen3BattleLayout_lowerArea(b->game->windows);
		const struct BandWindow* w = &b->game->windows->actions;
		int32_t pw;
		int32_t ph;
		BattleBandBuilder_levelUpSize(builder, &pw, &ph);
		t_context("%s: %d x %d", r->tag, (int) pw, (int) ph);
		ASSERT_TRUE(pw <= Box_width(&area) - 2 * w->borderX && ph <= Box_height(&area) - w->borderTop - w->borderBottom);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(theYesNoButtonsHighlightTheChosenRow) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		ASSERT_EQ_INT(2, builder->buttons.yesNoLabelsSize);
		struct Box cells[2];
		Gen3BattleLayout_yesNoCells(b->game->windows, cells);
		for (int32_t i = 0; i < 2; ++i) {
			ASSERT_TRUE(BattleButtons_yesNoLabelWidth(&builder->buttons, i) + 16 <= Box_width(&cells[i]));
		}
		struct BattleScreen* screen = t_alloc(sizeof(*screen));
		BattleScreen_init(screen, b->game->windows);
		size_t bandBytes = BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS * sizeof(uint32_t);
		size_t picBytes = Gen3BattleLayout_WIDTH * Gen3BattleLayout_HEIGHT * sizeof(uint32_t);
		uint32_t* band = t_alloc(bandBytes);
		uint32_t* menu = t_alloc(bandBytes);
		uint32_t* pics[2] = { t_alloc(picBytes), t_alloc(picBytes) };
		struct BandState cmd = prompt(r, 0, 0);
		memcpy(menu, BattleBandBuilder_build(builder, &cmd), bandBytes);
		for (int32_t c = 0; c < 2; ++c) {
			struct BandState yn;
			BandState_init(&yn, BattleMode_YES_NO, 0);
			enc("Will player change?", yn.text, &yn.textSize);
			yn.printed = yn.textSize;
			yn.yesNoCursor = c;
			memcpy(band, BattleBandBuilder_build(builder, &yn), bandBytes);
			memcpy(pics[c], BattleScreen_compose(screen, &yn, builder->backdrop, band, menu, builder, &cmd), picBytes);
			ASSERT_NE_INT(edge(pics[c], &cells[c]), edge(pics[c], &cells[1 - c]));
		}
		/* Top box stays identical when toggling YES <-> NO; chosen highlight swaps between the two rows. */
		struct Box top = Gen3BattleLayout_topBox(b->game->windows);
		ASSERT_TRUE(sameRegion(pics[0], pics[1], &top));
		ASSERT_EQ_HEX(edge(pics[0], &cells[0]), edge(pics[1], &cells[1]));
		ASSERT_EQ_HEX(edge(pics[0], &cells[1]), edge(pics[1], &cells[0]));
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(theWideBattleScreenComposesAt240x180) {
	const int32_t W = Gen3BattleLayout_WIDE_WIDTH;
	const int32_t H = Gen3BattleLayout_WIDE_HEIGHT;
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct BattleBandBuilder* builder = newBuilder(b);
		struct BattleScreen* screen = t_alloc(sizeof(*screen));
		BattleScreen_initSize(screen, b->game->windows, W, H);
		struct Box cells[4];
		Gen3BattleLayout_cellsFor(b->game->windows, W, H, cells);
		struct Box ynCells[2];
		Gen3BattleLayout_yesNoCellsFor(b->game->windows, W, H, ynCells);
		size_t bandBytes = BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS * sizeof(uint32_t);
		size_t picBytes = (size_t) (W * H) * sizeof(uint32_t);
		uint32_t* band = t_alloc(bandBytes);
		uint32_t* menu = t_alloc(bandBytes);
		struct BandState cmd0 = prompt(r, 0, 0);
		struct BandState cmd1 = prompt(r, 0, 1);
		memcpy(menu, BattleBandBuilder_build(builder, &cmd0), bandBytes);
		uint32_t* pic0 = t_alloc(picBytes);
		memcpy(pic0, BattleScreen_compose(screen, &cmd0, builder->backdrop, menu, menu, builder, &cmd0), picBytes);
		memcpy(band, BattleBandBuilder_build(builder, &cmd1), bandBytes);
		uint32_t* pic1 = t_alloc(picBytes);
		memcpy(pic1, BattleScreen_compose(screen, &cmd1, builder->backdrop, band, menu, builder, &cmd1), picBytes);
		/* Cursor highlight moves from cell 0 to cell 1. */
		uint32_t e00 = pic0[(cells[0].top + Box_height(&cells[0]) / 2) * W + cells[0].left];
		uint32_t e01 = pic0[(cells[1].top + Box_height(&cells[1]) / 2) * W + cells[1].left];
		uint32_t e10 = pic1[(cells[0].top + Box_height(&cells[0]) / 2) * W + cells[0].left];
		uint32_t e11 = pic1[(cells[1].top + Box_height(&cells[1]) / 2) * W + cells[1].left];
		ASSERT_NE_INT(e00, e01);
		ASSERT_EQ_HEX(e00, e11);
		ASSERT_EQ_HEX(e01, e10);
		/* Full 240px text box: right border sits in columns 232..239 (frame art at x = 236, past the 213px layout). */
		ASSERT_NE_INT(builder->backdrop, pic0[24 * W + 236]);
		/* Moves and Yes/No also compose cleanly at 240x180. */
		struct BandState mv = moves(r, 2, 0);
		memcpy(band, BattleBandBuilder_build(builder, &mv), bandBytes);
		const uint32_t* mvPic = BattleScreen_compose(screen, &mv, builder->backdrop, band, menu, builder, &cmd0);
		ASSERT_EQ_HEX(e00, mvPic[(cells[2].top + Box_height(&cells[2]) / 2) * W + cells[2].left]);
		struct BandState yn;
		BandState_init(&yn, BattleMode_YES_NO, 0);
		enc("Will player change?", yn.text, &yn.textSize);
		yn.printed = yn.textSize;
		yn.yesNoCursor = 1;
		memcpy(band, BattleBandBuilder_build(builder, &yn), bandBytes);
		const uint32_t* ynPic = BattleScreen_compose(screen, &yn, builder->backdrop, band, menu, builder, &cmd0);
		uint32_t yn0 = ynPic[(ynCells[0].top + Box_height(&ynCells[0]) / 2) * W + ynCells[0].left];
		uint32_t yn1 = ynPic[(ynCells[1].top + Box_height(&ynCells[1]) / 2) * W + ynCells[1].left];
		ASSERT_NE_INT(yn0, yn1);
		ASSERT_EQ_HEX(e00, yn1);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}
