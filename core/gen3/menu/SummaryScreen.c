/* SummaryScreen.c: TRUE native 213x160 rebuild of the Pokemon Summary Screen for FireRed/LeafGreen and Emerald
 * (Info, Skills, Battle/Known Moves, Contest Moves, Move Details, Move Replace, Egg).
 *
 * Strictly read-only against struct Gen3Mem. Uses 100% ROM fonts (Gen3Assets), ROM tables/badges, live unfaded
 * palettes (gPlttBufferUnfaded), live OAM sprites (animated Pokemon front sprite, mini icon, Pokeball, markings,
 * contest category badges), reflowed GameWindows (Trainer Memo, Move/Contest descriptions), and MenuFade.
 * Zero heap allocation after SummaryScreen_init. */
#include "menu/SummaryScreen.h"

#include "Gen3Assets.h"
#include "MenuFade.h"
#include "Snapshot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLACK 0xFF000000u
#define W MenuLayers_WIDTH
#define H MenuLayers_HEIGHT

/* Callback2 addresses from Gen3Menus.c (FR 1.1, LG 1.1, Emerald). */
#define FR_SUM_SETUP 0x08135CADLL
#define FR_SUM_RUN 0x08137F61LL
#define LG_SUM_SETUP 0x08135C85LL
#define LG_SUM_RUN 0x08137F39LL
#define EM_SUM_SETUP 0x081BFAE5LL
#define EM_SUM_RUN 0x081BFAB5LL

/* Per-release ROM & RAM addresses (verified against FR 1.1, LG 1.1, Emerald ROMs and live snapshots). */
struct SummaryRelease {
	int64_t summaryPtr;      /* sMonSummaryScreen pointer in EWRAM */
	int64_t speciesNames;    /* gSpeciesNames: 11 bytes each */
	int64_t speciesInfo;     /* gBaseStats: 28 bytes each */
	int64_t items;           /* gItems: 44 bytes each (name at +0, 14 bytes) */
	int64_t abilityNames;    /* gAbilityNames: 13 bytes each */
	int64_t abilityDescPtrs; /* gAbilityDescriptionPointers: u32[78] */
	int64_t expTables;       /* gExperienceTables: 8 x 101 x u32 */
	int64_t moveDescPtrs;    /* gMoveDescriptionPointers: u32[] (index = move - 1) */
	int64_t natDexTable;     /* gSpeciesToNationalPokedexNum: u16[] (index = species - 1) */
	int64_t contestMoves;    /* gContestMoves: 8 bytes each (Emerald only) */
	int64_t contestEffects;  /* gContestEffects: 4 bytes each (Emerald only) */
	int64_t contestDescPtrs; /* gContestEffectDescriptionPointers: u32[] (Emerald only) */
	bool isEmerald;
};

static const struct SummaryRelease RELEASE_FIRERED_11 = {
	.summaryPtr = 0x0203B140,
	.speciesNames = 0x08245F50,
	.speciesInfo = 0x082547F4,
	.items = 0x083DB098,
	.abilityNames = 0x0824FCB0,
	.abilityDescPtrs = 0x0824FB78,
	.expTables = 0x08253B54,
	.moveDescPtrs = 0x08488748,
	.natDexTable = 0x0825205E,
	.isEmerald = false,
};

static const struct SummaryRelease RELEASE_LEAFGREEN_11 = {
	.summaryPtr = 0x0203B140,
	.speciesNames = 0x08245F2C,
	.speciesInfo = 0x082547D0,
	.items = 0x083DAED4,
	.abilityNames = 0x0824FC8C,
	.abilityDescPtrs = 0x0824FB54,
	.expTables = 0x08253B30,
	.moveDescPtrs = 0x08488034,
	.natDexTable = 0x0825203A,
	.isEmerald = false,
};

static const struct SummaryRelease RELEASE_EMERALD = {
	.summaryPtr = 0x0203CF1C,
	.speciesNames = 0x083185C8,
	.speciesInfo = 0x083203CC,
	.items = 0x085839A0,
	.abilityNames = 0x0831B6DB,
	.abilityDescPtrs = 0x0831BAD4,
	.expTables = 0x0831F72C,
	.moveDescPtrs = 0x0861C524,
	.natDexTable = 0x0831DC82,
	.contestMoves = 0x0858C2B4,
	.contestEffects = 0x0858CDCC,
	.contestDescPtrs = 0x08587C50,
	.isEmerald = true,
};

static const struct SummaryRelease* summaryReleaseOf(const char* name) {
	if (!name) {
		return NULL;
	}
	if (strcmp(name, "FireRed 1.1") == 0) {
		return &RELEASE_FIRERED_11;
	}
	if (strcmp(name, "LeafGreen 1.1") == 0) {
		return &RELEASE_LEAFGREEN_11;
	}
	if (strcmp(name, "Emerald") == 0) {
		return &RELEASE_EMERALD;
	}
	return NULL;
}

/* ---- Read-only RAM & ROM helpers ---- */

static int32_t ramU8(const struct Gen3Mem* mem, int64_t addr) {
	int32_t off = Snapshot_ramOffset(addr);
	return (off < 0 || off >= Snapshot_BYTES) ? 0 : (Snapshot_get(mem, off) & 0xFF);
}

static int32_t ramU16(const struct Gen3Mem* mem, int64_t addr) {
	int32_t off = Snapshot_ramOffset(addr);
	if (off < 0 || off + 1 >= Snapshot_BYTES) {
		return 0;
	}
	return (Snapshot_get(mem, off) | (Snapshot_get(mem, off + 1) << 8)) & 0xFFFF;
}

static uint32_t ramU32(const struct Gen3Mem* mem, int64_t addr) {
	int32_t off = Snapshot_ramOffset(addr);
	if (off < 0 || off + 3 >= Snapshot_BYTES) {
		return 0;
	}
	return (uint32_t) Snapshot_get(mem, off) | ((uint32_t) Snapshot_get(mem, off + 1) << 8) |
	       ((uint32_t) Snapshot_get(mem, off + 2) << 16) | ((uint32_t) Snapshot_get(mem, off + 3) << 24);
}

static uint32_t romU32(const struct Gen3Mem* mem, int64_t addr) {
	const uint8_t* p = gen3_rom_bytes(mem, addr, 4);
	if (!p) {
		return 0;
	}
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static uint16_t romU16(const struct Gen3Mem* mem, int64_t addr) {
	const uint8_t* p = gen3_rom_bytes(mem, addr, 2);
	if (!p) {
		return 0;
	}
	return (uint16_t) ((uint32_t) p[0] | ((uint32_t) p[1] << 8));
}

static int64_t readCb2(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	return (int64_t) ramU32(snapshot, battle->game->gMain + 4);
}

static int64_t readFade4(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	const struct Gen3Menus* menus = battle->game->menus;
	if (!menus) {
		return 0;
	}
	return (int64_t) ramU32(snapshot, menus->paletteFade + 4);
}

enum SummaryScreen_Family SummaryScreen_detect(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	if (!battle || !snapshot) {
		return SummaryScreen_NONE;
	}
	int64_t cb2 = readCb2(battle, snapshot);
	if (cb2 == FR_SUM_SETUP || cb2 == FR_SUM_RUN || cb2 == LG_SUM_SETUP || cb2 == LG_SUM_RUN) {
		return SummaryScreen_FRLG;
	}
	if (cb2 == EM_SUM_SETUP || cb2 == EM_SUM_RUN) {
		return SummaryScreen_EMERALD;
	}
	return SummaryScreen_NONE;
}

bool SummaryScreen_init(struct SummaryScreen* s) {
	memset(s, 0, sizeof(*s));
	s->pixels = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	s->faded = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	bool okScratch = MenuLayers_Scratch_init(&s->scratch);
	if (!s->pixels || !s->faded || !okScratch) {
		SummaryScreen_free(s);
		return false;
	}
	return true;
}

void SummaryScreen_free(struct SummaryScreen* s) {
	free(s->pixels);
	free(s->faded);
	MenuLayers_Scratch_free(&s->scratch);
	s->pixels = NULL;
	s->faded = NULL;
}

void SummaryScreen_prepare(struct SummaryScreen* s, const struct Gen3Battle* battle) {
	if (!battle) {
		return;
	}
	s->release = WindowRelease_of(battle->game->name);
}

void SummaryScreen_restart(struct SummaryScreen* s) {
	s->active = false;
	if (s->pixels) {
		memset(s->pixels, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
	if (s->faded) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
}

/* ---- Decrypted Pokemon data (read-only from currentMon in sMonSummaryScreen) ---- */

static const char* const SUBSTRUCT_ORDERS[24] = {
	"GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA", "AGEM", "AGME",
	"AEGM", "AEMG", "AMGE", "AMEG", "EGAM", "EGMA", "EAGM", "EAMG",
	"EMGA", "EMAG", "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG",
};

struct SummaryMon {
	uint32_t pid;
	uint32_t otId;
	uint8_t nickname[11];
	uint8_t otName[8];
	uint16_t species;
	uint16_t dexNum;
	uint16_t item;
	uint32_t exp;
	uint32_t expToNext;
	uint32_t expCurLevel;
	uint32_t expNextLevel;
	uint8_t ppBonuses;
	uint16_t moves[5];
	uint8_t pp[5];
	uint8_t maxPp[5];
	uint8_t level;
	uint16_t hp;
	uint16_t maxHp;
	uint16_t atk;
	uint16_t def;
	uint16_t spatk;
	uint16_t spdef;
	uint16_t speed;
	uint8_t type1;
	uint8_t type2;
	uint8_t ability;
	uint8_t gender; /* 0 = male, 1 = female, 2 = none */
	bool isEgg;
};

static int32_t calcMaxPp(const struct Gen3Mem* mem, const struct Gen3Game* game, uint16_t move, int32_t ppBonuses,
                         int32_t slot) {
	if (move == 0 || move > 354) {
		return 0;
	}
	const uint8_t* bm = gen3_rom_bytes(mem, game->battleMoves + (int64_t) move * 12, 12);
	if (!bm) {
		return 0;
	}
	int32_t basePp = bm[4];
	int32_t bonus = (slot >= 0 && slot < 4) ? ((ppBonuses >> (slot * 2)) & 3) : 0;
	return basePp + ((basePp * 20 * bonus) / 100);
}

static bool readSummaryMon(const struct Gen3Mem* mem, const struct Gen3Game* game, const struct SummaryRelease* rel,
                           int64_t monAddr, uint16_t newMove, struct SummaryMon* out) {
	memset(out, 0, sizeof(*out));
	out->gender = 2;
	if (monAddr < 0x02000000 || monAddr + 100 > 0x02040000) {
		return false;
	}
	out->pid = ramU32(mem, monAddr + 0);
	out->otId = ramU32(mem, monAddr + 4);
	for (int32_t i = 0; i < 10; ++i) {
		out->nickname[i] = (uint8_t) ramU8(mem, monAddr + 8 + i);
	}
	out->nickname[10] = 0xFF;
	for (int32_t i = 0; i < 7; ++i) {
		out->otName[i] = (uint8_t) ramU8(mem, monAddr + 20 + i);
	}
	out->otName[7] = 0xFF;

	uint32_t key = out->pid ^ out->otId;
	const char* order = SUBSTRUCT_ORDERS[out->pid % 24u];
	uint8_t growth[12] = { 0 }, attacks[12] = { 0 }, misc[12] = { 0 };
	for (int32_t s = 0; s < 4; ++s) {
		uint32_t w0 = ramU32(mem, monAddr + 32 + s * 12 + 0) ^ key;
		uint32_t w1 = ramU32(mem, monAddr + 32 + s * 12 + 4) ^ key;
		uint32_t w2 = ramU32(mem, monAddr + 32 + s * 12 + 8) ^ key;
		uint8_t* dst = NULL;
		if (order[s] == 'G') {
			dst = growth;
		} else if (order[s] == 'A') {
			dst = attacks;
		} else if (order[s] == 'M') {
			dst = misc;
		}
		if (dst) {
			memcpy(dst + 0, &w0, 4);
			memcpy(dst + 4, &w1, 4);
			memcpy(dst + 8, &w2, 4);
		}
	}

	out->species = (uint16_t) (growth[0] | ((uint16_t) growth[1] << 8));
	out->item = (uint16_t) (growth[2] | ((uint16_t) growth[3] << 8));
	memcpy(&out->exp, growth + 4, 4);
	out->ppBonuses = growth[8];

	for (int32_t i = 0; i < 4; ++i) {
		out->moves[i] = (uint16_t) (attacks[i * 2] | ((uint16_t) attacks[i * 2 + 1] << 8));
		out->pp[i] = attacks[8 + i];
		out->maxPp[i] = (uint8_t) calcMaxPp(mem, game, out->moves[i], out->ppBonuses, i);
	}
	if (newMove != 0 && newMove <= 354) {
		out->moves[4] = newMove;
		out->maxPp[4] = (uint8_t) calcMaxPp(mem, game, newMove, 0, 4);
		out->pp[4] = out->maxPp[4];
	}

	uint32_t ivEggAbility = 0;
	memcpy(&ivEggAbility, misc + 4, 4);
	out->isEgg = ((ivEggAbility >> 30) & 1u) != 0;
	int32_t abSlot = (int32_t) ((ivEggAbility >> 31) & 1u);

	out->level = (uint8_t) ramU8(mem, monAddr + 0x54);
	out->hp = (uint16_t) ramU16(mem, monAddr + 0x56);
	out->maxHp = (uint16_t) ramU16(mem, monAddr + 0x58);
	out->atk = (uint16_t) ramU16(mem, monAddr + 0x5A);
	out->def = (uint16_t) ramU16(mem, monAddr + 0x5C);
	out->speed = (uint16_t) ramU16(mem, monAddr + 0x5E);
	out->spatk = (uint16_t) ramU16(mem, monAddr + 0x60);
	out->spdef = (uint16_t) ramU16(mem, monAddr + 0x62);

	if (out->species > 0 && out->species <= 411) {
		out->dexNum = romU16(mem, rel->natDexTable + (int64_t) (out->species - 1) * 2);
		const uint8_t* bs = gen3_rom_bytes(mem, rel->speciesInfo + (int64_t) out->species * 28, 28);
		if (bs) {
			out->type1 = bs[6];
			out->type2 = bs[7];
			uint8_t gr = bs[16]; /* genderRatio */
			if (gr == 255) {
				out->gender = 2;
			} else if (gr == 254) {
				out->gender = 1;
			} else if (gr == 0) {
				out->gender = 0;
			} else {
				out->gender = ((out->pid & 0xFFu) < gr) ? 1 : 0;
			}
			uint8_t growthRate = bs[19];
			out->ability = (abSlot && bs[23] != 0) ? bs[23] : bs[22];
			if (growthRate < 6 && out->level > 0 && out->level <= 100) {
				int64_t tbl = rel->expTables + (int64_t) growthRate * 101 * 4;
				out->expCurLevel = romU32(mem, tbl + (int64_t) out->level * 4);
				if (out->level < 100) {
					out->expNextLevel = romU32(mem, tbl + (int64_t) (out->level + 1) * 4);
					out->expToNext = (out->expNextLevel > out->exp) ? (out->expNextLevel - out->exp) : 0;
				} else {
					out->expNextLevel = out->expCurLevel;
					out->expToNext = 0;
				}
			}
		}
	}
	return out->species != 0 || out->isEgg;
}

/* ---- 213x160 pixel drawing primitives ---- */

static inline void putPx(uint32_t* dst, int32_t x, int32_t y, uint32_t c) {
	if (x >= 0 && x < W && y >= 0 && y < H) {
		dst[(size_t) y * W + x] = c;
	}
}

static void fillRect(uint32_t* dst, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) {
	int32_t x0 = x < 0 ? 0 : x;
	int32_t y0 = y < 0 ? 0 : y;
	int32_t x1 = x + w > W ? W : x + w;
	int32_t y1 = y + h > H ? H : y + h;
	for (int32_t py = y0; py < y1; ++py) {
		uint32_t* row = dst + (size_t) py * W;
		for (int32_t px = x0; px < x1; ++px) {
			row[px] = c;
		}
	}
}

static void fillStripedRect(uint32_t* dst, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t cEven, uint32_t cOdd) {
	int32_t x0 = x < 0 ? 0 : x;
	int32_t y0 = y < 0 ? 0 : y;
	int32_t x1 = x + w > W ? W : x + w;
	int32_t y1 = y + h > H ? H : y + h;
	for (int32_t py = y0; py < y1; ++py) {
		uint32_t c = (py & 1) ? cOdd : cEven;
		uint32_t* row = dst + (size_t) py * W;
		for (int32_t px = x0; px < x1; ++px) {
			row[px] = c;
		}
	}
}

static void fillRoundedRect(uint32_t* dst, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t fill, uint32_t border,
                            int32_t radius) {
	if (w <= 0 || h <= 0) {
		return;
	}
	for (int32_t dy = 0; dy < h; ++dy) {
		int32_t cut = 0;
		if (radius >= 2) {
			if (dy == 0 || dy == h - 1) {
				cut = 2;
			} else if (dy == 1 || dy == h - 2) {
				cut = 1;
			}
		} else if (radius == 1) {
			if (dy == 0 || dy == h - 1) {
				cut = 1;
			}
		}
		for (int32_t dx = cut; dx < w - cut; ++dx) {
			bool isEdge = (dy == 0 || dy == h - 1 || dx == cut || dx == w - 1 - cut);
			if (radius >= 2 && (dy == 1 || dy == h - 2) && (dx == 1 || dx == w - 2)) {
				isEdge = true;
			}
			uint32_t c = (border != 0 && isEdge) ? border : fill;
			if (c != 0) {
				putPx(dst, x + dx, y + dy, c);
			}
		}
	}
}

static void drawSelectionBox(uint32_t* dst, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t outer, uint32_t inner) {
	fillRoundedRect(dst, x, y, w, h, 0, outer, 2);
	fillRoundedRect(dst, x + 1, y + 1, w - 2, h - 2, 0, inner, 1);
}

/* ---- ROM font rendering (Gen3Font) ---- */

static uint8_t asciiToGen3(unsigned char c) {
	if (c >= 'A' && c <= 'Z') {
		return (uint8_t) (0xBB + (c - 'A'));
	}
	if (c >= 'a' && c <= 'z') {
		return (uint8_t) (0xD5 + (c - 'a'));
	}
	if (c >= '0' && c <= '9') {
		return (uint8_t) (0xA1 + (c - '0'));
	}
	switch (c) {
	case ' ':
		return 0x00;
	case '.':
		return 0xAD;
	case ',':
		return 0xB8;
	case '-':
		return 0xAE;
	case '/':
		return 0xBA;
	case '!':
		return 0xAB;
	case '?':
		return 0xAC;
	case ':':
		return 0xF0;
	case '\'':
		return 0xB4;
	case '+':
		return 0x2E;
	case 0xE9: /* latin-1 e-acute (for POKéMON) */
		return 0x1B;
	case '\x01': /* male sign */
		return 0xB5;
	case '\x02': /* female sign */
		return 0xB6;
	default:
		return 0x00;
	}
}

static int32_t encodeAscii(const char* s, uint8_t* out, int32_t maxOut) {
	int32_t n = 0;
	while (s[n] && n + 1 < maxOut) {
		out[n] = asciiToGen3((unsigned char) s[n]);
		n++;
	}
	out[n] = 0xFF;
	return n;
}

static int32_t measureGen3(const struct Gen3Font* font, const uint8_t* s, int32_t maxLen, int32_t letterSpacing) {
	if (!font || !s) {
		return 0;
	}
	int32_t w = 0;
	for (int32_t i = 0; i < maxLen; ++i) {
		uint8_t g = s[i];
		if (g == 0xFF || g == 0xFE) {
			break;
		}
		if (g == 0xFC) {
			int32_t code = (i + 1 < maxLen) ? s[i + 1] : 0;
			int32_t skip = (code == 4) ? 3 : (code == 0x0B || code == 0x10) ? 2 : (code == 7 || code == 9 || code == 10) ? 0 : 1;
			i += 1 + skip;
			continue;
		}
		if (g == 0xFD) {
			i++;
			continue;
		}
		if (g == 0xF9) {
			i++;
			continue;
		}
		w += Gen3Font_width(font, g) + letterSpacing;
	}
	return w;
}

static int32_t drawGen3(uint32_t* dst, const struct Gen3Font* font, const uint8_t* s, int32_t maxLen, int32_t x,
                        int32_t y, uint32_t fg, uint32_t shadow, int32_t letterSpacing, int32_t maxX) {
	if (!font || !s) {
		return x;
	}
	int32_t cx = x;
	int32_t gh = font->height > 16 ? 16 : font->height;
	for (int32_t i = 0; i < maxLen; ++i) {
		uint8_t g = s[i];
		if (g == 0xFF || g == 0xFE) {
			break;
		}
		if (g == 0xFC) {
			int32_t code = (i + 1 < maxLen) ? s[i + 1] : 0;
			int32_t skip = (code == 4) ? 3 : (code == 0x0B || code == 0x10) ? 2 : (code == 7 || code == 9 || code == 10) ? 0 : 1;
			i += 1 + skip;
			continue;
		}
		if (g == 0xFD || g == 0xF9) {
			i++;
			continue;
		}
		int32_t gw = Gen3Font_width(font, g);
		if (maxX > 0 && cx + gw > maxX) {
			break;
		}
		int32_t maxPx = font->glyphBytes == 32 ? 8 : 16;
		for (int32_t py = 0; py < gh; ++py) {
			for (int32_t px = 0; px < gw && px < maxPx; ++px) {
				int32_t v = Gen3Font_pixel(font, g, px, py);
				if (v == 1) {
					putPx(dst, cx + px, y + py, fg);
				} else if (v == 2 && shadow != 0) {
					putPx(dst, cx + px, y + py, shadow);
				}
			}
		}
		cx += gw + letterSpacing;
	}
	return cx;
}

static void drawAscii(uint32_t* dst, const struct Gen3Font* font, const char* text, int32_t x, int32_t y, uint32_t fg,
                      uint32_t shadow, int32_t letterSpacing) {
	uint8_t buf[64];
	int32_t n = encodeAscii(text, buf, (int32_t) sizeof(buf));
	drawGen3(dst, font, buf, n, x, y, fg, shadow, letterSpacing, 0);
}

static void drawAsciiRight(uint32_t* dst, const struct Gen3Font* font, const char* text, int32_t rightX, int32_t y,
                           uint32_t fg, uint32_t shadow, int32_t letterSpacing) {
	uint8_t buf[64];
	int32_t n = encodeAscii(text, buf, (int32_t) sizeof(buf));
	int32_t tw = measureGen3(font, buf, n, letterSpacing);
	drawGen3(dst, font, buf, n, rightX - tw, y, fg, shadow, letterSpacing, 0);
}

static void drawAsciiCenter(uint32_t* dst, const struct Gen3Font* font, const char* text, int32_t x0, int32_t x1,
                            int32_t y, uint32_t fg, uint32_t shadow, int32_t letterSpacing) {
	uint8_t buf[64];
	int32_t n = encodeAscii(text, buf, (int32_t) sizeof(buf));
	int32_t tw = measureGen3(font, buf, n, letterSpacing);
	drawGen3(dst, font, buf, n, x0 + (x1 - x0 - tw) / 2, y, fg, shadow, letterSpacing, 0);
}

/* Word-wraps a Gen3-encoded ROM string (replacing embedded newlines with spaces) into maxWidth pixels. */
static void drawGen3Wrapped(uint32_t* dst, const struct Gen3Font* font, const uint8_t* s, int32_t maxLen, int32_t x,
                            int32_t y, int32_t maxWidth, int32_t maxLines, int32_t pitch, uint32_t fg, uint32_t shadow,
                            int32_t letterSpacing) {
	if (!font || !s || maxLines <= 0) {
		return;
	}
	/* Flatten newlines into spaces so text wraps cleanly for 213px boxes. */
	uint8_t flat[192];
	int32_t flen = 0;
	for (int32_t i = 0; i < maxLen && flen + 1 < (int32_t) sizeof(flat); ++i) {
		uint8_t g = s[i];
		if (g == 0xFF) {
			break;
		}
		if (g == 0xFE || g == 0xFA || g == 0xFB) {
			if (flen > 0 && flat[flen - 1] != 0x00) {
				flat[flen++] = 0x00;
			}
		} else {
			flat[flen++] = g;
		}
	}
	flat[flen] = 0xFF;

	int32_t pos = 0;
	int32_t spaceW = Gen3Font_width(font, 0x00) + letterSpacing;
	for (int32_t line = 0; line < maxLines && pos < flen; ++line) {
		while (pos < flen && flat[pos] == 0x00) {
			pos++;
		}
		if (pos >= flen) {
			break;
		}
		int32_t lineStart = pos;
		int32_t lineEnd = pos;
		int32_t lineW = 0;
		while (pos < flen) {
			int32_t wStart = pos;
			while (pos < flen && flat[pos] != 0x00) {
				pos++;
			}
			int32_t wLen = pos - wStart;
			int32_t ww = measureGen3(font, flat + wStart, wLen, letterSpacing);
			int32_t addW = (lineEnd > lineStart ? spaceW : 0) + ww;
			if (lineEnd > lineStart && lineW + addW > maxWidth) {
				pos = wStart;
				break;
			}
			lineW += addW;
			lineEnd = pos;
			if (pos < flen && flat[pos] == 0x00) {
				pos++;
			}
		}
		drawGen3(dst, font, flat + lineStart, lineEnd - lineStart, x, y + line * pitch, fg, shadow, letterSpacing,
		         x + maxWidth);
	}
}

/* ---- ROM type badge drawing ---- */

/* Emerald 3-palette 32x16 type badge from Gen3Assets->moveTypesTiles. */
static void drawEmeraldTypeBadge(uint32_t* dst, const struct Gen3Assets* assets, int32_t typeId, int32_t dstX,
                                 int32_t dstY) {
	if (!assets || !assets->hasMoveTypes || typeId < 0 || typeId >= Gen3Assets_TYPES) {
		return;
	}
	int32_t palBank = assets->moveTypesPalBank[typeId];
	if (palBank < 0 || palBank >= Gen3Assets_MOVE_TYPE_PALETTES) {
		palBank = 0;
	}
	const int32_t* pal = assets->moveTypesPalette + palBank * 16;
	int32_t baseTile = typeId * 8;
	for (int32_t ty = 0; ty < 2; ++ty) {
		for (int32_t tx = 0; tx < 4; ++tx) {
			int32_t tileOff = (baseTile + ty * 4 + tx) * 32;
			if (tileOff + 32 > assets->moveTypesTiles.size) {
				continue;
			}
			for (int32_t py = 0; py < 8; ++py) {
				for (int32_t px = 0; px < 8; ++px) {
					uint8_t b = assets->moveTypesTiles.data[tileOff + py * 4 + (px >> 1)];
					int32_t ci = (px & 1) ? (b >> 4) : (b & 0xF);
					if (ci != 0) {
						putPx(dst, dstX + tx * 8 + px, dstY + ty * 8 + py, GameWindows_rgb(pal[ci]));
					}
				}
			}
		}
	}
}

/* FR/LG 32x12 type badge from Gen3Assets->menuInfoTiles (icon index = typeId + 1). */
static void drawFrlgTypeBadge(uint32_t* dst, const struct Gen3Assets* assets, int32_t typeId, int32_t dstX,
                              int32_t dstY) {
	if (!assets || typeId < 0 || typeId >= Gen3Assets_TYPES) {
		return;
	}
	int32_t icon = typeId + 1;
	int32_t iw = assets->menuInfoIcons[icon][0];
	int32_t ih = assets->menuInfoIcons[icon][1];
	int32_t firstTile = assets->menuInfoIcons[icon][2];
	int32_t tileCol = firstTile % 16;
	int32_t tileRow = firstTile / 16;
	for (int32_t py = 0; py < ih; ++py) {
		for (int32_t px = 0; px < iw; ++px) {
			int32_t t = (tileRow + py / 8) * 16 + (tileCol + px / 8);
			int32_t off = t * 32 + (py % 8) * 4 + (px % 8) / 2;
			if (off < 0 || off >= assets->menuInfoTiles.size) {
				continue;
			}
			uint8_t b = assets->menuInfoTiles.data[off];
			int32_t ci = (px & 1) ? (b >> 4) : (b & 0xF);
			if (ci != 0) {
				putPx(dst, dstX + px, dstY + py, GameWindows_rgb(assets->menuInfoPalette[ci]));
			}
		}
	}
}

/* ---- Sprite & Window blit helpers ---- */

static void blitSprite(const struct Sprite* sp, int32_t dstX, int32_t dstY, uint32_t* dst) {
	for (int32_t y = 0; y < sp->pixels.height; ++y) {
		int32_t dy = dstY + y;
		if (dy < 0 || dy >= H) {
			continue;
		}
		const uint32_t* src = sp->pixels.argb + (size_t) y * sp->pixels.width;
		uint32_t* row = dst + (size_t) dy * W;
		for (int32_t x = 0; x < sp->pixels.width; ++x) {
			int32_t dx = dstX + x;
			if (dx >= 0 && dx < W && src[x] != 0) {
				row[dx] = src[x];
			}
		}
	}
}

/* Blits each non-empty text line of a GameWindow tightly spaced (preserving all palette colors such as red Trainer
 * Memo highlights). Falls back to MenuLayers_blitWindowReflow if any line exceeds maxW. */
static void blitWindowLines(const struct GameWindows* gw, const struct GameWindow* w, int32_t dstX, int32_t dstY,
                            int32_t maxW, int32_t maxLines, int32_t linePitch, struct MenuLayers_Scratch* scratch,
                            uint32_t* dst) {
	if (!w) {
		return;
	}
	struct Pixels px = GameWindows_pixels(gw, w, scratch->windowPixels);
	int32_t fi = GameWindows_fill(gw, w);
	uint32_t fillColor = fi == 0 ? 0 : GameWindows_color(gw, w->palette * 16 + fi);

	int32_t lineY0[6], lineY1[6], lineMinX[6], lineMaxX[6];
	int32_t numLines = 0;
	bool inLine = false;
	for (int32_t y = 0; y < px.height; ++y) {
		const uint32_t* row = px.argb + (size_t) y * px.width;
		int32_t rMin = px.width, rMax = -1;
		for (int32_t x = 0; x < px.width; ++x) {
			uint32_t c = row[x];
			if (c != 0 && c != fillColor) {
				if (x < rMin) {
					rMin = x;
				}
				if (x > rMax) {
					rMax = x;
				}
			}
		}
		if (rMax >= rMin) {
			if (!inLine) {
				if (numLines < 6) {
					lineY0[numLines] = y;
					lineY1[numLines] = y + 1;
					lineMinX[numLines] = rMin;
					lineMaxX[numLines] = rMax;
				}
				inLine = true;
			} else if (numLines < 6) {
				lineY1[numLines] = y + 1;
				if (rMin < lineMinX[numLines]) {
					lineMinX[numLines] = rMin;
				}
				if (rMax > lineMaxX[numLines]) {
					lineMaxX[numLines] = rMax;
				}
			}
		} else if (inLine) {
			if (numLines < 6) {
				numLines++;
			}
			inLine = false;
		}
	}
	if (inLine && numLines < 6) {
		numLines++;
	}

	/* Check if every line fits within maxW without reflow. */
	bool allFit = (numLines > 0 && numLines <= maxLines);
	int32_t baseMinX = px.width;
	for (int32_t i = 0; i < numLines; ++i) {
		if (lineMinX[i] < baseMinX) {
			baseMinX = lineMinX[i];
		}
	}
	for (int32_t i = 0; i < numLines; ++i) {
		if (lineMaxX[i] - baseMinX + 1 > maxW) {
			allFit = false;
			break;
		}
	}
	if (!allFit) {
		MenuLayers_blitWindowReflow(gw, w, dstX, dstY, maxW, maxLines, linePitch > 14 ? linePitch : 14, scratch, dst);
		return;
	}
	for (int32_t i = 0; i < numLines; ++i) {
		int32_t h = lineY1[i] - lineY0[i];
		int32_t ty = dstY + i * linePitch;
		for (int32_t dy = 0; dy < h; ++dy) {
			int32_t oy = ty + dy;
			if (oy < 0 || oy >= H) {
				continue;
			}
			const uint32_t* srow = px.argb + (size_t) (lineY0[i] + dy) * px.width;
			uint32_t* drow = dst + (size_t) oy * W;
			for (int32_t sx = baseMinX; sx <= lineMaxX[i]; ++sx) {
				int32_t ox = dstX + (sx - baseMinX);
				uint32_t c = srow[sx];
				if (ox >= 0 && ox < W && c != 0 && c != fillColor) {
					drow[ox] = c;
				}
			}
		}
	}
}

/* Finds a GameWindow by its exact id in gw->all. */
static const struct GameWindow* findWinById(const struct GameWindows* gw, int32_t id) {
	for (int32_t i = 0; i < gw->allSize; ++i) {
		if (gw->all[i].id == id) {
			return &gw->all[i];
		}
	}
	return NULL;
}

static const struct GameWindow* findShownWinById(const struct GameWindows* gw, int32_t id) {
	for (int32_t i = 0; i < gw->shownSize; ++i) {
		if (gw->shown[i].id == id) {
			return &gw->shown[i];
		}
	}
	return NULL;
}

/* Draws a 3x5 micro-label ("HP" or "EXP") cleanly in native pixels for progress bars. */
static void drawMicroTag(uint32_t* dst, const char* tag, int32_t x, int32_t y, uint32_t fg, uint32_t shadow) {
	static const uint8_t GLYPHS[5][5] = {
		/* H */ { 0x5, 0x5, 0x7, 0x5, 0x5 },
		/* P */ { 0x7, 0x5, 0x7, 0x4, 0x4 },
		/* E */ { 0x7, 0x4, 0x6, 0x4, 0x7 },
		/* X */ { 0x5, 0x5, 0x2, 0x5, 0x5 },
		/* . */ { 0x0, 0x0, 0x0, 0x0, 0x4 },
	};
	int32_t cx = x;
	for (int32_t i = 0; tag[i]; ++i) {
		int32_t gi = -1;
		if (tag[i] == 'H') {
			gi = 0;
		} else if (tag[i] == 'P') {
			gi = 1;
		} else if (tag[i] == 'E') {
			gi = 2;
		} else if (tag[i] == 'X') {
			gi = 3;
		} else if (tag[i] == '.') {
			gi = 4;
		}
		if (gi >= 0) {
			for (int32_t r = 0; r < 5; ++r) {
				for (int32_t c = 0; c < 3; ++c) {
					if ((GLYPHS[gi][r] >> (2 - c)) & 1) {
						if (shadow != 0) {
							putPx(dst, cx + c + 1, y + r + 1, shadow);
						}
						putPx(dst, cx + c, y + r, fg);
					}
				}
			}
			cx += 4;
		}
	}
}

/* Draws a clean native HP or EXP progress bar with border and proportional fill. */
static void drawBar(uint32_t* dst, int32_t x, int32_t y, int32_t barW, int32_t barH, uint32_t fillNum,
                    uint32_t fillDen, uint32_t fillTop, uint32_t fillBot, uint32_t emptyCol, uint32_t borderCol,
                    uint32_t innerRim) {
	fillRoundedRect(dst, x, y, barW, barH, emptyCol, borderCol, 1);
	if (innerRim != 0) {
		fillRect(dst, x + 1, y + 1, barW - 2, barH - 2, innerRim);
		fillRect(dst, x + 2, y + 2, barW - 4, barH - 4, emptyCol);
	}
	int32_t innerW = barW - (innerRim ? 4 : 2);
	int32_t innerX = x + (innerRim ? 2 : 1);
	int32_t innerY = y + (innerRim ? 2 : 1);
	int32_t innerH = barH - (innerRim ? 4 : 2);
	int32_t filled = 0;
	if (fillDen > 0 && fillNum > 0) {
		filled = (int32_t) (((uint64_t) fillNum * (uint64_t) innerW) / (uint64_t) fillDen);
		if (filled == 0) {
			filled = 1;
		}
		if (filled > innerW) {
			filled = innerW;
		}
	}
	if (filled > 0 && innerH > 0) {
		int32_t half = innerH > 1 ? innerH / 2 : 1;
		fillRect(dst, innerX, innerY, filled, half, fillTop);
		if (innerH > half) {
			fillRect(dst, innerX, innerY + half, filled, innerH - half, fillBot);
		}
	}
}

/* ---- PP color helper ---- */
static void ppColors(const uint32_t bgPal[256], int32_t palBank, int32_t curPp, int32_t maxPp, uint32_t* fg,
                     uint32_t* sh) {
	const uint32_t* p = bgPal + palBank * 16;
	if (maxPp <= 0 || curPp > maxPp / 2) {
		*fg = p[7];
		*sh = p[8];
	} else if (curPp == 0) {
		*fg = p[5];
		*sh = p[6];
	} else if (curPp <= maxPp / 4) {
		*fg = p[3];
		*sh = p[4];
	} else {
		*fg = p[1];
		*sh = p[2];
	}
}

/* ============================================================================================================
 * EMERALD NATIVE 213x160 SUMMARY SCREEN
 * ============================================================================================================ */

static void drawEmeraldSubheader(uint32_t* dst, const uint32_t* themePal, const struct Gen3Font* font, const char* title,
                                 int32_t x0, int32_t x1, int32_t y, uint32_t textFg, uint32_t textSh) {
	int32_t w = x1 - x0;
	/* Gradient strip matching Emerald's 5-step header bar (themePal[7..11] -> themePal[15]). */
	int32_t gradW = w * 3 / 4;
	if (gradW < 24) {
		gradW = w;
	}
	for (int32_t dx = 0; dx < w; ++dx) {
		uint32_t c;
		if (dx < 3) {
			c = themePal[10];
		} else if (dx < 6) {
			c = themePal[9];
		} else if (dx < 9) {
			c = themePal[8];
		} else if (dx < gradW - 8) {
			c = themePal[7];
		} else if (dx < gradW - 5) {
			c = themePal[8];
		} else if (dx < gradW - 2) {
			c = themePal[9];
		} else if (dx < gradW) {
			c = themePal[10];
		} else {
			c = themePal[15];
		}
		fillRect(dst, x0 + dx, y, 1, 11, c);
	}
	drawAscii(dst, font, title, x0 + 6, y - 3, textFg, textSh, 0);
}

static void buildEmerald(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                         const struct SummaryRelease* rel) {
	uint32_t bgPal[256], objPal[256];
	MenuLayers_readUnfadedPalette(snapshot, s->release, bgPal, objPal);
	uint32_t* dst = s->pixels;

	uint32_t sumPtr = ramU32(snapshot, rel->summaryPtr);
	if (sumPtr < 0x02000000u || sumPtr >= 0x02040000u || !battle->assets) {
		fillRect(dst, 0, 0, W, H, bgPal[0]);
		return;
	}

	int32_t page = ramU8(snapshot, (int64_t) sumPtr + 0x40C0);
	if (page < 0 || page > 3) {
		page = 0;
	}
	uint16_t newMove = (uint16_t) ramU16(snapshot, (int64_t) sumPtr + 0x40C4);
	struct SummaryMon mon;
	readSummaryMon(snapshot, battle->game, rel, (int64_t) sumPtr + 0x0C, newMove, &mon);

	struct GameWindows gw;
	GameWindows_init(&gw, s->release, snapshot);
	int32_t spriteCount = MenuLayers_readSprites(snapshot, objPal, &s->scratch);

	/* Detect Move Details / Move Replace mode and selected/swap move indices from OAM move-selector sprites. */
	bool moveDetails = false;
	int32_t selMove = 0;
	int32_t swapMove = -1;
	if (page == 2 || page == 3) {
		int32_t selY0 = -1, selY1 = -1;
		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 16 && sp->pixels.height == 16 && sp->x >= 78 && sp->x <= 90 && sp->y >= 28 &&
			    sp->y <= 104) {
				moveDetails = true;
				if (selY0 < 0) {
					selY0 = sp->y;
				} else if (sp->y != selY0 && selY1 < 0) {
					selY1 = sp->y;
				}
			}
		}
		if (moveDetails && selY0 >= 0) {
			selMove = (selY0 - 32 + 7) / 16;
			if (selMove < 0) {
				selMove = 0;
			}
			if (selMove > 4) {
				selMove = 4;
			}
			if (selY1 >= 0) {
				swapMove = (selY1 - 32 + 7) / 16;
				if (swapMove < 0) {
					swapMove = 0;
				}
				if (swapMove > 4) {
					swapMove = 4;
				}
			}
		}
	}

	const struct Gen3Font* fSmall = Gen3Assets_fontsGet(battle->assets, 0);
	const struct Gen3Font* fNormal = Gen3Assets_fontsGet(battle->assets, 1);
	const struct Gen3Font* fNarrow = Gen3Assets_fontsGet(battle->assets, 7);
	if (!fNarrow) {
		fNarrow = fNormal;
	}
	if (!fSmall) {
		fSmall = fNarrow;
	}

	const uint32_t* p0 = bgPal + 0 * 16; /* Info teal + left card mint */
	const uint32_t* p4 = bgPal + 4 * 16; /* Header purple */
	const uint32_t* p6 = bgPal + 6 * 16; /* Text palette */
	const uint32_t* themePal = (page == 0) ? (bgPal + 0 * 16) : (page == 1) ? (bgPal + 2 * 16) : (page == 2) ? (bgPal + 3 * 16) : (bgPal + 1 * 16);

	uint32_t whiteFg = p6[3];
	uint32_t darkSh = p6[4];
	uint32_t blackFg = p6[1];
	uint32_t lightSh = p6[2];
	uint32_t darkBorder = p0[1];

	/* ---- 1. Header Bar (y = 0..15) ---- */
	fillRect(dst, 0, 0, W, 15, p4[8]);
	fillRect(dst, 0, 15, W, 1, p0[15]);
	/* Purple tab covering title + active dot, lavender tab covering remaining dots. */
	int32_t dotXs[4] = { 92, 104, 116, 128 };
	int32_t tabEnd = dotXs[page] + 7;
	int32_t lavEnd = dotXs[3] + 7;
	fillRoundedRect(dst, -4, 0, lavEnd + 4, 15, p4[4], 0, 4);
	fillRoundedRect(dst, -4, 0, tabEnd + 4, 15, p4[3], 0, 4);
	for (int32_t i = 0; i < 4; ++i) {
		uint32_t dotCol = (i == page) ? p4[5] : (i < page) ? p4[2] : p4[1];
		fillRoundedRect(dst, dotXs[i] - 3, 5, 6, 6, dotCol, 0, 1);
	}
	static const char* const EM_TITLES[4] = { "POK\xE9MON INFO", "POK\xE9MON SKILLS", "BATTLE MOVES", "CONTEST MOVES" };
	drawAscii(dst, fNarrow, EM_TITLES[page], 3, 0, whiteFg, darkSh, 0);

	/* Right header prompt (W4..W6: A CANCEL / A INFO / A SWITCH) from live GameWindows. */
	for (int32_t wid = 4; wid <= 6; ++wid) {
		const struct GameWindow* hw = findShownWinById(&gw, wid);
		if (hw) {
			MenuLayers_blitWindow(&gw, hw, W - hw->width * 8 - 1, 0, true, &s->scratch, dst);
			break;
		}
	}

	/* ---- 2. Left Pokemon Card (x = 0..79, y = 16..159) ---- */
	fillRect(dst, 0, 16, 80, H - 16, p0[15]);
	int32_t cardBot = moveDetails ? 109 : 148;
	fillRoundedRect(dst, 1, 17, 77, cardBot - 17, p0[12], p0[14], 2);

	/* Top row of left card: No.XXX + markings */
	if (!mon.isEgg) {
		const struct GameWindow* wNo = findWinById(&gw, 17);
		if (wNo && GameWindows_printed(&gw, wNo) > 0) {
			MenuLayers_blitWindow(&gw, wNo, 4, 16, true, &s->scratch, dst);
		} else {
			char noBuf[16];
			snprintf(noBuf, sizeof(noBuf), "No%03u", (unsigned) mon.dexNum);
			drawAscii(dst, fNarrow, noBuf, 4, 16, whiteFg, darkSh, 0);
		}
	}
	/* Markings sprite (32x8 OAM) */
	for (int32_t i = 0; i < spriteCount; ++i) {
		const struct Sprite* sp = &s->scratch.sprites[i];
		if (sp->pixels.width == 32 && sp->pixels.height == 8 && sp->y >= 16 && sp->y <= 30) {
			blitSprite(sp, 42, 22, dst);
		}
	}

	/* Striped 68x64 Pokemon sprite box (x = 5..72, y = 31..94) */
	fillStripedRect(dst, 5, 31, 68, 64, p0[2], p0[3]);
	putPx(dst, 5, 31, p0[12]);
	putPx(dst, 72, 31, p0[12]);
	putPx(dst, 5, 94, p0[12]);
	putPx(dst, 72, 94, p0[12]);

	/* Live 64x64 Pokemon front sprite from OAM */
	for (int32_t i = 0; i < spriteCount; ++i) {
		const struct Sprite* sp = &s->scratch.sprites[i];
		if (sp->pixels.width == 64 && sp->pixels.height == 64) {
			int32_t sy = sp->y;
			if (sy < 24 || sy > 42) {
				sy = 31;
			}
			blitSprite(sp, 7, sy, dst);
		}
	}

	/* Nickname (y = 96) */
	drawGen3(dst, fNarrow, mon.nickname, 10, 4, 95, whiteFg, darkSh, 0, 76);

	if (!moveDetails) {
		/* /SPECIES (y = 111) */
		if (!mon.isEgg && mon.species > 0 && mon.species <= 411) {
			const uint8_t* spName = gen3_rom_bytes(snapshot, rel->speciesNames + (int64_t) mon.species * 11, 11);
			if (spName) {
				uint8_t slashSp[13];
				slashSp[0] = 0xBA; /* '/' */
				memcpy(slashSp + 1, spName, 11);
				slashSp[12] = 0xFF;
				drawGen3(dst, fNarrow, slashSp, 12, 4, 111, whiteFg, darkSh, 0, 76);
			}
		}
		/* Live 16x16 Pokeball sprite from OAM */
		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 16 && sp->pixels.height == 16 && sp->x < 32 && sp->y >= 112) {
				blitSprite(sp, 6, 128, dst);
			}
		}
		/* LvXX + Gender */
		if (!mon.isEgg) {
			char lvBuf[12];
			snprintf(lvBuf, sizeof(lvBuf), "Lv%u", (unsigned) mon.level);
			drawAscii(dst, fNarrow, lvBuf, 25, 129, whiteFg, darkSh, 0);
			if (mon.gender == 0) {
				drawAscii(dst, fNormal, "\x01", 63, 129, p6[7], p6[8], 0);
			} else if (mon.gender == 1) {
				drawAscii(dst, fNormal, "\x02", 63, 129, p6[9], p6[10], 0);
			}
		}
		/* Status icon (32x8 OAM at y >= 136) if any */
		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 32 && sp->pixels.height == 8 && sp->x < 72 && sp->y >= 132) {
				blitSprite(sp, 40, 148, dst);
			}
		}
	} else {
		/* Move Details / Move Replace bottom-left EFFECT box (x = 1..78, y = 110..157) */
		fillRect(dst, 0, 110, 80, H - 110, themePal[15]);
		fillRect(dst, 0, 110, 80, 1, darkBorder);
		drawEmeraldSubheader(dst, themePal, fNarrow, "EFFECT", 1, 79, 111, whiteFg, darkSh);
		fillRoundedRect(dst, 2, 122, 76, 34, themePal[5], 0, 2);
		fillRoundedRect(dst, 2, 122, 47, 34, themePal[12], 0, 2);
		fillRect(dst, 47, 122, 2, 34, themePal[12]);

		uint16_t activeMove = (selMove >= 0 && selMove < 5) ? mon.moves[selMove] : 0;
		if (page == 2) {
			drawAscii(dst, fNarrow, "POWER", 5, 124, whiteFg, darkSh, 0);
			drawAscii(dst, fNarrow, "ACCURACY", 5, 139, whiteFg, darkSh, 0);
			char pwrBuf[8] = "---", accBuf[8] = "---";
			if (activeMove > 0 && activeMove <= 354) {
				const uint8_t* bm = gen3_rom_bytes(snapshot, battle->game->battleMoves + (int64_t) activeMove * 12, 12);
				if (bm) {
					if (bm[1] > 1) {
						snprintf(pwrBuf, sizeof(pwrBuf), "%u", (unsigned) bm[1]);
					}
					if (bm[3] > 0) {
						snprintf(accBuf, sizeof(accBuf), "%u", (unsigned) bm[3]);
					}
				}
			}
			drawAsciiRight(dst, fNarrow, pwrBuf, 75, 124, blackFg, lightSh, 0);
			drawAsciiRight(dst, fNarrow, accBuf, 75, 139, blackFg, lightSh, 0);
		} else {
			/* Contest Moves Details: APPEAL / JAM labels + hearts */
			drawAscii(dst, fNarrow, "APPEAL", 5, 124, whiteFg, darkSh, 0);
			drawAscii(dst, fNarrow, "JAM", 5, 139, whiteFg, darkSh, 0);
			if (activeMove > 0 && activeMove <= 354 && rel->contestMoves && rel->contestEffects) {
				const uint8_t* cm = gen3_rom_bytes(snapshot, rel->contestMoves + (int64_t) activeMove * 8, 8);
				const uint8_t* ce = cm ? gen3_rom_bytes(snapshot, rel->contestEffects + (int64_t) cm[0] * 4, 4) : NULL;
				if (ce) {
					static const uint8_t HEART[5] = { 0x1B, 0x1F, 0x1F, 0x0E, 0x04 };
					int32_t appealH = ce[1] / 10;
					int32_t jamH = ce[2] / 10;
					if (appealH > 8) {
						appealH = 8;
					}
					if (jamH > 8) {
						jamH = 8;
					}
					for (int32_t h = 0; h < appealH; ++h) {
						int32_t hx = 50 + (h % 4) * 6;
						int32_t hy = 124 + (h / 4) * 6;
						for (int32_t r = 0; r < 5; ++r) {
							for (int32_t c = 0; c < 5; ++c) {
								if ((HEART[r] >> (4 - c)) & 1) {
									putPx(dst, hx + c, hy + r, p6[9]);
								}
							}
						}
					}
					for (int32_t h = 0; h < jamH; ++h) {
						int32_t hx = 50 + (h % 4) * 6;
						int32_t hy = 140 + (h / 4) * 6;
						for (int32_t r = 0; r < 5; ++r) {
							for (int32_t c = 0; c < 5; ++c) {
								if ((HEART[r] >> (4 - c)) & 1) {
									putPx(dst, hx + c, hy + r, blackFg);
								}
							}
						}
					}
				}
			}
		}
	}

	/* ---- 3. Right Panel (x = 80..212, y = 16..159) ---- */
	fillRect(dst, 80, 16, W - 80, H - 16, p0[15]);
	fillRect(dst, 80, 18, W - 80, H - 18, themePal[15]);
	fillRect(dst, 80, 18, 1, H - 18, darkBorder);
	fillRect(dst, 80, 18, W - 80, 1, darkBorder);

	if (page == 0) {
		/* ==== EMERALD PAGE 1: POKéMON INFO ==== */
		drawEmeraldSubheader(dst, themePal, fNarrow, "PROFILE", 82, 210, 20, whiteFg, darkSh);
		/* Card 1: OT / IDNo (mint) + TYPE (white) */
		fillRoundedRect(dst, 82, 31, 129, 31, themePal[5], 0, 2);
		fillRoundedRect(dst, 82, 31, 129, 15, themePal[12], 0, 2);
		fillRect(dst, 82, 43, 129, 3, themePal[12]);

		drawAscii(dst, fNarrow, "OT/", 85, 31, whiteFg, darkSh, 0);
		drawGen3(dst, fNarrow, mon.otName, 7, 102, 31, p6[7], p6[8], 0, 148);
		char idBuf[16];
		snprintf(idBuf, sizeof(idBuf), "IDNo%05u", (unsigned) (mon.otId & 0xFFFFu));
		drawAsciiRight(dst, fNarrow, idBuf, 208, 31, whiteFg, darkSh, 0);

		drawAscii(dst, fNarrow, "TYPE/", 85, 47, blackFg, lightSh, 0);
		if (!mon.isEgg) {
			drawEmeraldTypeBadge(dst, battle->assets, mon.type1, 117, 46);
			if (mon.type2 != mon.type1) {
				drawEmeraldTypeBadge(dst, battle->assets, mon.type2, 151, 46);
			}
		}

		/* Card 2: ABILITY */
		drawEmeraldSubheader(dst, themePal, fNarrow, "ABILITY", 82, 210, 64, whiteFg, darkSh);
		fillRoundedRect(dst, 82, 75, 129, 31, themePal[5], 0, 2);
		fillRoundedRect(dst, 82, 75, 129, 15, themePal[12], 0, 2);
		fillRect(dst, 82, 87, 129, 3, themePal[12]);
		if (!mon.isEgg && mon.ability < 78) {
			const uint8_t* abName = gen3_rom_bytes(snapshot, rel->abilityNames + (int64_t) mon.ability * 13, 13);
			if (abName) {
				drawGen3(dst, fNarrow, abName, 12, 85, 75, whiteFg, darkSh, 0, 208);
			}
			uint32_t descPtr = romU32(snapshot, rel->abilityDescPtrs + (int64_t) mon.ability * 4);
			const uint8_t* abDesc = descPtr ? gen3_rom_bytes(snapshot, descPtr, 96) : NULL;
			if (abDesc) {
				drawGen3Wrapped(dst, fNarrow, abDesc, 96, 85, 91, 124, 1, 12, blackFg, lightSh, 0);
			}
		}

		/* Card 3: TRAINER MEMO (tight-line blit from live W23 so red highlights & Egg hatch messages stay exact) */
		drawEmeraldSubheader(dst, themePal, fNarrow, "TRAINER MEMO", 82, 210, 108, whiteFg, darkSh);
		fillRoundedRect(dst, 82, 119, 129, 38, themePal[5], 0, 2);
		const struct GameWindow* wMemo = findWinById(&gw, 23);
		if (wMemo && GameWindows_printed(&gw, wMemo) > 0) {
			blitWindowLines(&gw, wMemo, 85, 121, 123, 3, 12, &s->scratch, dst);
		}
	} else if (page == 1) {
		/* ==== EMERALD PAGE 2: POKéMON SKILLS ==== */
		/* Two separate rounded boxes: ITEM (left) and RIBBON (right) */
		drawEmeraldSubheader(dst, themePal, fNarrow, "ITEM", 82, 144, 20, whiteFg, darkSh);
		drawEmeraldSubheader(dst, themePal, fNarrow, "RIBBON", 148, 210, 20, whiteFg, darkSh);
		fillRoundedRect(dst, 82, 31, 62, 15, themePal[5], 0, 2);
		fillRoundedRect(dst, 148, 31, 63, 15, themePal[5], 0, 2);

		if (mon.item > 0 && mon.item < 378) {
			const uint8_t* itName = gen3_rom_bytes(snapshot, rel->items + (int64_t) mon.item * 44, 14);
			if (itName) {
				int32_t iw = measureGen3(fNarrow, itName, 14, 0);
				drawGen3(dst, fNarrow, itName, 14, 82 + (62 - iw) / 2, 31, blackFg, lightSh, 0, 143);
			}
		} else {
			drawAsciiCenter(dst, fNarrow, "NONE", 82, 144, 31, blackFg, lightSh, 0);
		}

		/* Ribbon text from W21 (or "NONE") */
		const struct GameWindow* wRib = findWinById(&gw, 21);
		if (wRib && GameWindows_printed(&gw, wRib) > 0) {
			/* Center W21's printed content inside the right box (148..211). */
			MenuLayers_blitWindow(&gw, wRib, 140, 30, true, &s->scratch, dst);
		} else {
			drawAsciiCenter(dst, fNarrow, "NONE", 148, 211, 31, blackFg, lightSh, 0);
		}

		/* 2-column STATS box (x = 81..210, y = 59..104) */
		drawEmeraldSubheader(dst, themePal, fNarrow, "STATS", 82, 210, 48, whiteFg, darkSh);
		fillRoundedRect(dst, 81, 59, 130, 46, themePal[5], 0, 2);
		fillRoundedRect(dst, 81, 59, 37, 46, themePal[12], 0, 2);
		fillRect(dst, 115, 59, 3, 46, themePal[12]);
		fillRect(dst, 156, 59, 34, 46, themePal[12]);

		drawAsciiRight(dst, fNarrow, "HP", 116, 60, whiteFg, darkSh, 0);
		drawAsciiRight(dst, fNarrow, "ATTACK", 116, 75, whiteFg, darkSh, 0);
		drawAsciiRight(dst, fNarrow, "DEFENSE", 116, 90, whiteFg, darkSh, 0);
		drawAsciiRight(dst, fNarrow, "SP. ATK", 188, 60, whiteFg, darkSh, 0);
		drawAsciiRight(dst, fNarrow, "SP. DEF", 188, 75, whiteFg, darkSh, 0);
		drawAsciiRight(dst, fNarrow, "SPEED", 188, 90, whiteFg, darkSh, 0);

		char buf[16];
		snprintf(buf, sizeof(buf), "%u/%u", (unsigned) mon.hp, (unsigned) mon.maxHp);
		drawAsciiRight(dst, fNarrow, buf, 154, 60, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.atk);
		drawAsciiRight(dst, fNarrow, buf, 154, 75, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.def);
		drawAsciiRight(dst, fNarrow, buf, 154, 90, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.spatk);
		drawAsciiRight(dst, fNarrow, buf, 209, 60, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.spdef);
		drawAsciiRight(dst, fNarrow, buf, 209, 75, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.speed);
		drawAsciiRight(dst, fNarrow, buf, 209, 90, blackFg, lightSh, 0);

		/* EXP. box (x = 81..210, y = 117..146) */
		drawEmeraldSubheader(dst, themePal, fNarrow, "EXP.", 82, 210, 107, whiteFg, darkSh);
		fillRoundedRect(dst, 81, 117, 130, 30, themePal[5], 0, 2);
		fillRoundedRect(dst, 81, 117, 75, 30, themePal[12], 0, 2);
		fillRect(dst, 153, 117, 3, 30, themePal[12]);

		drawAscii(dst, fNarrow, "EXP. POINTS", 85, 118, whiteFg, darkSh, 0);
		drawAscii(dst, fNarrow, "NEXT LV.", 85, 132, whiteFg, darkSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.exp);
		drawAsciiRight(dst, fNarrow, buf, 208, 118, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.expToNext);
		drawAsciiRight(dst, fNarrow, buf, 208, 132, blackFg, lightSh, 0);

		/* EXP label + full EXP bar (y = 149..156) */
		drawMicroTag(dst, "EXP", 125, 150, themePal[7], darkBorder);
		uint32_t lvSpan = mon.expNextLevel > mon.expCurLevel ? (mon.expNextLevel - mon.expCurLevel) : 0;
		uint32_t lvProg = (mon.exp > mon.expCurLevel && lvSpan > 0) ? (mon.exp - mon.expCurLevel) : 0;
		drawBar(dst, 141, 149, 68, 7, lvProg, lvSpan, p6[7], p6[8], darkSh, darkBorder, whiteFg);
	} else {
		/* ==== EMERALD PAGE 3 (BATTLE MOVES) & PAGE 4 (CONTEST MOVES) ==== */
		drawEmeraldSubheader(dst, themePal, fNarrow, "MOVES", 82, 210, 19, whiteFg, darkSh);
		int32_t listH = moveDetails ? 78 : 66;
		fillRoundedRect(dst, 81, 31, 130, listH, themePal[5], 0, 2);
		fillRect(dst, 115, 31, 57, listH, themePal[12]);

		int32_t rowCount = moveDetails ? 5 : 4;
		int32_t rowStep = 15;
		for (int32_t i = 0; i < rowCount; ++i) {
			int32_t ry = 32 + i * rowStep;
			uint16_t mv = mon.moves[i];
			if (i == 4 && mv == 0) {
				drawAscii(dst, fNarrow, "CANCEL", 117, ry, whiteFg, darkSh, 0);
				continue;
			}
			if (mv == 0 || mv > 354) {
				drawAscii(dst, fNarrow, "-", 117, ry, whiteFg, darkSh, 0);
				drawAsciiCenter(dst, fNarrow, "--", 172, 210, ry, blackFg, lightSh, 0);
				continue;
			}
			/* Type badge (Page 3) or live Contest Category OAM badge (Page 4) */
			if (page == 2) {
				const uint8_t* bm = gen3_rom_bytes(snapshot, battle->game->battleMoves + (int64_t) mv * 12, 12);
				if (bm) {
					drawEmeraldTypeBadge(dst, battle->assets, bm[2], 82, ry);
				}
			} else {
				/* Find matching 32x16 Contest Category OAM sprite at row i (orig y = 32 + i*16). */
				int32_t expectY = 32 + i * 16;
				for (int32_t si = 0; si < spriteCount; ++si) {
					const struct Sprite* sp = &s->scratch.sprites[si];
					if (sp->pixels.width == 32 && sp->pixels.height == 16 && sp->x >= 80 && sp->x <= 92 &&
					    sp->y >= expectY - 4 && sp->y <= expectY + 4) {
						blitSprite(sp, 82, ry, dst);
						break;
					}
				}
			}
			/* Move name (full 12 chars in FONT_NARROW, e.g. THUNDERBOLT / DRAGON CLAW) */
			const uint8_t* mvName = gen3_rom_bytes(snapshot, battle->game->moveNames + (int64_t) mv * 13, 13);
			if (mvName) {
				drawGen3(dst, fNarrow, mvName, 12, 115, ry, whiteFg, darkSh, 0, 174);
			}
			/* PP XX/XX right-aligned */
			char ppBuf[12];
			snprintf(ppBuf, sizeof(ppBuf), "PP%u/%u", (unsigned) mon.pp[i], (unsigned) mon.maxPp[i]);
			uint32_t pfg, psh;
			ppColors(bgPal, 8, mon.pp[i], mon.maxPp[i], &pfg, &psh);
			drawAsciiRight(dst, fNarrow, ppBuf, 210, ry, pfg, psh, 0);
		}

		/* Selection / Swap highlight box in Move Details / Move Replace */
		if (moveDetails) {
			if (swapMove >= 0 && swapMove < 5) {
				drawSelectionBox(dst, 81, 31 + swapMove * rowStep, 130, 16, p6[7], p6[8]);
			}
			if (selMove >= 0 && selMove < 5) {
				drawSelectionBox(dst, 81, 31 + selMove * rowStep, 130, 16, p6[5], p6[6]);
			}
		}

		/* DESCRIPTION box (y = 110..157) */
		drawEmeraldSubheader(dst, themePal, fNarrow, "DESCRIPTION", 82, 210, 110, whiteFg, darkSh);
		fillRoundedRect(dst, 81, 121, 130, 36, themePal[5], 0, 2);
		if (moveDetails) {
			if (page == 2 && selMove >= 0 && selMove < 5 && mon.moves[selMove] > 0) {
				uint32_t dptr = romU32(snapshot, rel->moveDescPtrs + (int64_t) (mon.moves[selMove] - 1) * 4);
				const uint8_t* mdesc = dptr ? gen3_rom_bytes(snapshot, dptr, 128) : NULL;
				if (mdesc) {
					drawGen3Wrapped(dst, fNarrow, mdesc, 128, 84, 122, 124, 3, 12, blackFg, lightSh, 0);
				}
			} else if (page == 3 && selMove >= 0 && selMove < 5 && mon.moves[selMove] > 0 && rel->contestMoves &&
			           rel->contestDescPtrs) {
				const uint8_t* cm = gen3_rom_bytes(snapshot, rel->contestMoves + (int64_t) mon.moves[selMove] * 8, 8);
				uint32_t dptr = cm ? romU32(snapshot, rel->contestDescPtrs + (int64_t) cm[0] * 4) : 0;
				const uint8_t* cdesc = dptr ? gen3_rom_bytes(snapshot, dptr, 128) : NULL;
				if (cdesc) {
					drawGen3Wrapped(dst, fNarrow, cdesc, 128, 84, 122, 124, 3, 12, blackFg, lightSh, 0);
				}
			} else {
				const struct GameWindow* wDesc = findWinById(&gw, 22);
				if (wDesc && GameWindows_printed(&gw, wDesc) > 0) {
					blitWindowLines(&gw, wDesc, 84, 123, 124, 3, 12, &s->scratch, dst);
				}
			}
		}
	}
}

/* ============================================================================================================
 * FIRERED / LEAFGREEN NATIVE 213x160 SUMMARY SCREEN
 * ============================================================================================================ */

static void drawFrlgPill(uint32_t* dst, const struct Gen3Font* font, const char* label, int32_t x, int32_t y, int32_t w,
                         uint32_t pillCol, uint32_t textFg, uint32_t textSh) {
	fillRoundedRect(dst, x, y, w, 11, pillCol, 0, 2);
	drawAsciiCenter(dst, font, label, x, x + w, y - 2, textFg, textSh, 0);
}

static void buildFrlg(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                      const struct SummaryRelease* rel) {
	uint32_t bgPal[256], objPal[256];
	MenuLayers_readUnfadedPalette(snapshot, s->release, bgPal, objPal);
	uint32_t* dst = s->pixels;

	uint32_t sumPtr = ramU32(snapshot, rel->summaryPtr);
	if (sumPtr < 0x02000000u || sumPtr >= 0x02040000u || !battle->assets) {
		fillRect(dst, 0, 0, W, H, bgPal[0]);
		return;
	}

	int32_t page = ramU8(snapshot, (int64_t) sumPtr + 0x3214);
	if (page < 0 || page > 3) {
		page = 0;
	}
	bool moveDetails = (page == 3);
	int32_t dotPage = moveDetails ? 2 : page;

	struct SummaryMon mon;
	readSummaryMon(snapshot, battle->game, rel, (int64_t) sumPtr + 0x3290, 0, &mon);

	struct GameWindows gw;
	GameWindows_init(&gw, s->release, snapshot);
	int32_t spriteCount = MenuLayers_readSprites(snapshot, objPal, &s->scratch);

	/* Detect selected / swap move index in FR/LG Move Details / Move Replace from OAM 64x32 box sprites. */
	int32_t selMove = 0;
	int32_t swapMove = -1;
	if (moveDetails) {
		int32_t y0 = -1, y1 = -1;
		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 64 && sp->pixels.height == 32 && sp->x >= 112 && sp->x <= 128) {
				if (y0 < 0) {
					y0 = sp->y;
				} else if (sp->y != y0 && y1 < 0) {
					y1 = sp->y;
				}
			}
		}
		if (y0 >= 0) {
			selMove = (y0 - 18 + 14) / 28;
			if (selMove < 0) {
				selMove = 0;
			}
			if (selMove > 4) {
				selMove = 4;
			}
			if (y1 >= 0) {
				swapMove = (y1 - 18 + 14) / 28;
				if (swapMove < 0) {
					swapMove = 0;
				}
				if (swapMove > 4) {
					swapMove = 4;
				}
			}
		}
	}

	const struct Gen3Font* fSmall = Gen3Assets_fontsGet(battle->assets, 0);
	const struct Gen3Font* fNormal = Gen3Assets_fontsGet(battle->assets, 2);
	if (!fNormal) {
		fNormal = fSmall;
	}
	if (!fSmall) {
		fSmall = fNormal;
	}

	const uint32_t* p0 = bgPal + 0 * 16; /* Header + purple card */
	const uint32_t* p1 = bgPal + 1 * 16; /* Sprite box stripes */
	const uint32_t* p2 = bgPal + 2 * 16; /* Page 1 peach */
	const uint32_t* p3 = bgPal + 3 * 16; /* Page 2 yellow */
	const uint32_t* p4 = bgPal + 4 * 16; /* Page 3 mint */
	const uint32_t* p7 = bgPal + 7 * 16; /* Text */

	uint32_t whiteFg = p7[1];
	uint32_t darkSh = p7[2];
	uint32_t blackFg = p7[12];
	uint32_t lightSh = p7[3];
	uint32_t borderDark = p0[15];
	uint32_t pillGray = p0[13];

	/* ---- 1. Header Bar (y = 0..15) ---- */
	fillRect(dst, 0, 0, W, 15, p0[1]);
	fillRect(dst, 0, 15, W, 1, borderDark);
	int32_t dotXs[3] = { 96, 108, 120 };
	int32_t cyanEnd = dotXs[2] + 7;
	int32_t tanEnd = dotXs[dotPage] + 6;
	fillRoundedRect(dst, -4, 0, cyanEnd + 4, 15, p0[7], 0, 4);
	fillRoundedRect(dst, -4, 0, tanEnd + 4, 15, p0[2], p0[4], 4);
	fillRect(dst, 0, 0, tanEnd - 2, 1, p0[2]);
	for (int32_t i = 0; i < 3; ++i) {
		uint32_t c;
		if (i == dotPage) {
			c = moveDetails ? p0[12] : p0[14];
		} else {
			c = (i < dotPage) ? p0[6] : p0[4];
		}
		fillRoundedRect(dst, dotXs[i] - 3, 4, 6, 8, c, 0, 1);
	}
	static const char* const FR_TITLES[3] = { "POK\xE9MON INFO", "POK\xE9MON SKILLS", "KNOWN MOVES" };
	drawAscii(dst, fSmall, FR_TITLES[dotPage], 4, 0, whiteFg, darkSh, 0);

	/* Right button prompt from live W1 */
	const struct GameWindow* wHint = findWinById(&gw, 1);
	if (wHint && GameWindows_printed(&gw, wHint) > 0) {
		MenuLayers_blitWindow(&gw, wHint, W - wHint->width * 8 + 2, 0, true, &s->scratch, dst);
	}

	/* ---- 2. Left Card (x = 0..94) ---- */
	if (!moveDetails) {
		/* Standard purple card (x = 0..94, y = 16..103) */
		fillRect(dst, 0, 16, 95, 88, p0[8]);
		fillRect(dst, 94, 16, 1, 88, borderDark);
		fillRect(dst, 0, 103, 95, 1, borderDark);
		if (!mon.isEgg) {
			char lvBuf[12];
			snprintf(lvBuf, sizeof(lvBuf), "Lv%u", (unsigned) mon.level);
			drawAscii(dst, fSmall, lvBuf, 3, 17, whiteFg, darkSh, 0);
			if (mon.gender == 0) {
				drawAscii(dst, fNormal, "\x01", 84, 17, p7[8], p7[9], 0);
			} else if (mon.gender == 1) {
				drawAscii(dst, fNormal, "\x02", 84, 17, p7[4], p7[5], 0);
			}
		}
		drawGen3(dst, fSmall, mon.nickname, 10, 26, 17, whiteFg, darkSh, 0, 82);

		/* Striped sprite box (x = 3..91, y = 32..100) */
		fillStripedRect(dst, 3, 32, 88, 68, p1[1], p1[2]);
		fillRect(dst, 3, 32, 88, 1, p1[5]);
		fillRect(dst, 3, 100, 88, 1, p1[5]);
		fillRect(dst, 3, 32, 1, 69, p1[5]);
		fillRect(dst, 91, 32, 1, 69, p1[5]);

		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 64 && sp->pixels.height == 64) {
				int32_t sy = sp->y;
				if (sy < 22 || sy > 42) {
					sy = 33;
				}
				blitSprite(sp, 15, sy, dst);
			}
		}
		for (int32_t i = 0; i < spriteCount; ++i) {
			const struct Sprite* sp = &s->scratch.sprites[i];
			if (sp->pixels.width == 16 && sp->pixels.height == 16 && sp->x >= 60 && sp->x <= 120 && sp->y >= 60) {
				blitSprite(sp, 73, 82, dst);
			}
		}
	}

	/* ---- 3. Page-specific content ---- */
	if (page == 0) {
		/* ==== FR/LG PAGE 1: POKéMON INFO ==== */
		fillStripedRect(dst, 95, 16, W - 95, 88, p2[1], p2[2]);
		fillStripedRect(dst, 0, 104, W, H - 104, p2[1], p2[2]);

		static const char* const P1_LABELS[6] = { "No", "NAME", "TYPE", "OT", "IDNo", "ITEM" };
		for (int32_t r = 0; r < 6; ++r) {
			int32_t ry = 18 + r * 14;
			drawFrlgPill(dst, fSmall, P1_LABELS[r], 97, ry + 1, 38, pillGray, whiteFg, darkSh);
			fillRoundedRect(dst, 137, ry, 74, 13, p2[5], 0, 2);
		}

		char buf[16];
		if (!mon.isEgg) {
			snprintf(buf, sizeof(buf), "%03u", (unsigned) mon.dexNum);
			drawAscii(dst, fSmall, buf, 140, 17, blackFg, lightSh, 0);
			const uint8_t* spName = (mon.species > 0 && mon.species <= 411)
			                            ? gen3_rom_bytes(snapshot, rel->speciesNames + (int64_t) mon.species * 11, 11)
			                            : NULL;
			if (spName) {
				drawGen3(dst, fSmall, spName, 10, 140, 31, blackFg, lightSh, 0, 209);
			}
			drawFrlgTypeBadge(dst, battle->assets, mon.type1, 139, 47);
			if (mon.type2 != mon.type1) {
				drawFrlgTypeBadge(dst, battle->assets, mon.type2, 173, 47);
			}
			drawGen3(dst, fSmall, mon.otName, 7, 140, 59, blackFg, lightSh, 0, 209);
			snprintf(buf, sizeof(buf), "%05u", (unsigned) (mon.otId & 0xFFFFu));
			drawAscii(dst, fSmall, buf, 140, 73, blackFg, lightSh, 0);
		}
		if (mon.item > 0 && mon.item < 376) {
			const uint8_t* itName = gen3_rom_bytes(snapshot, rel->items + (int64_t) mon.item * 44, 14);
			if (itName) {
				drawGen3(dst, fSmall, itName, 14, 140, 87, blackFg, lightSh, 0, 209);
			}
		} else {
			drawAscii(dst, fSmall, "NONE", 140, 87, blackFg, lightSh, 0);
		}

		/* Full-width TRAINER MEMO */
		drawFrlgPill(dst, fSmall, "TRAINER MEMO", 4, 106, 78, pillGray, whiteFg, darkSh);
		fillRoundedRect(dst, 4, 118, 205, 39, p2[5], 0, 2);
		fillRect(dst, 7, 131, 199, 1, p2[7]);
		fillRect(dst, 7, 144, 199, 1, p2[7]);
		const struct GameWindow* wMemo = findWinById(&gw, 4);
		if (wMemo && GameWindows_printed(&gw, wMemo) > 0) {
			MenuLayers_blitWindowReflow(&gw, wMemo, 8, 120, 197, 3, 13, &s->scratch, dst);
		}
	} else if (page == 1) {
		/* ==== FR/LG PAGE 2: POKéMON SKILLS ==== */
		fillStripedRect(dst, 95, 16, W - 95, 88, p3[1], p3[2]);
		fillStripedRect(dst, 0, 104, W, H - 104, p3[1], p3[2]);

		/* HP + HP bar */
		drawFrlgPill(dst, fSmall, "HP", 97, 19, 48, pillGray, whiteFg, darkSh);
		fillRoundedRect(dst, 147, 18, 64, 12, p3[5], 0, 2);
		char buf[16];
		snprintf(buf, sizeof(buf), "%u/%u", (unsigned) mon.hp, (unsigned) mon.maxHp);
		drawAsciiRight(dst, fSmall, buf, 208, 17, blackFg, lightSh, 0);

		/* HP bar (y = 31..37) */
		uint32_t hpTop = p7[6], hpBot = p7[7];
		if (mon.maxHp > 0 && mon.hp * 5 <= mon.maxHp) {
			hpTop = p7[4];
			hpBot = p7[5];
		} else if (mon.maxHp > 0 && mon.hp * 2 <= mon.maxHp) {
			hpTop = p7[10];
			hpBot = p7[11];
		}
		fillRoundedRect(dst, 140, 31, 12, 7, borderDark, 0, 1);
		drawMicroTag(dst, "HP", 142, 32, p3[11], 0);
		drawBar(dst, 152, 31, 58, 7, mon.hp, mon.maxHp, hpTop, hpBot, darkSh, borderDark, whiteFg);

		/* 5 Stats rows */
		static const char* const STAT_LABELS[5] = { "ATTACK", "DEFENSE", "SP.ATK", "SP.DEF", "SPEED" };
		uint16_t statVals[5] = { mon.atk, mon.def, mon.spatk, mon.spdef, mon.speed };
		for (int32_t i = 0; i < 5; ++i) {
			int32_t ry = 39 + i * 13;
			drawFrlgPill(dst, fSmall, STAT_LABELS[i], 97, ry, 52, pillGray, whiteFg, darkSh);
			fillRoundedRect(dst, 151, ry, 60, 11, p3[5], 0, 2);
			snprintf(buf, sizeof(buf), "%u", (unsigned) statVals[i]);
			drawAsciiRight(dst, fSmall, buf, 208, ry - 2, blackFg, lightSh, 0);
		}

		/* Bottom EXP. POINTS / NEXT LV. / EXP bar / ABILITY */
		drawFrlgPill(dst, fSmall, "EXP.", 4, 108, 48, pillGray, whiteFg, darkSh);
		fillRoundedRect(dst, 54, 106, 155, 25, p3[5], 0, 2);
		fillRect(dst, 56, 118, 151, 1, p3[7]);
		drawAscii(dst, fSmall, "EXP. POINTS", 58, 105, blackFg, lightSh, 0);
		drawAscii(dst, fSmall, "NEXT LV.", 58, 118, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.exp);
		drawAsciiRight(dst, fSmall, buf, 206, 105, blackFg, lightSh, 0);
		snprintf(buf, sizeof(buf), "%u", (unsigned) mon.expToNext);
		drawAsciiRight(dst, fSmall, buf, 206, 118, blackFg, lightSh, 0);

		/* ABILITY + EXP bar row (y = 133..144) */
		drawFrlgPill(dst, fSmall, "ABILITY", 4, 133, 48, pillGray, whiteFg, darkSh);
		fillRoundedRect(dst, 54, 132, 74, 12, p3[5], 0, 2);
		if (!mon.isEgg && mon.ability < 78) {
			const uint8_t* abName = gen3_rom_bytes(snapshot, rel->abilityNames + (int64_t) mon.ability * 13, 13);
			if (abName) {
				drawGen3(dst, fSmall, abName, 12, 57, 131, blackFg, lightSh, 0, 126);
			}
		}
		fillRoundedRect(dst, 129, 134, 16, 7, borderDark, 0, 1);
		drawMicroTag(dst, "EXP", 131, 135, p3[11], 0);
		uint32_t lvSpan = mon.expNextLevel > mon.expCurLevel ? (mon.expNextLevel - mon.expCurLevel) : 0;
		uint32_t lvProg = (mon.exp > mon.expCurLevel && lvSpan > 0) ? (mon.exp - mon.expCurLevel) : 0;
		drawBar(dst, 145, 134, 64, 7, lvProg, lvSpan, p7[8], p7[9], darkSh, borderDark, whiteFg);

		/* Ability description (full width 205px) */
		fillRoundedRect(dst, 4, 145, 205, 13, p3[3], 0, 2);
		if (!mon.isEgg && mon.ability < 78) {
			uint32_t descPtr = romU32(snapshot, rel->abilityDescPtrs + (int64_t) mon.ability * 4);
			const uint8_t* abDesc = descPtr ? gen3_rom_bytes(snapshot, descPtr, 96) : NULL;
			if (abDesc) {
				drawGen3Wrapped(dst, fSmall, abDesc, 96, 8, 144, 198, 1, 12, blackFg, lightSh, 0);
			}
		}
	} else {
		/* ==== FR/LG PAGE 3 (KNOWN MOVES) & PAGE 3d (MOVE DETAILS / REPLACE) ==== */
		if (!moveDetails) {
			/* Clean purple striped bottom-left (no Page 2 yellow bleed-through) */
			fillStripedRect(dst, 0, 104, 95, H - 104, p0[8], p0[9]);
			fillRect(dst, 94, 104, 1, H - 104, borderDark);
		} else {
			/* Left mini-card (x = 0..94, y = 16..55) */
			fillRect(dst, 0, 16, 95, 40, p0[8]);
			fillRect(dst, 94, 16, 1, 40, borderDark);
			fillRect(dst, 0, 55, 95, 1, borderDark);
			/* Live 32x32 mini icon from OAM */
			for (int32_t i = 0; i < spriteCount; ++i) {
				const struct Sprite* sp = &s->scratch.sprites[i];
				if (sp->pixels.width == 32 && sp->pixels.height == 32 && sp->x < 40 && sp->y < 48) {
					blitSprite(sp, 1, 16, dst);
					break;
				}
			}
			drawGen3(dst, fSmall, mon.nickname, 10, 34, 17, whiteFg, darkSh, 0, 83);
			if (mon.gender == 0) {
				drawAscii(dst, fNormal, "\x01", 84, 17, p7[8], p7[9], 0);
			} else if (mon.gender == 1) {
				drawAscii(dst, fNormal, "\x02", 84, 17, p7[4], p7[5], 0);
			}
			drawFrlgTypeBadge(dst, battle->assets, mon.type1, 28, 39);
			if (mon.type2 != mon.type1) {
				drawFrlgTypeBadge(dst, battle->assets, mon.type2, 61, 39);
			}

			/* Left POWER / ACCURACY / EFFECT box (x = 0..94, y = 56..159) */
			fillStripedRect(dst, 0, 56, 95, H - 56, p4[1], p4[2]);
			fillRect(dst, 94, 56, 1, H - 56, borderDark);
			drawFrlgPill(dst, fSmall, "POWER", 2, 59, 48, pillGray, whiteFg, darkSh);
			fillRoundedRect(dst, 52, 58, 40, 12, p4[5], 0, 2);
			drawFrlgPill(dst, fSmall, "ACCURACY", 2, 73, 48, pillGray, whiteFg, darkSh);
			fillRoundedRect(dst, 52, 72, 40, 12, p4[5], 0, 2);
			drawFrlgPill(dst, fSmall, "EFFECT", 2, 87, 48, pillGray, whiteFg, darkSh);
			fillRoundedRect(dst, 2, 99, 91, 59, p4[5], 0, 2);

			uint16_t activeMove = (selMove >= 0 && selMove < 5) ? mon.moves[selMove] : 0;
			char pwrBuf[8] = "---", accBuf[8] = "---";
			if (activeMove > 0 && activeMove <= 354) {
				const uint8_t* bm = gen3_rom_bytes(snapshot, battle->game->battleMoves + (int64_t) activeMove * 12, 12);
				if (bm) {
					if (bm[1] > 1) {
						snprintf(pwrBuf, sizeof(pwrBuf), "%u", (unsigned) bm[1]);
					}
					if (bm[3] > 0) {
						snprintf(accBuf, sizeof(accBuf), "%u", (unsigned) bm[3]);
					}
				}
				uint32_t dptr = romU32(snapshot, rel->moveDescPtrs + (int64_t) (activeMove - 1) * 4);
				const uint8_t* mdesc = dptr ? gen3_rom_bytes(snapshot, dptr, 160) : NULL;
				if (mdesc) {
					drawGen3Wrapped(dst, fSmall, mdesc, 160, 4, 100, 87, 5, 11, blackFg, lightSh, 0);
				}
			}
			drawAsciiCenter(dst, fSmall, pwrBuf, 52, 92, 57, blackFg, lightSh, 0);
			drawAsciiCenter(dst, fSmall, accBuf, 52, 92, 71, blackFg, lightSh, 0);
		}

		/* Right move list (x = 95..212, y = 16..159) */
		fillStripedRect(dst, 95, 16, W - 95, H - 16, p4[1], p4[2]);
		int32_t cardStep = moveDetails ? 27 : 29;
		int32_t cardH = moveDetails ? 25 : 26;
		for (int32_t i = 0; i < 4; ++i) {
			int32_t cy = 19 + i * cardStep;
			fillRoundedRect(dst, 98, cy, 113, cardH, p4[5], 0, 2);
			uint16_t mv = mon.moves[i];
			if (mv == 0 || mv > 354) {
				drawAscii(dst, fSmall, "-", 134, cy + 1, blackFg, lightSh, 0);
				drawAsciiRight(dst, fSmall, "PP--", 208, cy + 11, blackFg, lightSh, 0);
				continue;
			}
			const uint8_t* bm = gen3_rom_bytes(snapshot, battle->game->battleMoves + (int64_t) mv * 12, 12);
			if (bm) {
				drawFrlgTypeBadge(dst, battle->assets, bm[2], 99, cy + 2);
			}
			const uint8_t* mvName = gen3_rom_bytes(snapshot, battle->game->moveNames + (int64_t) mv * 13, 13);
			if (mvName) {
				drawGen3(dst, fNormal, mvName, 12, 133, cy, blackFg, lightSh, 0, 210);
			}
			char ppBuf[12];
			snprintf(ppBuf, sizeof(ppBuf), "PP%u/%u", (unsigned) mon.pp[i], (unsigned) mon.maxPp[i]);
			uint32_t pfg, psh;
			ppColors(bgPal, 8, mon.pp[i], mon.maxPp[i], &pfg, &psh);
			drawAsciiRight(dst, fSmall, ppBuf, 208, cy + 11, pfg, psh, 0);
		}
		if (moveDetails) {
			int32_t cy4 = 19 + 4 * cardStep;
			fillRoundedRect(dst, 98, cy4, 113, 22, p4[5], 0, 2);
			drawAsciiCenter(dst, fNormal, "CANCEL", 98, 211, cy4 + 4, blackFg, lightSh, 0);

			if (swapMove >= 0 && swapMove < 5) {
				int32_t sy = 18 + swapMove * cardStep;
				int32_t sh = (swapMove == 4) ? 24 : (cardH + 2);
				drawSelectionBox(dst, 97, sy, 115, sh, p7[8], p7[9]);
			}
			if (selMove >= 0 && selMove < 5) {
				int32_t sy = 18 + selMove * cardStep;
				int32_t sh = (selMove == 4) ? 24 : (cardH + 2);
				drawSelectionBox(dst, 97, sy, 115, sh, p7[4], p7[5]);
			}
		}
	}
}

/* ---- Public build & render ---- */

void SummaryScreen_build(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                         enum SummaryScreen_Family family) {
	SummaryScreen_prepare(s, battle);
	if (!s->release || !battle) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
		return;
	}
	const struct SummaryRelease* rel = summaryReleaseOf(battle->game->name);
	if (!rel) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
		return;
	}

	if (family == SummaryScreen_EMERALD) {
		buildEmerald(s, battle, snapshot, rel);
	} else {
		buildFrlg(s, battle, snapshot, rel);
	}

	/* Apply the game's palette fade (including black setup frames when palette RAM is all black). */
	const struct Gen3Menus* menus = battle->game->menus;
	struct MenuFade mf = menus ? MenuFade_of(snapshot, menus->paletteFade, false) : MenuFade_CLEAR;
	int64_t fade4 = readFade4(battle, snapshot);
	int32_t fadeAmount = mf.level;
	int32_t fadeColor = mf.white ? 0x7FFF : MenuFade_color(fade4);
	MenuFade_apply(s->pixels, MenuLayers_PIXELS, fadeAmount, fadeColor, s->faded);
}

bool SummaryScreen_render(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                          const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                          bool redraw) {
	enum SummaryScreen_Family family =
	    buffer ? SummaryScreen_detect(battle, buffer) : (s->active ? SummaryScreen_FRLG : SummaryScreen_NONE);
	if (family == SummaryScreen_NONE) {
		s->active = false;
		return false;
	}
	s->active = true;
	if (buffer) {
		SummaryScreen_build(s, battle, buffer, family);
	} else if (!redraw) {
		return true;
	}
	MenuLayers_drawToTarget(target, s->faded, surfaceW, surfaceH, scale, BLACK);
	return true;
}
