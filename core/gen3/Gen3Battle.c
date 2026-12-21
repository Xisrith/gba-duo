/* Gen3Battle.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Battle.kt (the comments on the types are
 * in Gen3Battle.h). The companion's constants come first here: C needs them before the functions that use them. */
#include "Gen3Battle.h"

#include "BattleBand.h"
#include "Snapshot.h"
#include "kotlin.h"

#include <stdlib.h>
#include <string.h>

/* ---- companion object: the constants ---- */

#define IN_BATTLE 0x02
#define CHOOSE_ACTION 18
#define CHOOSE_YES_NO 19
#define CHOOSE_MOVE 20
static const int32_t MENU_COMMANDS[] = { 21, 22 }; // CONTROLLER_OPENBAG, CONTROLLER_CHOOSEPOKEMON
#define LEARN_MOVE_STATE 0x1F // gBattleScripting.learnMoveState
#define TEXT_PRINTER_SIZE 0x24
#define TEXT_PRINTER_WIN_ID 0x04
#define TEXT_PRINTER_ACTIVE 0x1B
#define B_WIN_OAK_OLD_MAN 24
#define BS_SETBYTE 0x2E
#define BS_WAITSTATE 0x3A
#define BS_YESNOBOX_LEARNMOVE 0x5A
#define BS_YESNOBOX_STOP_LEARNMOVE 0x5B
#define BS_YESNOBOX 0x67
#define BS_TRYGIVECAUGHTMONNICK 0xF3
#define BATTLE_MON_SIZE 0x58
#define MOVES 0x0C
#define TYPE1 0x21
#define TYPE2 0x22
#define PP 0x24
#define NICKNAME 0x30
#define PP_BONUSES 0x3B
#define Gen3Battle_NAME_MAX 10 /* NAME_MAX: with the class's prefix, as <limits.h> has a NAME_MAX of its own */
#define MESSAGE_MAX 300
#define MOVE_COUNT Gen3Battle_MOVE_COUNT
#define MOVE_NAME_SIZE Gen3Battle_MOVE_NAME_SIZE
#define BATTLE_MOVE_SIZE 12

#define OPTIONS 0x14 // SaveBlock2: optionsTextSpeed:3, optionsWindowFrameType:5, ...

// The level-up window (see Gen3LevelUp).
#define LVLBOX_STATE 0x1E // gBattleScripting.drawlvlupboxState
/** 4 draws page 1, 5 waits for it, 6 waits for A; 7 page 2 drawn, 8 waits for A; 9 and 10 close it. */
#define LVLBOX_SHOWN_FIRST 4
#define LVLBOX_SHOWN_LAST 8
#define LVLBOX_PAGE_2 7
#define EXP_GETTER 0x10 // gBattleStruct->expGetterMonId
#define BEFORE_LVL_UP 0x10 // gBattleResources->beforeLvlUp
#define PARTY_SIZE 6
#define PARTY_MON_SIZE 100
#define PARTY_STATS 0x58
/** The window's order (HP, ATK, DEF, SP. ATK, SP. DEF, SPEED) in the game's stat order (HP ATK DEF SPEED SPATK SPDEF). */
static const int32_t LEVEL_UP_ORDER[] = { 0, 1, 2, 4, 5, 3 };

/* ---- BattleMode, BattleMove, BattleView ---- */

const char* BattleMode_name(enum BattleMode mode) {
	switch (mode) {
	case BattleMode_MESSAGE:
		return "MESSAGE";
	case BattleMode_ACTION:
		return "ACTION";
	case BattleMode_MOVES:
		return "MOVES";
	case BattleMode_LEVEL_UP:
		return "LEVEL_UP";
	case BattleMode_YES_NO:
		return "YES_NO";
	}
	return "?";
}

bool BattleMove_equals(const struct BattleMove* a, const struct BattleMove* b) {
	return strcmp(a->name, b->name) == 0 && a->type == b->type && a->pp == b->pp && a->maxPp == b->maxPp &&
	       a->power == b->power && a->effect == b->effect;
}

bool BattleView_equals(const struct BattleView* a, const struct BattleView* b) {
	if (a->mode != b->mode || strcmp(a->message, b->message) != 0 || strcmp(a->monName, b->monName) != 0 ||
	    a->actionCursor != b->actionCursor || a->movesSize != b->movesSize || a->moveCursor != b->moveCursor ||
	    a->yesNoCursor != b->yesNoCursor) {
		return false;
	}
	for (int32_t i = 0; i < a->movesSize; ++i) {
		if (!BattleMove_equals(&a->moves[i], &b->moves[i])) {
			return false;
		}
	}
	return true;
}

/* ---- RamView ---- */

/** Little-endian reads of game addresses from a snapshot slot. C: the slot is the struct Gen3Mem (Snapshot_get). */

static int32_t offset(int64_t address) {
	return Snapshot_ramOffset(address);
}

static int32_t u8(const struct Gen3Mem* b, int64_t address) {
	int32_t it = offset(address);
	return it < 0 ? 0 : Snapshot_get(b, it) & 0xFF;
}

static int32_t u16(const struct Gen3Mem* b, int64_t address) {
	int32_t it = offset(address);
	return it < 0 ? 0 : (Snapshot_get(b, it) | (Snapshot_get(b, it + 1) << 8)) & 0xFFFF;
}

static int64_t u32(const struct Gen3Mem* b, int64_t address) {
	int32_t it = offset(address);
	if (it < 0) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(b, it) | ((uint32_t) Snapshot_get(b, it + 1) << 8) |
	                  ((uint32_t) Snapshot_get(b, it + 2) << 16) | ((uint32_t) Snapshot_get(b, it + 3) << 24));
}

/* ---- Gen3Battle ---- */

/* newBandBuilder's lambdas: { id -> moveNameBytes.getOrElse(id) { moveNameBytes[0] } } and ::moveType. */
static struct ByteArray moveNamesOf(const void* context, int32_t id) {
	const struct Gen3Battle* battle = context;
	int32_t at = id >= 0 && id < MOVE_COUNT ? id : 0;
	return (struct ByteArray) { battle->moveNameBytes[at], battle->moveNameBytesSize[at] };
}

static int32_t moveTypeOf(const void* context, int32_t id) {
	return Gen3Battle_moveType(context, id);
}

struct BattleBandBuilder* Gen3Battle_newBandBuilder(const struct Gen3Battle* battle) {
	if (!battle->assets) {
		return NULL;
	}
	struct BattleBandBuilder* builder = malloc(sizeof(*builder));
	if (!builder || !BattleBandBuilder_init(builder, battle->assets, moveNamesOf, moveTypeOf, battle)) {
		free(builder);
		return NULL;
	}
	return builder;
}

int32_t Gen3Battle_moveType(const struct Gen3Battle* battle, int32_t id) {
	return id >= 0 && id < MOVE_COUNT ? (battle->moveData[id] >> 8) & 0xFF : 0;
}

static bool modeOf(const struct Gen3Battle* battle, const struct Gen3Mem* s, enum BattleMode* out);
static bool yesNoActive(const struct Gen3Battle* battle, const struct Gen3Mem* s, int32_t* cursorOut);

/* bandState's local function string(address, max): into out (max bytes of room); returns the count. */
static int32_t string(const struct Gen3Mem* s, int64_t address, int32_t max, uint8_t* out) {
	int32_t size = 0;
	for (int32_t i = 0; i < max; ++i) {
		int32_t b = u8(s, address + i);
		if (b == 0xFF) {
			break;
		}
		out[size++] = (uint8_t) b;
	}
	return size;
}

static int32_t printerOffset(const struct Gen3Mem* s, int64_t printer, int64_t battleText, int32_t size) {
	int32_t printed = (int32_t) (uint32_t) (uint64_t) (u32(s, printer) - battleText); /* .toInt() */
	if (printed < 0 || printed > size + 1) {
		return -1;
	}
	return printed < size ? printed : size;
}

/* FR/LG's Oak and Viridian Old Man battle tutorials print gDisplayedStringBattle on B_WIN_OAK_OLD_MAN (windowId 24,
 * sTextPrinters[24]) rather than B_WIN_MSG (sTextPrinters[0]), leaving sTextPrinters[0] frozen on the previous string's
 * end offset. Check whichever printer is active (or just finished printing this string). */
static int32_t messagePrinted(const struct Gen3Mem* s, int64_t textPrinters, int64_t battleText, int32_t size) {
	int64_t oakPrinter = textPrinters + (int64_t) B_WIN_OAK_OLD_MAN * TEXT_PRINTER_SIZE;
	bool hasOak = u8(s, oakPrinter + TEXT_PRINTER_WIN_ID) == B_WIN_OAK_OLD_MAN;
	if (u8(s, textPrinters + TEXT_PRINTER_ACTIVE) != 0) {
		int32_t p = printerOffset(s, textPrinters, battleText, size);
		return p >= 0 ? p : 0;
	}
	if (hasOak && u8(s, oakPrinter + TEXT_PRINTER_ACTIVE) != 0) {
		int32_t p = printerOffset(s, oakPrinter, battleText, size);
		return p >= 0 ? p : 0;
	}
	int32_t p0 = printerOffset(s, textPrinters, battleText, size);
	if (hasOak) {
		int32_t pOak = printerOffset(s, oakPrinter, battleText, size);
		if (pOak == size && p0 != size) {
			return size;
		}
		if (p0 < 0 && pOak >= 0) {
			return pOak;
		}
	}
	return p0 >= 0 ? p0 : 0;
}

static void levelUpStats(const struct Gen3Battle* battle, const struct Gen3Mem* s, int32_t* page, int32_t* stats,
                         int32_t* statsSize);

bool Gen3Battle_bandState(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, struct BandState* out) {
	const struct Gen3Game* game = battle->game;
	const struct Gen3UiAddresses* ui = game->ui;
	if (!ui) {
		return false;
	}
	const struct Gen3Mem* s = snapshot;
	enum BattleMode mode;
	if (!modeOf(battle, s, &mode)) {
		return false;
	}
	int64_t saveBlock2 = u32(s, ui->saveBlock2Ptr);
	int32_t frameType = (u16(s, saveBlock2 + OPTIONS) >> 3) & 0x1F;
	BandState_init(out, mode, frameType);
	switch (mode) {
	case BattleMode_ACTION:
		out->textSize = string(s, game->battleText, MESSAGE_MAX, out->text);
		out->printed = out->textSize;
		out->actionCursor = u8(s, game->actionCursor) & 3;
		break;
	case BattleMode_MOVES: {
		// ChooseMoveStruct at gBattleBufferA[0][4]: what the game's own move menu shows.
		int64_t info = game->bufferA + 4;
		int32_t cursor = u8(s, game->moveCursor) & 3;
		for (int32_t it = 0; it < 4; ++it) {
			out->moves[it] = u16(s, info + it * 2);
		}
		out->movesSize = 4;
		int32_t move = out->moves[cursor];
		out->moveCursor = cursor;
		out->pp = u8(s, info + 8 + cursor);
		out->maxPp = u8(s, info + 12 + cursor);
		out->moveType = Gen3Battle_moveType(battle, move);
		for (int32_t it = 0; it < 4; ++it) {
			out->pps[it] = u8(s, info + 8 + it);
		}
		out->ppsSize = 4;
		for (int32_t it = 0; it < 4; ++it) {
			out->maxPps[it] = u8(s, info + 12 + it);
		}
		out->maxPpsSize = 4;
		break;
	}
	case BattleMode_LEVEL_UP: {
		int32_t page;
		levelUpStats(battle, s, &page, out->levelUpStats, &out->levelUpStatsSize);
		out->textSize = string(s, game->battleText, MESSAGE_MAX, out->text);
		out->printed = out->textSize;
		out->levelUpPage = page;
		break;
	}
	case BattleMode_YES_NO: {
		int32_t cursor = 0;
		yesNoActive(battle, s, &cursor);
		out->textSize = string(s, game->battleText, MESSAGE_MAX, out->text);
		out->printed = out->textSize;
		out->yesNoCursor = cursor;
		break;
	}
	case BattleMode_MESSAGE: {
		// The whole message, and how far the game has printed it: its text printer's current character.
		out->textSize = string(s, game->battleText, MESSAGE_MAX, out->text);
		// Done printing, the printer has stepped past the end mark: the whole message.
		out->printed = messagePrinted(s, ui->textPrinters, game->battleText, out->textSize);
		break;
	}
	}
	return true;
}

/* C: the Pair's page into page, the List into stats (6 of room) and its size. */
static void levelUpStats(const struct Gen3Battle* battle, const struct Gen3Mem* s, int32_t* page, int32_t* stats,
                         int32_t* statsSize) {
	const struct Gen3LevelUp* lu = battle->game->levelUp;
	if (!lu) {
		*page = 1;
		*statsSize = 0;
		return;
	}
	*page = u8(s, lu->battleScripting + LVLBOX_STATE) >= LVLBOX_PAGE_2 ? 2 : 1;
	int32_t getter = kt_coerce_in(u8(s, u32(s, lu->battleStruct) + EXP_GETTER), 0, PARTY_SIZE - 1);
	int64_t before = u32(s, u32(s, lu->battleResources) + BEFORE_LVL_UP);
	int64_t mon = lu->party + getter * PARTY_MON_SIZE + PARTY_STATS;
	for (int32_t i = 0; i < 6; ++i) {
		int32_t stat = LEVEL_UP_ORDER[i];
		int32_t now = u16(s, mon + stat * 2);
		stats[i] = *page == 2 ? now : now - u16(s, before + stat * 2);
	}
	*statsSize = 6;
}

bool Gen3Battle_levelUpPopup(const struct Gen3Battle* battle, const struct Gen3Mem* mem) {
	const struct Gen3Game* game = battle->game;
	const struct Gen3LevelUp* lu = game->levelUp;
	if (!lu) {
		return false;
	}
	if (gen3_read32(mem, game->gMain + 4) != game->battleMainCb2) {
		return false;
	}
	int64_t instr = gen3_read32(mem, lu->scriptInstr);
	return instr >= lu->script && instr <= Gen3LevelUp_drawBox(lu);
}

static bool romByte(const struct Gen3Battle* battle, const struct Gen3Mem* s, int64_t address, uint8_t* out) {
	const uint8_t* p = s ? gen3_rom_bytes(s, address, 1) : NULL;
	if (p) {
		*out = p[0];
		return true;
	}
	if (!battle->rom || address < 0x08000000) {
		return false;
	}
	uint64_t off = (uint64_t) (address - 0x08000000);
	if (off >= battle->romSize) {
		return false;
	}
	*out = battle->rom[off];
	return true;
}

static bool isYesNoOpcode(uint8_t op) {
	return op == BS_YESNOBOX || op == BS_YESNOBOX_LEARNMOVE || op == BS_YESNOBOX_STOP_LEARNMOVE ||
	       op == BS_TRYGIVECAUGHTMONNICK;
}

static bool yesNoActive(const struct Gen3Battle* battle, const struct Gen3Mem* s, int32_t* cursorOut) {
	const struct Gen3Game* game = battle->game;
	if (game->yesNoCursor != 0 && (u32(s, game->execFlags) & 1) != 0 && u8(s, game->bufferA) == CHOOSE_YES_NO) {
		*cursorOut = u8(s, game->yesNoCursor) & 1;
		return true;
	}
	const struct Gen3LevelUp* lu = game->levelUp;
	if (!lu || game->battleCommunication == 0) {
		return false;
	}
	int64_t instr = u32(s, lu->scriptInstr);
	uint8_t op;
	if (!romByte(battle, s, instr, &op)) {
		return false;
	}
	if ((op == BS_YESNOBOX || op == BS_TRYGIVECAUGHTMONNICK) && u8(s, game->battleCommunication) == 1) {
		*cursorOut = u8(s, game->battleCommunication + 1) & 1;
		return true;
	}
	if ((op == BS_YESNOBOX_LEARNMOVE || op == BS_YESNOBOX_STOP_LEARNMOVE) &&
	    u8(s, lu->battleScripting + LEARN_MOVE_STATE) == 1) {
		*cursorOut = u8(s, game->battleCommunication + 1) & 1;
		return true;
	}
	return false;
}

bool Gen3Battle_yesNoPopup(const struct Gen3Battle* battle, const struct Gen3Mem* mem) {
	const struct Gen3Game* game = battle->game;
	if (gen3_read32(mem, game->gMain + 4) != game->battleMainCb2) {
		return false;
	}
	if (game->yesNoCursor != 0 && (gen3_read32(mem, game->execFlags) & 1) != 0 &&
	    gen3_read8(mem, game->bufferA) == CHOOSE_YES_NO) {
		return true;
	}
	const struct Gen3LevelUp* lu = game->levelUp;
	if (!lu || game->battleCommunication == 0) {
		return false;
	}
	int64_t instr = gen3_read32(mem, lu->scriptInstr);
	uint8_t op;
	if (!romByte(battle, mem, instr, &op)) {
		return false;
	}
	if (op == BS_YESNOBOX || op == BS_YESNOBOX_STOP_LEARNMOVE) {
		return true;
	}
	if (op == BS_TRYGIVECAUGHTMONNICK) {
		int32_t st = gen3_read8(mem, game->battleCommunication);
		return st == 0 || st == 1;
	}
	if (op == BS_YESNOBOX_LEARNMOVE) {
		int32_t st = gen3_read8(mem, lu->battleScripting + LEARN_MOVE_STATE);
		return st == 0 || st == 1 || st == 4;
	}
	/* Look ahead past waitstate / setbyte while the preceding printstring prints so the hold is on before
	 * HandleBattleWindow(YESNOBOX_X_Y, 0) ever draws B_WIN_YESNO on the top screen. */
	if (op == BS_WAITSTATE) {
		instr += 1;
		if (!romByte(battle, mem, instr, &op)) {
			return false;
		}
	}
	if (op == BS_SETBYTE) {
		uint8_t nextOp;
		if (romByte(battle, mem, instr + 6, &nextOp) && isYesNoOpcode(nextOp)) {
			return true;
		}
	}
	return false;
}

bool Gen3Battle_isBattleScene(const struct Gen3Battle* battle, const struct Gen3Mem* mem) {
	const struct Gen3Game* game = battle->game;
	return (gen3_read8(mem, game->gMain + game->inBattleOffset) & IN_BATTLE) != 0 &&
	       gen3_read32(mem, game->gMain + 4) == game->battleMainCb2;
}

bool Gen3Battle_helpActive(const struct Gen3Battle* battle, const struct Gen3Mem* mem) {
	const struct Gen3Menus* menus = battle->game->menus;
	return menus && menus->helpActive != 0 && gen3_read8(mem, menus->helpActive) != 0;
}

int32_t Gen3Battle_titleTopMode(const struct Gen3Battle* battle, const struct Gen3Mem* mem) {
	const struct Gen3Game* game = battle->game;
	const struct TitleTop* tt = game->titleTop;
	if (!tt) {
		return TitleTop_NONE;
	}
	int64_t cb2 = gen3_read32(mem, game->gMain + 4);
	if (cb2 == tt->titleInitCb2 || cb2 == tt->titleMainCb2 || (tt->titleExitCb2 != 0 && cb2 == tt->titleExitCb2)) {
		return tt->titleMode;
	}
	if (cb2 == tt->menuInitCb2 || cb2 == tt->menuMainCb2) {
		return TitleTop_MAIN_MENU_MODE;
	}
	return TitleTop_NONE;
}

void Gen3Battle_stepMenus(const struct Gen3Battle* battle, struct MenuMirror* mirror, const struct Gen3Mem* mem) {
	const struct Gen3Game* game = battle->game;
	const struct Gen3Menus* menus = game->menus;
	if (!menus) {
		return;
	}
	if (Gen3Battle_helpActive(battle, mem)) {
		MenuMirror_stepHelp(mirror, true);
		return;
	}
	MenuMirror_stepHelp(mirror, false);
	const struct MenuScreens* screens = &menus->screens;
	int64_t callback2 = gen3_read32(mem, game->gMain + 4);
	bool settled = Gen3Menus_fadeSettled(gen3_read32(mem, menus->paletteFade + 4));
	bool inBattle = (gen3_read8(mem, game->gMain + game->inBattleOffset) & IN_BATTLE) != 0;
	bool fromBattle = inBattle && screens->battleCommandsSize > 0 && (gen3_read32(mem, game->execFlags) & 1) != 0 &&
	                  kt_contains_i32(screens->battleCommands, screens->battleCommandsSize, gen3_read8(mem, game->bufferA));
	bool fromStartMenu = screens->startMenuCallbacksSize > 0 &&
	                     kt_contains_i64(screens->startMenuCallbacks, screens->startMenuCallbacksSize,
	                                     gen3_read32(mem, menus->startMenuCallback));
	// Only while a fade is under way: either can still be set for a moment once the game is back home.
	bool opening = (fromBattle || fromStartMenu) && !settled;
	bool home = callback2 == game->battleMainCb2 || callback2 == menus->overworldCb2;
	bool popup = inBattle && (Gen3Battle_levelUpPopup(battle, mem) || Gen3Battle_yesNoPopup(battle, mem));
	MenuMirror_step(mirror, MenuScreens_callbacksGet(screens, callback2, NULL), opening, home, settled, popup,
	                kt_contains_i64(menus->scenes, menus->scenesSize, callback2));
}

int32_t Gen3Battle_mirrorPadding(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	if (Gen3Battle_helpActive(battle, snapshot)) {
		return Gen3Menus_BACKDROP;
	}
	const struct Gen3Game* game = battle->game;
	int32_t padding;
	if (game->menus && MenuScreens_callbacksGet(&game->menus->screens, u32(snapshot, game->gMain + 4), &padding)) {
		return padding;
	}
	return -1;
}

bool Gen3Battle_inMenuTransition(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	const struct Gen3Game* game = battle->game;
	const struct Gen3Mem* s = snapshot;
	if ((u8(s, game->gMain + game->inBattleOffset) & IN_BATTLE) == 0) {
		return false;
	}
	return (u32(s, game->execFlags) & 1) != 0 && kt_contains_i32(MENU_COMMANDS, 2, u8(s, game->bufferA));
}

bool Gen3Battle_mode(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, enum BattleMode* out) {
	return modeOf(battle, snapshot, out);
}

static bool modeOf(const struct Gen3Battle* battle, const struct Gen3Mem* s, enum BattleMode* out) {
	const struct Gen3Game* game = battle->game;
	if ((u8(s, game->gMain + game->inBattleOffset) & IN_BATTLE) == 0) {
		return false;
	}
	if (u32(s, game->gMain + 4) != game->battleMainCb2) {
		return false;
	}
	const struct Gen3LevelUp* lu = game->levelUp;
	if (lu) {
		// drawlvlupbox from drawing page 1 until the window is closed (then the banner slides out).
		int32_t state = u8(s, lu->battleScripting + LVLBOX_STATE);
		if (u32(s, lu->scriptInstr) == Gen3LevelUp_drawBox(lu) && state >= LVLBOX_SHOWN_FIRST &&
		    state <= LVLBOX_SHOWN_LAST) {
			*out = BattleMode_LEVEL_UP;
			return true;
		}
	}
	int32_t yesNoCursor = 0;
	if (yesNoActive(battle, s, &yesNoCursor)) {
		*out = BattleMode_YES_NO;
		return true;
	}
	bool busy = (u32(s, game->execFlags) & 1) != 0;
	if (busy && u8(s, game->bufferA) == CHOOSE_ACTION) {
		*out = BattleMode_ACTION;
	} else if (busy && u8(s, game->bufferA) == CHOOSE_MOVE) {
		*out = BattleMode_MOVES;
	} else {
		*out = BattleMode_MESSAGE;
	}
	return true;
}

/* Gen3Text.decode's byteAt over a RamView: the byte at base + i. */
struct RamText {
	const struct Gen3Mem* s;
	int64_t base;
};

static int32_t ramTextAt(const void* context, int32_t i) {
	const struct RamText* t = context;
	return u8(t->s, t->base + i);
}

bool Gen3Battle_read(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot, struct BattleView* out) {
	const struct Gen3Game* game = battle->game;
	const struct Gen3Mem* s = snapshot;
	enum BattleMode mode;
	if (!modeOf(battle, s, &mode)) {
		return false;
	}
	int64_t player = game->battleMons;
	int64_t foe = game->battleMons + BATTLE_MON_SIZE;
	int32_t foeType1 = u8(s, foe + TYPE1);
	int32_t foeType2 = u8(s, foe + TYPE2);
	int32_t ppBonuses = u8(s, player + PP_BONUSES);
	out->movesSize = 0;
	for (int32_t slot = 0; slot < 4; ++slot) {
		int32_t id = u16(s, player + MOVES + slot * 2);
		if (id <= 0 || id >= MOVE_COUNT) {
			continue; /* return@mapNotNull null */
		}
		int32_t data = battle->moveData[id];
		int32_t power = data & 0xFF;
		int32_t type = (data >> 8) & 0xFF;
		int32_t basePp = (data >> 16) & 0xFF;
		int32_t bonus = (ppBonuses >> (slot * 2)) & 3;
		struct BattleMove* move = &out->moves[out->movesSize++];
		memcpy(move->name, battle->moveNames[id], sizeof(move->name));
		move->type = type;
		move->pp = u8(s, player + PP + slot);
		move->maxPp = basePp + basePp * 20 * bonus / 100;
		move->power = power;
		move->effect = power == 0 ? -1 : TypeChart_multiplier(type, foeType1, foeType2);
	}
	out->mode = mode;
	struct RamText message = { s, game->battleText };
	Gen3Text_decode(MESSAGE_MAX, NULL, ramTextAt, &message, out->message, sizeof(out->message));
	struct RamText monName = { s, player + NICKNAME };
	Gen3Text_decode(Gen3Battle_NAME_MAX, NULL, ramTextAt, &monName, out->monName, sizeof(out->monName));
	out->actionCursor = u8(s, game->actionCursor) & 3;
	out->moveCursor = u8(s, game->moveCursor) & 3;
	int32_t yesNoCursor = 0;
	yesNoActive(battle, s, &yesNoCursor);
	out->yesNoCursor = yesNoCursor;
	return true;
}

/* ---- companion object: load ---- */

/* Gen3Text.decode's byteAt over a raw move name: raw[id][it]. */
static int32_t rawAt(const void* context, int32_t i) {
	return ((const uint8_t*) context)[i];
}

struct Gen3Battle* Gen3Battle_load(const struct Gen3Game* game, const struct Gen3Mem* read8, const struct Gen3Mem* rom) {
	struct Gen3Battle* battle = calloc(1, sizeof(*battle));
	if (!battle) {
		return NULL;
	}
	battle->game = game;
	for (int32_t id = 0; id < MOVE_COUNT; ++id) {
		/* (0 until MOVE_NAME_SIZE).map { read8(base + it) }.takeWhile { it != 0xFF } */
		int64_t base = game->moveNames + (int64_t) id * MOVE_NAME_SIZE;
		int32_t size = 0;
		while (size < MOVE_NAME_SIZE) {
			int32_t b = gen3_read8(read8, base + size);
			if (b == 0xFF) {
				break;
			}
			battle->moveNameBytes[id][size++] = (uint8_t) b;
		}
		battle->moveNameBytesSize[id] = size;
	}
	for (int32_t id = 0; id < MOVE_COUNT; ++id) {
		Gen3Text_decode(battle->moveNameBytesSize[id], NULL, rawAt, battle->moveNameBytes[id], battle->moveNames[id],
		                sizeof(battle->moveNames[id]));
	}
	for (int32_t id = 0; id < MOVE_COUNT; ++id) {
		int64_t base = game->battleMoves + (int64_t) id * BATTLE_MOVE_SIZE;
		battle->moveData[id] = gen3_read8(read8, base + 1) | (gen3_read8(read8, base + 2) << 8) |
		                       (gen3_read8(read8, base + 4) << 16);
	}
	battle->assets = rom != NULL && game->ui != NULL ? Gen3Assets_load(game->ui, rom) : NULL;
	const struct Gen3Mem* romSrc = rom != NULL && rom->rom != NULL ? rom : read8;
	if (romSrc != NULL && romSrc->rom != NULL) {
		battle->rom = romSrc->rom;
		battle->romSize = romSrc->romSize;
	}
	return battle;
}

void Gen3Battle_free(struct Gen3Battle* battle) {
	if (!battle) {
		return;
	}
	Gen3Assets_free(battle->assets);
	free(battle);
}

/* ---- TypeChart ---- */

const char* const TypeChart_NAMES[18] = {
	"NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL", "???",
	"FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK",
};

#define SUPER 2
#define NOT_VERY 1
#define IMMUNE 0

/** [attacking type] to { defending type to SUPER / NOT_VERY / IMMUNE }; anything missing is neutral. */
struct TypeChartEntry {
	int32_t key;
	int32_t value;
};

struct TypeChartRow {
	int32_t key;
	const struct TypeChartEntry* value;
	int32_t valueSize;
};

/* `attack to mapOf(defend to factor, ...)`: a row of CHART. */
#define ROW(attack, ...) \
	{ (attack), (const struct TypeChartEntry[]) { __VA_ARGS__ }, \
	  (int32_t) (sizeof((const struct TypeChartEntry[]) { __VA_ARGS__ }) / sizeof(struct TypeChartEntry)) }

static const struct TypeChartRow CHART[] = {
	ROW(0, { 5, NOT_VERY }, { 8, NOT_VERY }, { 7, IMMUNE }),
	ROW(1, { 0, SUPER }, { 2, NOT_VERY }, { 3, NOT_VERY }, { 5, SUPER }, { 6, NOT_VERY }, { 7, IMMUNE }, { 8, SUPER }, { 14, NOT_VERY }, { 15, SUPER }, { 17, SUPER }),
	ROW(2, { 1, SUPER }, { 5, NOT_VERY }, { 6, SUPER }, { 8, NOT_VERY }, { 12, SUPER }, { 13, NOT_VERY }),
	ROW(3, { 3, NOT_VERY }, { 4, NOT_VERY }, { 5, NOT_VERY }, { 7, NOT_VERY }, { 8, IMMUNE }, { 12, SUPER }),
	ROW(4, { 2, IMMUNE }, { 3, SUPER }, { 5, SUPER }, { 6, NOT_VERY }, { 8, SUPER }, { 10, SUPER }, { 12, NOT_VERY }, { 13, SUPER }),
	ROW(5, { 1, NOT_VERY }, { 2, SUPER }, { 4, NOT_VERY }, { 6, SUPER }, { 8, NOT_VERY }, { 10, SUPER }, { 15, SUPER }),
	ROW(6, { 1, NOT_VERY }, { 2, NOT_VERY }, { 3, NOT_VERY }, { 7, NOT_VERY }, { 8, NOT_VERY }, { 10, NOT_VERY }, { 12, SUPER }, { 14, SUPER }, { 17, SUPER }),
	ROW(7, { 0, IMMUNE }, { 7, SUPER }, { 8, NOT_VERY }, { 14, SUPER }, { 17, NOT_VERY }),
	ROW(8, { 5, SUPER }, { 8, NOT_VERY }, { 10, NOT_VERY }, { 11, NOT_VERY }, { 13, NOT_VERY }, { 15, SUPER }),
	ROW(10, { 5, NOT_VERY }, { 6, SUPER }, { 8, SUPER }, { 10, NOT_VERY }, { 11, NOT_VERY }, { 12, SUPER }, { 15, SUPER }, { 16, NOT_VERY }),
	ROW(11, { 4, SUPER }, { 5, SUPER }, { 10, SUPER }, { 11, NOT_VERY }, { 12, NOT_VERY }, { 16, NOT_VERY }),
	ROW(12, { 2, NOT_VERY }, { 3, NOT_VERY }, { 4, SUPER }, { 5, SUPER }, { 6, NOT_VERY }, { 8, NOT_VERY }, { 10, NOT_VERY }, { 11, SUPER }, { 12, NOT_VERY }, { 16, NOT_VERY }),
	ROW(13, { 2, SUPER }, { 4, IMMUNE }, { 11, SUPER }, { 12, NOT_VERY }, { 13, NOT_VERY }, { 16, NOT_VERY }),
	ROW(14, { 1, SUPER }, { 3, SUPER }, { 8, NOT_VERY }, { 14, NOT_VERY }, { 17, IMMUNE }),
	ROW(15, { 2, SUPER }, { 4, SUPER }, { 8, NOT_VERY }, { 10, NOT_VERY }, { 11, NOT_VERY }, { 12, SUPER }, { 15, NOT_VERY }, { 16, SUPER }),
	ROW(16, { 8, NOT_VERY }, { 16, SUPER }),
	ROW(17, { 1, NOT_VERY }, { 7, SUPER }, { 8, NOT_VERY }, { 14, SUPER }, { 17, NOT_VERY }),
};

/* CHART[attack]?.get(defend): false for null. */
static bool chartGet(int32_t attack, int32_t defend, int32_t* value) {
	for (size_t i = 0; i < sizeof(CHART) / sizeof(CHART[0]); ++i) {
		if (CHART[i].key != attack) {
			continue;
		}
		for (int32_t k = 0; k < CHART[i].valueSize; ++k) {
			if (CHART[i].value[k].key == defend) {
				*value = CHART[i].value[k].value;
				return true;
			}
		}
		return false;
	}
	return false;
}

static int32_t factor(int32_t attack, int32_t defend) {
	int32_t value;
	if (!chartGet(attack, defend, &value)) {
		return 2;
	}
	switch (value) {
	case SUPER:
		return 4;
	case NOT_VERY:
		return 1;
	case IMMUNE:
		return 0;
	}
	return 2;
}

int32_t TypeChart_multiplier(int32_t attack, int32_t type1, int32_t type2) {
	int32_t a = factor(attack, type1);
	int32_t b = type2 != type1 ? factor(attack, type2) : 2;
	return a * b;
}
