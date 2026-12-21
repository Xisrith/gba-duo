/* Gen3BattleTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3BattleTest.kt translated.
 *
 * The class's fields are made again for each test (setUp), as JUnit makes a new instance for each: the fake ROM is a
 * ROM image filled with 0xFF (the map's `?: 0xFF`) up to the last byte load reads, and the fake snapshot a zeroed
 * slot. */
#include "t.h"

#include "BattleBand.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "Gen3Text.h"

#include <string.h>

/** The Gen III battle reader against a hand-built snapshot and ROM (FireRed 1.1 addresses). */

static const struct Gen3Game* game;

/* encode(s): s's bytes and the end mark into out; returns the count. */
static int32_t encode(const char* s, uint8_t* out) {
	int32_t n = 0;
	for (const char* ch = s; *ch; ++ch) {
		if (*ch == ' ') {
			out[n++] = 0x00;
		} else if (*ch >= 'A' && *ch <= 'Z') {
			out[n++] = (uint8_t) (0xBB + (*ch - 'A'));
		} else if (*ch >= 'a' && *ch <= 'z') {
			out[n++] = (uint8_t) (0xD5 + (*ch - 'a'));
		} else if (*ch == '?') {
			out[n++] = 0xAC;
		} else {
			FAIL("no code for %c", *ch);
		}
	}
	out[n++] = 0xFF;
	return n;
}

// ---- a fake ROM with two moves: 33 TACKLE (normal, 35 PP, power 35) and 55 WATER GUN (water, 25 PP, power 40)
static uint8_t* rom;
static struct T_Capture* romMem;
static struct Gen3Battle* battle;

static void romPut(int64_t address, int32_t value) {
	rom[address - 0x08000000] = (uint8_t) value;
}

static void name(int32_t id, const char* s) {
	uint8_t bytes[64];
	int32_t n = encode(s, bytes);
	for (int32_t i = 0; i < n; ++i) {
		romPut(game->moveNames + id * 13LL + i, bytes[i]);
	}
}

static void data(int32_t id, int32_t power, int32_t type, int32_t pp) {
	int64_t base = game->battleMoves + id * 12LL;
	romPut(base + 1, power);
	romPut(base + 2, type);
	romPut(base + 4, pp);
}

// ---- a fake snapshot
static struct T_Capture* snap;

static uint8_t* at(int64_t address) {
	return address >= 0x03000000 ? snap->bytes + T_SNAPSHOT_OFF_IWRAM + (address - 0x03000000)
	                             : snap->bytes + T_SNAPSHOT_OFF_EWRAM + (address - 0x02000000);
}

static void put8(int64_t a, int32_t v) {
	at(a)[0] = (uint8_t) v;
}

static void put16(int64_t a, int32_t v) {
	at(a)[0] = (uint8_t) v;
	at(a)[1] = (uint8_t) (v >> 8);
}

static void put32(int64_t a, int64_t v) {
	for (int k = 0; k < 4; ++k) {
		at(a)[k] = (uint8_t) ((uint64_t) v >> (8 * k));
	}
}

static void putText(int64_t a, const char* s) {
	uint8_t bytes[64];
	int32_t n = encode(s, bytes);
	for (int32_t i = 0; i < n; ++i) {
		put8(a + i, bytes[i]);
	}
}

static void freeBattle(void) {
	Gen3Battle_free(battle);
	battle = NULL;
}

static void setUp(void) {
	game = Gen3Game_detect("BPRE", 1);
	ASSERT_NOT_NULL(game);
	size_t size = (size_t) (game->battleMoves + 355 * 12LL - 0x08000000);
	rom = t_alloc(size);
	memset(rom, 0xFF, size);
	name(33, "TACKLE");
	data(33, 35, 0, 35);
	name(55, "WATER GUN");
	data(55, 40, 11, 25);
	romMem = t_capture_blank();
	romMem->mem.rom = rom;
	romMem->mem.romSize = size;
	freeBattle();
	battle = Gen3Battle_load(game, &romMem->mem, NULL);
	ASSERT_NOT_NULL(battle);
	snap = t_capture_blank();
}

static void inBattle(void) {
	put8(game->gMain + game->inBattleOffset, 0x02);
	put32(game->gMain + 4, game->battleMainCb2);
	int64_t player = game->battleMons;
	put16(player + 0x0C, 33);
	put16(player + 0x0E, 55);
	put8(player + 0x24, 35);
	put8(player + 0x25, 3);
	put8(player + 0x3B, 4); // one PP Up on the second move
	putText(player + 0x30, "SQUIRTLE");
	int64_t foe = game->battleMons + 0x58;
	put8(foe + 0x21, 10); // FIRE
	put8(foe + 0x22, 10);
	putText(game->battleText, "What will SQUIRTLE do?");
}

TEST(nothingOutsideTheBattleScene) {
	setUp();
	struct BattleView v;
	ASSERT_FALSE(Gen3Battle_read(battle, &snap->mem, &v));
	put8(game->gMain + game->inBattleOffset, 0x02); // in battle, but the Bag is open (another callback)
	put32(game->gMain + 4, 0x08123457);
	ASSERT_FALSE(Gen3Battle_read(battle, &snap->mem, &v));
	freeBattle();
}

TEST(theActionMenuWithItsCursor) {
	setUp();
	inBattle();
	put32(game->execFlags, 1);
	put8(game->bufferA, 18);
	put8(game->actionCursor, 3);
	struct BattleView v;
	ASSERT_TRUE(Gen3Battle_read(battle, &snap->mem, &v));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_ACTION), BattleMode_name(v.mode));
	ASSERT_EQ_INT(3, v.actionCursor);
	ASSERT_EQ_STR("SQUIRTLE", v.monName);
	ASSERT_EQ_STR("What will SQUIRTLE do?", v.message);
	freeBattle();
}

TEST(theMoveListWithPpTypesAndEffectiveness) {
	setUp();
	inBattle();
	put32(game->execFlags, 1);
	put8(game->bufferA, 20);
	put8(game->moveCursor, 1);
	struct BattleView v;
	ASSERT_TRUE(Gen3Battle_read(battle, &snap->mem, &v));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_MOVES), BattleMode_name(v.mode));
	ASSERT_EQ_INT(1, v.moveCursor);
	ASSERT_EQ_INT(2, v.movesSize);
	struct BattleMove tackle = { "TACKLE", 0, 35, 35, 35, 4 };
	ASSERT_TRUE(BattleMove_equals(&tackle, &v.moves[0]));
	// 25 base PP with one PP Up is 30; water on fire is super effective (x2 = 8 in quarters)
	struct BattleMove waterGun = { "WATER GUN", 11, 3, 30, 40, 8 };
	ASSERT_TRUE(BattleMove_equals(&waterGun, &v.moves[1]));
	freeBattle();
}

/** Pidgey's level-up: stats before (HP ATK DEF SPEED SPATK SPDEF) 30 17 16 18 15 14, after 33 19 17 20 16 15. */
static void levelUp(int32_t state) {
	inBattle();
	const struct Gen3LevelUp* lu = game->levelUp;
	putText(game->battleText, "PIDGEY grew to");
	put32(lu->scriptInstr, Gen3LevelUp_drawBox(lu));
	put8(lu->battleScripting + 0x1E, state);
	put32(lu->battleStruct, 0x02010000);
	put8(0x02010000LL + 0x10, 2); // the third party Pokémon
	put32(lu->battleResources, 0x02011000);
	put32(0x02011000LL + 0x10, 0x02012000);
	static const int32_t before[] = { 30, 17, 16, 18, 15, 14 };
	static const int32_t after[] = { 33, 19, 17, 20, 16, 15 };
	for (int32_t i = 0; i < 6; ++i) {
		put16(0x02012000LL + i * 2, before[i]);
	}
	for (int32_t i = 0; i < 6; ++i) {
		put16(lu->party + 200 + 0x58 + i * 2, after[i]);
	}
}

TEST(theLevelUpWindowsTwoPages) {
	setUp();
	for (int32_t state = 4; state <= 6; ++state) { // drawing page 1, waiting for it, waiting for A
		levelUp(state);
		struct BandState s;
		ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &s));
		ASSERT_EQ_STR(BattleMode_name(BattleMode_LEVEL_UP), BattleMode_name(s.mode));
		ASSERT_EQ_INT(1, s.levelUpPage);
		// the window's order: MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED
		ASSERT_EQ_INTS(T_INTS(3, 2, 1, 1, 1, 2), s.levelUpStats, s.levelUpStatsSize);
		ASSERT_EQ_INT(s.textSize, s.printed); // the message stays up whole
	}
	for (int32_t state = 7; state <= 8; ++state) {
		levelUp(state);
		struct BandState s;
		ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &s));
		ASSERT_EQ_INT(2, s.levelUpPage);
		ASSERT_EQ_INTS(T_INTS(33, 19, 17, 16, 15, 20), s.levelUpStats, s.levelUpStatsSize);
	}
	freeBattle();
}

/* assertEquals(BattleMode.MESSAGE, battle.mode(snap)) */
static void assertMessage(void) {
	enum BattleMode mode;
	ASSERT_TRUE(Gen3Battle_mode(battle, &snap->mem, &mode));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_MESSAGE), BattleMode_name(mode));
}

TEST(theLevelUpWindowOutsideItsPagesIsAMessage) {
	setUp();
	static const int32_t states[] = { 1, 2, 3, 9, 10 };
	for (int k = 0; k < 5; ++k) {
		levelUp(states[k]);
		assertMessage();
	}
	levelUp(8);
	put32(game->levelUp->scriptInstr, Gen3LevelUp_drawBox(game->levelUp) + 1);
	assertMessage();
	freeBattle();
}

TEST(aMessageWhileTheControllerIsBusyElsewhere) {
	setUp();
	inBattle();
	put32(game->execFlags, 0);
	struct BattleView v;
	ASSERT_TRUE(Gen3Battle_read(battle, &snap->mem, &v));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_MESSAGE), BattleMode_name(v.mode));
	freeBattle();
}

TEST(battleYesNoPromptAndTopHold) {
	setUp();
	inBattle();
	const struct Gen3LevelUp* lu = game->levelUp;
	/* Place synthetic battle script bytes in the fake ROM at a free offset before moveNames:
	 *   +0: 0x3A (waitstate), +1..+6: 0x2E <4-byte addr> 0x00 (setbyte), +7: 0x67 (yesnobox)
	 *   +8: 0xF3 (trygivecaughtmonnick), +9: 0x5A (yesnoboxlearnmove), +10: 0x5B (yesnoboxstoplearningmove),
	 *   +11: 0x00 (other opcode) */
	int64_t scriptBase = 0x08001000;
	romPut(scriptBase + 0, 0x3A);
	romPut(scriptBase + 1, 0x2E);
	romPut(scriptBase + 7, 0x67);
	romPut(scriptBase + 8, 0xF3);
	romPut(scriptBase + 9, 0x5A);
	romPut(scriptBase + 10, 0x5B);
	romPut(scriptBase + 11, 0x00);

	/* While printstring is still printing before waitstate/setbyte -> yesnobox: mode is MESSAGE, top already holds. */
	put32(lu->scriptInstr, scriptBase + 0);
	assertMessage();
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	put32(lu->scriptInstr, scriptBase + 1);
	assertMessage();
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));

	/* Cmd_yesnobox (0x67): state 0 holds top (still MESSAGE); state 1 activates YES_NO with cursor 0/1. */
	put32(lu->scriptInstr, scriptBase + 7);
	put8(game->battleCommunication, 0);
	assertMessage();
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	put8(game->battleCommunication, 1);
	put8(game->battleCommunication + 1, 0);
	struct BattleView v;
	ASSERT_TRUE(Gen3Battle_read(battle, &snap->mem, &v));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_YES_NO), BattleMode_name(v.mode));
	ASSERT_EQ_INT(0, v.yesNoCursor);
	struct BandState bs;
	ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &bs));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_YES_NO), BattleMode_name(bs.mode));
	ASSERT_EQ_INT(0, bs.yesNoCursor);
	ASSERT_EQ_INT(bs.textSize, bs.printed);
	put8(game->battleCommunication + 1, 1);
	ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &bs));
	ASSERT_EQ_INT(1, bs.yesNoCursor);

	/* Cmd_trygivecaughtmonnick (0xF3): active at state 1, inactive at state 2/4. */
	put32(lu->scriptInstr, scriptBase + 8);
	put8(game->battleCommunication, 1);
	enum BattleMode mode;
	ASSERT_TRUE(Gen3Battle_mode(battle, &snap->mem, &mode));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_YES_NO), BattleMode_name(mode));
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	put8(game->battleCommunication, 4);
	assertMessage();
	ASSERT_FALSE(Gen3Battle_yesNoPopup(battle, &snap->mem));

	/* Cmd_yesnoboxlearnmove (0x5A) and Cmd_yesnoboxstoplearningmove (0x5B) use gBattleScripting.learnMoveState (+0x1F). */
	put32(lu->scriptInstr, scriptBase + 9);
	put8(lu->battleScripting + 0x1F, 1);
	ASSERT_TRUE(Gen3Battle_mode(battle, &snap->mem, &mode));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_YES_NO), BattleMode_name(mode));
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	put8(lu->battleScripting + 0x1F, 2);
	assertMessage();
	ASSERT_FALSE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	put8(lu->battleScripting + 0x1F, 4);
	assertMessage();
	ASSERT_TRUE(Gen3Battle_yesNoPopup(battle, &snap->mem));

	put32(lu->scriptInstr, scriptBase + 10);
	put8(lu->battleScripting + 0x1F, 1);
	ASSERT_TRUE(Gen3Battle_mode(battle, &snap->mem, &mode));
	ASSERT_EQ_STR(BattleMode_name(BattleMode_YES_NO), BattleMode_name(mode));

	/* Unrelated opcode: neither YES_NO nor top hold. */
	put32(lu->scriptInstr, scriptBase + 11);
	assertMessage();
	ASSERT_FALSE(Gen3Battle_yesNoPopup(battle, &snap->mem));
	freeBattle();
}

TEST(oakTutorialMessageTracksWindow24Printer) {
	setUp();
	inBattle();
	put32(game->execFlags, 0);
	/* Put a 32-byte message in gDisplayedStringBattle while sTextPrinters[0] stays frozen at +15
	 * (left over from "Go! BULBASAUR!") and sTextPrinters[24] (B_WIN_OAK_OLD_MAN) actively prints. */
	for (int32_t i = 0; i < 32; ++i) {
		put8(game->battleText + i, 0xBB);
	}
	put8(game->battleText + 32, 0xFF);
	int64_t p0 = game->ui->textPrinters;
	int64_t p24 = p0 + 24 * 0x24;
	put32(p0, game->battleText + 15);
	put8(p0 + 0x04, 0);
	put8(p0 + 0x1B, 0);
	put32(p24, game->battleText + 9);
	put8(p24 + 0x04, 24);
	put8(p24 + 0x1B, 1);

	struct BandState bs;
	ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &bs));
	ASSERT_EQ_INT(9, bs.printed);

	/* Advances through the tutorial message even though sTextPrinters[0] never moves. */
	put32(p24, game->battleText + 28);
	ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &bs));
	ASSERT_EQ_INT(28, bs.printed);

	/* Once sTextPrinters[24] finishes (active=0, currentChar=end+1), full message stays shown. */
	put32(p24, game->battleText + 33);
	put8(p24 + 0x1B, 0);
	ASSERT_TRUE(Gen3Battle_bandState(battle, &snap->mem, &bs));
	ASSERT_EQ_INT(32, bs.printed);
	freeBattle();
}

TEST(typeChartCombinesBothTypes) {
	ASSERT_EQ_INT(16, TypeChart_multiplier(11, 10, 5)); // water on fire/rock: x4
	ASSERT_EQ_INT(0, TypeChart_multiplier(0, 7, 7));    // normal on ghost: no effect
	ASSERT_EQ_INT(4, TypeChart_multiplier(10, 11, 12)); // fire on water/grass: x1/2 * x2 = neutral
	ASSERT_EQ_INT(1, TypeChart_multiplier(10, 10, 11)); // fire on fire/water: x1/4
}

static int32_t ints_at(const void* context, int32_t i) {
	return ((const int32_t*) context)[i];
}

TEST(textSkipsControlCodesAndBreaksLines) {
	static const int32_t bytes[] = { 0xC1, 0xE3, 0xFE, 0xFC, 0x01, 0x02, 0xC1, 0xE3, 0xFF };
	int32_t size = (int32_t) (sizeof(bytes) / sizeof(bytes[0]));
	char text[Gen3Text_DECODE_BYTES(sizeof(bytes) / sizeof(bytes[0]), 1)];
	Gen3Text_decode(size, NULL, ints_at, bytes, text, sizeof(text));
	ASSERT_EQ_STR("Go\nGo", text);
}
