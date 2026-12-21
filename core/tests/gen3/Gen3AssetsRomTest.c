/* Gen3AssetsRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3AssetsRomTest.kt translated.
 *
 * Not translated (tests/README.md): mismatches(), the comparison with the game's own frames (lv_*.png); the band each
 * was given is compared with the Kotlin's instead (ref, expect_picture), and the tests still skip where the Kotlin's
 * do (assumeTrue on the capture). */
#include "t.h"

#include "BattleBand.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"

#include <string.h>

/**
 * The battle strip rebuilt from the game's own ROM art against the game's own frames (captured in a headless mGBA from
 * the research save states). Needs the player's ROMs and the captures, so it is skipped where they aren't
 * (environment: GEN3_ROMS = the folder of the ROMs, GEN3_CAPTURES = the folder of the lv_*.png captures).
 */

/* The battle the last call made (freed by the next: a test may end at a failed assertion). */
static struct Gen3Battle* loaded;

/* battle(file, code, revision): the ROM by its release (t_rom), read through a struct Gen3Mem: read8 (a byte of the
 * ROM, 0 outside it) and the reader (the ROM's bytes, null outside it). */
static struct Gen3Battle* battle(const char* release, const char* code, int32_t revision) {
	Gen3Battle_free(loaded);
	loaded = NULL;
	const struct T_Rom* bytes = t_rom(release);
	if (!bytes) {
		return NULL;
	}
	const struct Gen3Game* game = Gen3Game_detect(code, revision);
	if (!game) {
		return NULL;
	}
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	loaded = Gen3Battle_load(game, &read->mem, &read->mem);
	return loaded;
}

/* enc(s) + ...: s's bytes appended to out at *size. */
static void enc(const char* s, uint8_t* out, int32_t* size) {
	for (const char* c = s; *c; ++c) {
		if (*c == ' ') {
			out[(*size)++] = 0x00;
		} else if (*c == '?') {
			out[(*size)++] = 0xAC;
		} else if (*c >= 'A' && *c <= 'Z') {
			out[(*size)++] = (uint8_t) (0xBB + (*c - 'A'));
		} else if (*c >= 'a' && *c <= 'z') {
			out[(*size)++] = (uint8_t) (0xD5 + (*c - 'a'));
		} else {
			FAIL("%c", *c);
		}
	}
}

static void add(uint8_t b, uint8_t* out, int32_t* size) {
	out[(*size)++] = b;
}

/** The band built for a test, for the C translation to match ([Reference]). */
static void ref(const char* name, const uint32_t* strip) {
	expect_picture(t_format("Gen3AssetsRomTest/%s", name), strip, BattleBandBuilder_WIDTH, BattleBandBuilder_ROWS);
}

/* BandState(BattleMode.ACTION, frameType, text = enc(first) + 0xFE + enc(second)), printed its default */
static void prompt(struct BandState* s, int32_t frameType, const char* first, const char* second) {
	BandState_init(s, BattleMode_ACTION, frameType);
	enc(first, s->text, &s->textSize);
	add(0xFE, s->text, &s->textSize);
	enc(second, s->text, &s->textSize);
	s->printed = s->textSize;
}

/* BandState(BattleMode.MOVES, frameType = 0, moves = listOf(first, second, 0, 0), moveCursor = 0, pp = 35,
 * maxPp = 35, moveType = 0) */
static void moves(struct BandState* s, int32_t first, int32_t second) {
	BandState_init(s, BattleMode_MOVES, 0);
	const int32_t ids[] = { first, second, 0, 0 };
	memcpy(s->moves, ids, sizeof(ids));
	s->movesSize = 4;
	s->moveCursor = 0;
	s->pp = 35;
	s->maxPp = 35;
	s->moveType = 0;
}

TEST(fireRedCommandsAndMovesMatchTheGame) {
	struct Gen3Battle* b = battle("firered", "BPRE", 1);
	ASSUME(b != NULL, "FireRed ROM not here");
	ASSUME(t_capture_exists("lv_firered_act.png"), "captures not here");
	ASSERT_NOT_NULL(b->assets);
	struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(builder);
	struct BandState commands;
	prompt(&commands, 0, "What will", "BULBASAUR do?");
	ref("fireRedCommandsAndMovesMatchTheGame/firered/commands", BattleBandBuilder_build(builder, &commands));
	struct BandState m;
	moves(&m, 33, 45);
	ref("fireRedCommandsAndMovesMatchTheGame/firered/moves", BattleBandBuilder_build(builder, &m));
	BattleBandBuilder_free(builder);
}

TEST(fireRedTextFillsTheWidth) {
	struct Gen3Battle* b = battle("firered", "BPRE", 1);
	ASSUME(b != NULL, "FireRed ROM not here");
	struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(builder);
	// The game breaks "What will / BULBASAUR do?" over two lines; across the bottom screen it is one.
	struct BandState p;
	prompt(&p, 0, "What will", "BULBASAUR do?");
	ASSERT_EQ_INT(1, BattleBandBuilder_topLineCount(builder, &p, 193));
	// the battle menu's string, cut into its four commands
	uint8_t expected[4][16];
	int32_t sizes[4] = { 0, 0, 0, 0 };
	enc("FIGHT", expected[0], &sizes[0]);
	enc("BAG", expected[1], &sizes[1]);
	static const uint8_t pokemon[] = { 0xCA, 0xC9, 0xC5, 0x1B, 0xC7, 0xC9, 0xC8 };
	memcpy(expected[2], pokemon, sizeof(pokemon));
	sizes[2] = (int32_t) sizeof(pokemon);
	enc("RUN", expected[3], &sizes[3]);
	const struct BattleButtons* buttons = &builder->buttons;
	ASSERT_EQ_INT(4, buttons->labelsSize);
	for (int i = 0; i < 4; ++i) {
		t_context("labels[%d]", i);
		ASSERT_EQ_INT(sizes[i], buttons->labels[i].size);
		ASSERT_EQ_BYTES(expected[i], buttons->labels[i].data, sizes[i]);
	}
	BattleBandBuilder_free(builder);
}

/* aMessageWaitingForAStaysUp's local function inked(state) */
static int32_t inked(struct BattleBandBuilder* builder, const struct BandState* state) {
	uint32_t* pixels = t_alloc(240 * 38 * sizeof(*pixels));
	struct BattleBandBuilder_TextBlock block = BattleBandBuilder_topText(builder, state, 240, 38, pixels);
	expect_picture(t_format("Gen3AssetsRomTest/aMessageWaitingForAStaysUp/firered/printed_%d", (int) state->printed),
	               block.pixels, (unsigned) block.width, (unsigned) block.height);
	int32_t count = 0;
	for (int32_t i = 0; i < block.width * block.height; ++i) {
		if (block.pixels[i] != block.pixels[0]) {
			count++;
		}
	}
	return count;
}

TEST(aMessageWaitingForAStaysUp) {
	struct Gen3Battle* b = battle("firered", "BPRE", 1);
	ASSUME(b != NULL, "FireRed ROM not here");
	struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(builder);
	// "Wild RATTATA appeared!" and its paragraph mark printed: the game waits for A, the message stays up.
	struct BandState s;
	BandState_init(&s, BattleMode_MESSAGE, 0);
	enc("Wild RATTATA appeared", s.text, &s.textSize);
	add(0xFB, s.text, &s.textSize);
	enc("Go", s.text, &s.textSize);
	struct ByteArray text = { s.text, s.textSize };
	int32_t waiting = text.size - 2;
	s.printed = waiting - 1;
	int32_t whole = inked(builder, &s);
	ASSERT_TRUE(whole > 0);
	s.printed = waiting;
	ASSERT_EQ_INT(whole, inked(builder, &s));
	// A pressed: the next paragraph has started, the old one is gone.
	s.printed = waiting + 1;
	int32_t next = inked(builder, &s);
	ASSERT_TRUE(next >= 1 && next < whole);
	uint8_t expected[32];
	int32_t expectedSize = 0;
	enc("Wild RATTATA appeared", expected, &expectedSize);
	uint8_t visible[BandState_TEXT_MAX];
	int32_t size = BattleBandBuilder_visibleLines((struct ByteArray) { text.data, waiting }, visible);
	ASSERT_EQ_INT(expectedSize, size);
	ASSERT_EQ_BYTES(expected, visible, size);
	expectedSize = 0;
	enc("G", expected, &expectedSize);
	size = BattleBandBuilder_visibleLines((struct ByteArray) { text.data, waiting + 1 }, visible);
	ASSERT_EQ_INT(expectedSize, size);
	ASSERT_EQ_BYTES(expected, visible, size);
	BattleBandBuilder_free(builder);
}

TEST(emeraldCommandsMatchTheGame) {
	struct Gen3Battle* b = battle("emerald", "BPEE", 0);
	ASSUME(b != NULL, "Emerald ROM not here");
	ASSUME(t_capture_exists("lv_emerald_act.png"), "captures not here");
	struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(builder);
	struct BandState commands;
	prompt(&commands, 0, "What will", "TORCHIC do?");
	ref("emeraldCommandsMatchTheGame/emerald/commands", BattleBandBuilder_build(builder, &commands));
	struct BandState m;
	moves(&m, 10, 45);
	ref("emeraldCommandsMatchTheGame/emerald/moves", BattleBandBuilder_build(builder, &m));
	BattleBandBuilder_free(builder);
}

TEST(leafGreenAndEveryFrameTypeLoad) {
	struct Gen3Battle* b = battle("leafgreen", "BPGE", 1);
	ASSUME(b != NULL, "LeafGreen ROM not here");
	struct BattleBandBuilder* builder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(builder);
	for (int32_t frame = 0; frame < 10; ++frame) {
		struct BandState s;
		BandState_init(&s, BattleMode_ACTION, frame);
		enc("Go", s.text, &s.textSize);
		s.printed = s.textSize;
		ref(t_format("leafGreenAndEveryFrameTypeLoad/leafgreen/frame_%d", (int) frame), BattleBandBuilder_build(builder, &s));
	}
	BattleBandBuilder_free(builder);
}

TEST(emeraldMoveTypeIconsUseThreeRomPalettes) {
	struct Gen3Battle* em = battle("emerald", "BPEE", 0);
	ASSUME(em != NULL, "Emerald ROM not here");
	ASSERT_NOT_NULL(em->assets);
	ASSERT_TRUE(em->assets->hasMoveTypes);
	ASSERT_TRUE(em->assets->moveTypesTiles.size >= Gen3Assets_TYPES * 256);
	/* Every type maps to one of the 3 palette banks (0..2), and all 3 banks are used. */
	bool usedBank[Gen3Assets_MOVE_TYPE_PALETTES] = { false, false, false };
	for (int32_t t = 0; t < Gen3Assets_TYPES; ++t) {
		int32_t bank = em->assets->moveTypesPalBank[t];
		ASSERT_TRUE(bank >= 0 && bank < Gen3Assets_MOVE_TYPE_PALETTES);
		usedBank[bank] = true;
	}
	ASSERT_TRUE(usedBank[0] && usedBank[1] && usedBank[2]);
	/* Electric (type 13) uses bank 0 with bright yellow highlight (0x3FFF) and yellow body (0x1B5F), not menuInfo's orange 0x0ADF. */
	ASSERT_EQ_INT(0, em->assets->moveTypesPalBank[13]);
	ASSERT_EQ_HEX(0x1B5F, em->assets->moveTypesPalette[1]);
	ASSERT_EQ_HEX(0x3FFF, em->assets->moveTypesPalette[7]);

	/* FireRed and LeafGreen only have the single-palette gMenuInfoElements sheet in their ROMs. */
	struct Gen3Battle* fr = battle("firered", "BPRE", 1);
	if (fr) {
		ASSERT_NOT_NULL(fr->assets);
		ASSERT_FALSE(fr->assets->hasMoveTypes);
	}
	struct Gen3Battle* lg = battle("leafgreen", "BPGE", 1);
	if (lg) {
		ASSERT_NOT_NULL(lg->assets);
		ASSERT_FALSE(lg->assets->hasMoveTypes);
	}
}
