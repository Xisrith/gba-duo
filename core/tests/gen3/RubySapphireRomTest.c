/* RubySapphireRomTest.c: Ruby and Sapphire 1.2's rebuilt bottom screen, from their own ROMs and memory.
 *
 * Not a translation (the Kotlin oracle had no Ruby / Sapphire art): the reference pictures under
 * "RubySapphireRomTest/" were recorded by the C code once they had been looked at (tests/README.md: recording new
 * pictures). The captures are duo-run --snap files of the research states (GEN3_CAPTURES/rs_*.snap): the idle party on
 * Route 101, Birch's battle (the command and move menus, a message as it prints) and a level gained (pages 1 and 2).
 * Needs GEN3_ROMS and GEN3_CAPTURES; skipped where they aren't. */
#include "t.h"

#include "BattleBand.h"
#include "BattleScreen.h"
#include "Gen3Assets.h"
#include "Gen3Battle.h"
#include "Gen3BattleLayout.h"
#include "Gen3Game.h"
#include "Snapshot.h"
#include "kotlin.h"
#include "party/PartyArt.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"

#include <string.h>

struct Release {
	const char* tag; /* t_rom's, and the captures' */
	const char* code;
	/* the level-up window's stats, page 1 (the gains) and page 2, as the captures show them */
	int32_t gains[6];
	int32_t stats[6];
};

static const struct Release releases[] = {
	{ "ruby", "AXVE", { 2, 2, 1, 1, 1, 1 }, { 22, 13, 11, 11, 11, 13 } },
	{ "sapphire", "AXPE", { 0 }, { 0 } }, /* Sapphire's gains are its own: only checked to be shown */
};
#define RELEASES 2

/* The battle the last call loaded (freed by the next: a test may end at a failed assertion). */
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
	const struct Gen3Game* game = Gen3Game_detect(r->code, 2);
	ASSERT_NOT_NULL(game);
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	loaded = Gen3Battle_load(game, &read->mem, &read->mem);
	ASSERT_NOT_NULL(loaded);
	t_context("%s: the battle UI's art", r->tag);
	ASSERT_NOT_NULL(loaded->assets);
	t_context(NULL);
	return loaded;
}

static struct BattleBandBuilder* builderOf(struct Gen3Battle* b) {
	loadedBuilder = Gen3Battle_newBandBuilder(b);
	ASSERT_NOT_NULL(loadedBuilder);
	return loadedBuilder;
}

/* The capture rs_<what>_<release> with the release's ROM under it. */
static struct T_Capture* capture(const struct Release* r, const char* what) {
	struct T_Capture* c = t_capture_snap("rs_%s_%s", what, r->tag);
	if (c) {
		const struct T_Rom* rom = t_rom(r->tag);
		c->mem.rom = rom ? rom->bytes : NULL;
		c->mem.romSize = rom ? rom->size : 0;
	}
	return c;
}

/* The game's characters for A..Z, '.', ' ' (pokeruby charmap.txt). */
static int32_t enc(const char* s, uint8_t* out) {
	int32_t n = 0;
	for (const char* c = s; *c; ++c) {
		out[n++] = (uint8_t) (*c == ' ' ? 0x00 : *c == '.' ? 0xAD : 0xBB + (*c - 'A'));
	}
	return n;
}

static void expectBytes(const char* s, struct ByteArray actual) {
	uint8_t want[32];
	int32_t n = enc(s, want);
	t_context("\"%s\"", s);
	ASSERT_EQ_INT(n, actual.size);
	ASSERT_EQ_BYTES(want, actual.data, n);
	t_context(NULL);
}

TEST(theBattleArtIsTheGamesOwn) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		const struct Gen3Assets* a = b->assets;
		t_context("%s", r->tag);
		// The battle font (font 3), 4bpp in the ROM, as the 2bpp 8x16 glyphs the others have.
		const struct Gen3Font* font = Gen3Assets_fontsGet(a, 3);
		ASSERT_NOT_NULL(font);
		ASSERT_EQ_INT(3, a->normalFont);
		ASSERT_EQ_INT(32, font->glyphBytes);
		ASSERT_EQ_INT(16, font->height);
		ASSERT_EQ_INT(6, Gen3Font_width(font, 0xBB)); // A
		ASSERT_EQ_INT(3, Gen3Font_width(font, 0x00)); // a space
		int letter = 0, shadow = 0;
		for (int32_t y = 0; y < 16; ++y) {
			for (int32_t x = 0; x < 8; ++x) {
				int32_t v = Gen3Font_pixel(font, 0xBB, x, y);
				letter += v == 1;
				shadow += v == 2;
			}
		}
		ASSERT_TRUE(letter > 8 && shadow > 8);
		// The windows battle_controller_player.c prints in.
		ASSERT_EQ_INT(18, a->templates[2].left);
		ASSERT_EQ_INT(35, a->templates[2].top);
		ASSERT_EQ_INT(5, a->templates[2].palette);
		ASSERT_EQ_INT(8, a->typeWindow);
		// "PP" without the "\nTYPE/" after it; no TYPE/ label; the menu's colours set by the strings.
		ASSERT_EQ_INT(10, a->ppLabel.size);
		ASSERT_EQ_INT(0xCA, a->ppLabel.data[8]);
		ASSERT_EQ_INT(0xCA, a->ppLabel.data[9]);
		ASSERT_EQ_INT(0, a->typeLabel.size);
		ASSERT_EQ_INT(0xFC, a->battleMenu.data[0]);
		expectBytes("NORMAL", a->typeNames[0]);
		expectBytes("DRAGON", a->typeNames[16]);
		ASSERT_FALSE(a->hasPpPalette);
		ASSERT_EQ_INTS(T_INTS(0x7FE0, 0x2529, 0x7FFF, 0x675A), a->windowTextPalette + 12, 4);
		ASSERT_EQ_INT(20, a->frameTilesSize);
		ASSERT_EQ_INT(0x00, a->numberPad);
		// The level-up window's names in its order, the padding left out.
		expectBytes("HP", a->levelUpStatNames[0]);
		expectBytes("ATTACK", a->levelUpStatNames[1]);
		expectBytes("DEFENSE", a->levelUpStatNames[2]);
		expectBytes("SPEED", a->levelUpStatNames[5]);
		// The party menu's 19-column slot box as 18 columns, its banks swapped whole.
		ASSERT_TRUE(a->slotBankSwap);
		for (int32_t row = 0; row < 3; ++row) {
			ASSERT_EQ_INT(0x50 + row * 0x10, a->slotWideNoHp[row * 18]);
			ASSERT_EQ_INT(0x51 + row * 0x10, a->slotWideNoHp[row * 18 + 9]);
			ASSERT_EQ_INT(0x53 + row * 0x10, a->slotWideNoHp[row * 18 + 17]);
		}
		// Emerald's type icons (gMoveTypes_Gfx), Ruby / Sapphire's palette numbers.
		ASSERT_TRUE(a->hasMoveTypes);
		for (int32_t t = 0; t < Gen3Assets_TYPES; ++t) {
			ASSERT_TRUE(a->moveTypesPalBank[t] >= 0 && a->moveTypesPalBank[t] < 3);
		}
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

TEST(theBattleReadsTheGamesMemory) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct T_Capture* action = capture(r, "action");
		struct T_Capture* moves = capture(r, "moves");
		struct T_Capture* message = capture(r, "message");
		if (!action || !moves || !message) {
			continue;
		}
		t_context("%s", r->tag);
		struct BandState s;
		ASSERT_TRUE(Gen3Battle_bandState(b, &action->mem, &s));
		ASSERT_EQ_INT(BattleMode_ACTION, s.mode);
		ASSERT_TRUE(s.textSize > 0);
		ASSERT_EQ_INT(s.textSize, s.printed);
		ASSERT_TRUE(Gen3Battle_bandState(b, &moves->mem, &s));
		ASSERT_EQ_INT(BattleMode_MOVES, s.mode);
		ASSERT_EQ_INTS(T_INTS(10, 45, 0, 0), s.moves, s.movesSize); // SCRATCH, GROWL
		ASSERT_EQ_INT(35, s.pps[0]);
		ASSERT_EQ_INT(40, s.maxPps[1]);
		// The message as far as the battle window has taken it (textIndex), not the whole of it.
		ASSERT_TRUE(Gen3Battle_bandState(b, &message->mem, &s));
		ASSERT_EQ_INT(BattleMode_MESSAGE, s.mode);
		ASSERT_TRUE(s.printed > 0 && s.printed < s.textSize);
		for (int page = 1; page <= 2; ++page) {
			struct T_Capture* lv = t_capture_snap("rs_lvup_%s_pg%d", r->tag, page);
			if (!lv) {
				continue;
			}
			ASSERT_TRUE(Gen3Battle_bandState(b, &lv->mem, &s));
			ASSERT_EQ_INT(BattleMode_LEVEL_UP, s.mode);
			ASSERT_EQ_INT(page, s.levelUpPage);
			ASSERT_EQ_INT(6, s.levelUpStatsSize);
			const int32_t* want = page == 1 ? r->gains : r->stats;
			for (int i = 0; i < 6; ++i) {
				if (want[0] != 0) {
					ASSERT_EQ_INT(want[i], s.levelUpStats[i]);
				} else {
					ASSERT_TRUE(s.levelUpStats[i] > 0);
				}
			}
			ASSERT_TRUE(Gen3Battle_levelUpPopup(b, &lv->mem));
		}
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

/* Writes to a capture's IWRAM / EWRAM (the slot as Snapshot.h lays it out). */
static void poke8(struct T_Capture* c, int64_t address, uint32_t v) {
	int32_t at = Snapshot_ramOffset(address);
	ASSERT_TRUE(at >= 0);
	c->bytes[at] = (uint8_t) v;
}

static void poke32(struct T_Capture* c, int64_t address, uint32_t v) {
	for (int b = 0; b < 4; ++b) {
		poke8(c, address + b, v >> (8 * b));
	}
}

/* A battle's memory made by hand: the battle scene running. */
static struct T_Capture* scene(const struct Release* r, const struct Gen3Game* game) {
	struct T_Capture* c = t_capture_blank();
	const struct T_Rom* rom = t_rom(r->tag);
	c->mem.rom = rom->bytes;
	c->mem.romSize = rom->size;
	poke32(c, game->gMain + 4, (uint32_t) game->battleMainCb2);
	poke8(c, game->gMain + game->inBattleOffset, 0x02);
	return c;
}

/* The first byte [op] of the battle scripts' ROM (from BattleScript_LevelUp on): an instruction to point at. */
static int64_t opAt(const struct T_Rom* rom, const struct Gen3Game* game, uint8_t op) {
	for (int64_t a = game->levelUp->script; a < game->levelUp->script + 0x2000; ++a) {
		if (rom->bytes[a - 0x08000000] == op) {
			return a;
		}
	}
	return 0;
}

TEST(theYesNoPromptAndTheMessagesProgress) {
	int checked = 0;
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		const struct Gen3Game* game = b->game;
		const struct T_Rom* rom = t_rom(r->tag);
		t_context("%s", r->tag);
		// yesnobox (0x67): gBattleCommunication[0] 1 while the box is up, [1] the cursor.
		int64_t yesNo = opAt(rom, game, 0x67);
		ASSERT_TRUE(yesNo != 0);
		struct T_Capture* c = scene(r, game);
		poke32(c, game->levelUp->scriptInstr, (uint32_t) yesNo);
		poke8(c, game->battleCommunication, 1);
		poke8(c, game->battleCommunication + 1, 1);
		struct BandState s;
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(BattleMode_YES_NO, s.mode);
		ASSERT_EQ_INT(1, s.yesNoCursor);
		poke8(c, game->battleCommunication, 0); // not up yet
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(BattleMode_MESSAGE, s.mode);
		// yesnoboxlearnmove (0x5A): its state in gBattleStruct (0x0201601A) 1 while the box is up.
		int64_t learn = opAt(rom, game, 0x5A);
		ASSERT_TRUE(learn != 0);
		c = scene(r, game);
		poke32(c, game->levelUp->scriptInstr, (uint32_t) learn);
		poke8(c, game->levelUp->fixed->learnMoveState, 1);
		poke8(c, game->battleCommunication + 1, 0);
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(BattleMode_YES_NO, s.mode);
		ASSERT_EQ_INT(0, s.yesNoCursor);
		// A message: printed as far as the battle window's textIndex while it prints gDisplayedStringBattle; whole
		// while it prints something else.
		c = scene(r, game);
		uint8_t text[8];
		int32_t n = enc("WILD", text);
		for (int32_t i = 0; i < n; ++i) {
			poke8(c, game->battleText + i, text[i]);
		}
		poke8(c, game->battleText + n, 0xFF);
		int64_t window = game->ui->textPrinters;
		poke32(c, window + 0x20, (uint32_t) game->battleText);
		poke8(c, window + 0x1E, 2);
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(BattleMode_MESSAGE, s.mode);
		ASSERT_EQ_INT(4, s.textSize);
		ASSERT_EQ_INT(2, s.printed);
		poke8(c, window + 0x1E, 5); // past its end mark: the whole message
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(4, s.printed);
		poke32(c, window + 0x20, 0x020234CC); // gStringVar4
		ASSERT_TRUE(Gen3Battle_bandState(b, &c->mem, &s));
		ASSERT_EQ_INT(4, s.printed);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

/* Gen3Bottom.drawState's picture for [state] ([commands]: the command screen as last shown) at width x height. */
static void screenPicture(struct Gen3Battle* b, struct BattleBandBuilder* builder, const struct BandState* state,
                          const struct BandState* commands, int32_t width, int32_t height, const char* key) {
	size_t bandBytes = BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS * sizeof(uint32_t);
	uint32_t* band = t_alloc(bandBytes);
	memcpy(band, BattleBandBuilder_build(builder, state), bandBytes);
	uint32_t* menu = t_alloc(bandBytes);
	memcpy(menu, BattleBandBuilder_build(builder, commands), bandBytes);
	struct BattleScreen* screen = t_alloc(sizeof(*screen));
	BattleScreen_initSize(screen, b->game->windows, width, height);
	const uint32_t* picture = BattleScreen_compose(screen, state, builder->backdrop, band, menu, builder, commands);
	expect_picture(key, picture, (unsigned) screen->width, (unsigned) screen->height);
}

TEST(theBattleScreens) {
	int checked = 0;
	static const int32_t sizes[2][2] = { { Gen3BattleLayout_WIDTH, Gen3BattleLayout_HEIGHT },
		                                 { Gen3BattleLayout_WIDE_WIDTH, Gen3BattleLayout_WIDE_HEIGHT } };
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct T_Capture* action = capture(r, "action");
		struct T_Capture* moves = capture(r, "moves");
		struct T_Capture* message = capture(r, "message");
		if (!action || !moves || !message) {
			continue;
		}
		struct BattleBandBuilder* builder = builderOf(b);
		struct BandState commands, s;
		ASSERT_TRUE(Gen3Battle_bandState(b, &action->mem, &commands));
		for (int z = 0; z < 2; ++z) {
			int32_t w = sizes[z][0], h = sizes[z][1];
			const char* at = t_format("RubySapphireRomTest/theBattleScreens/%s/%dx%d", r->tag, (int) w, (int) h);
			for (int32_t c = 0; c < 4; ++c) {
				s = commands;
				s.actionCursor = c;
				screenPicture(b, builder, &s, &s, w, h, t_format("%s/commands_%d", at, (int) c));
			}
			ASSERT_TRUE(Gen3Battle_bandState(b, &moves->mem, &s));
			screenPicture(b, builder, &s, &commands, w, h, t_format("%s/moves_0", at));
			s.moveCursor = 1;
			screenPicture(b, builder, &s, &commands, w, h, t_format("%s/moves_1", at));
			ASSERT_TRUE(Gen3Battle_bandState(b, &message->mem, &s));
			screenPicture(b, builder, &s, &commands, w, h, t_format("%s/message", at));
			for (int page = 1; page <= 2; ++page) {
				struct T_Capture* lv = t_capture_snap("rs_lvup_%s_pg%d", r->tag, page);
				if (lv && Gen3Battle_bandState(b, &lv->mem, &s)) {
					screenPicture(b, builder, &s, &commands, w, h, t_format("%s/levelup_pg%d", at, page));
				}
			}
			for (int32_t c = 0; c < 2; ++c) {
				BandState_init(&s, BattleMode_YES_NO, commands.frameType);
				s.textSize = commands.textSize;
				memcpy(s.text, commands.text, (size_t) commands.textSize);
				s.printed = s.textSize;
				s.yesNoCursor = c;
				screenPicture(b, builder, &s, &commands, w, h, t_format("%s/yesno_%d", at, (int) c));
			}
			s = commands;
			s.frameType = 9; // another of the player's frames (Options > FRAME)
			screenPicture(b, builder, &s, &s, w, h, t_format("%s/frame9_commands", at));
		}
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(theIdlePartyIsTheGamesPartyMenu) {
	int checked = 0;
	static const int32_t sizes[2][2] = { { PartyScreenBuilder_WIDTH, PartyScreenBuilder_HEIGHT },
		                                 { PartyScreenBuilder_WIDE_WIDTH, PartyScreenBuilder_WIDE_HEIGHT } };
	for (int k = 0; k < RELEASES; ++k) {
		const struct Release* r = &releases[k];
		struct Gen3Battle* b = battle(r);
		if (!b) {
			continue;
		}
		struct T_Capture* idle = capture(r, "idle");
		if (!idle) {
			continue;
		}
		const struct Gen3Game* game = b->game;
		const struct PartyRelease* release = PartyRelease_of(game->name);
		ASSERT_NOT_NULL(release);
		ASSERT_NOT_NULL(release->rs);
		struct PartyArt* art = PartyArt_load(release, game->ui, b->assets, &idle->mem);
		ASSERT_NOT_NULL(art);
		t_context("%s", r->tag);
		struct PartyReader reader;
		PartyReader_init(&reader, release, art, game, game->ui->saveBlock2Ptr);
		ASSERT_TRUE(PartyReader_idle(&reader, &idle->mem));
		ASSERT_EQ_INT(GameStage_FIELD, PartyReader_stage(&reader, &idle->mem));
		struct PartyView* view = t_alloc(sizeof(*view));
		ASSERT_TRUE(PartyReader_readIdle(&reader, &idle->mem, false, view));
		// Torchic, Lv. 5, 20 / 20 HP, male; the other five slots empty.
		uint8_t name[8];
		int32_t n = enc("TORCHIC", name);
		ASSERT_FALSE(view->slots[0].empty);
		ASSERT_EQ_INT(n, view->slots[0].nicknameSize);
		ASSERT_EQ_BYTES(name, view->slots[0].nickname, n);
		ASSERT_EQ_INT(5, view->slots[0].level);
		ASSERT_EQ_INT(20, view->slots[0].hp);
		ASSERT_EQ_INT(20, view->slots[0].maxHp);
		ASSERT_EQ_INT(0, view->slots[0].gender);
		for (int i = 1; i < 6; ++i) {
			ASSERT_TRUE(view->slots[i].empty);
		}
		for (int z = 0; z < 2; ++z) {
			struct PartyScreenBuilder* builder = t_alloc(sizeof(*builder));
			ASSERT_TRUE(PartyScreenBuilder_initSize(builder, art, sizes[z][0], sizes[z][1]));
			const char* at = t_format("RubySapphireRomTest/theIdlePartyIsTheGamesPartyMenu/%s/%dx%d", r->tag,
			                          (int) builder->width, (int) builder->height);
			expect_picture(t_format("%s/idle", at), PartyScreenBuilder_build(builder, view), (unsigned) builder->width,
			               (unsigned) builder->height);
			// Fainted: the box in bank 5, the bar empty, FNT instead of Lv.
			struct PartyView* fainted = t_alloc(sizeof(*fainted));
			*fainted = *view;
			fainted->slots[0].hp = 0;
			fainted->slots[0].ailment = PartyReader_AILMENT_FNT;
			expect_picture(t_format("%s/fainted", at), PartyScreenBuilder_build(builder, fainted),
			               (unsigned) builder->width, (unsigned) builder->height);
			expect_picture(t_format("%s/placeholder", at), PartyScreenBuilder_placeholder(builder, true),
			               (unsigned) builder->width, (unsigned) builder->height);
			PartyScreenBuilder_free(builder);
		}
		PartyArt_free(art);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(everyTableEmeraldHasIsMapped) {
	static const char* const codes[2] = { "AXVE", "AXPE" };
	for (int k = 0; k < 2; ++k) {
		const struct Gen3Game* game = Gen3Game_detect(codes[k], 2);
		ASSERT_NOT_NULL(game);
		t_context("%s", game->name);
		ASSERT_NOT_NULL(game->ui);
		ASSERT_NOT_NULL(game->menus);
		ASSERT_NOT_NULL(game->levelUp);
		ASSERT_NOT_NULL(game->levelUp->fixed);
		ASSERT_NOT_NULL(game->battleTop);
		ASSERT_NOT_NULL(game->battleTransition);
		ASSERT_NOT_NULL(game->overworldTop);
		ASSERT_NOT_NULL(game->titleTop);
		ASSERT_EQ_HEX(0x02024D1E, (uint32_t) game->battleCommunication);
		// The overworld's callback is the same in the menus' table and the overworld's.
		ASSERT_EQ_HEX((uint32_t) game->menus->overworldCb2, game->overworldTop->overworldCb2);
		ASSERT_EQ_INT(0, (int) game->menus->helpActive); // no Help System
		// drawlvlupbox: page 1 in state 1, page 2 in state 2 (FR / LG / Emerald: 4..8).
		ASSERT_EQ_INT(1, game->levelUp->fixed->shownFirst);
		ASSERT_EQ_INT(2, game->levelUp->fixed->shownLast);
		ASSERT_EQ_INT(2, game->levelUp->fixed->page2);
		const struct PartyRelease* party = PartyRelease_of(game->name);
		ASSERT_NOT_NULL(party);
		ASSERT_NOT_NULL(party->rs);
		ASSERT_TRUE(party->userFrame);
		// The party menu's margins on the widened top come from its BG1 (its first box is at the screen's edge).
		ASSERT_TRUE(kt_contains_i64(game->menus->bg1Screens, game->menus->bg1ScreensSize, party->initCb2));
		ASSERT_TRUE(kt_contains_i64(game->menus->bg1Screens, game->menus->bg1ScreensSize, party->updateCb2));
		ASSERT_EQ_INT(0, Gen3Game_detect("BPEE", 0)->menus->bg1ScreensSize); // Emerald: the edge columns
		t_context(NULL);
	}
}
