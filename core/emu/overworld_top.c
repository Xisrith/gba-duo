/* The Gen III Pokémon overworld on the top screen, widened to 284x160 (see overworld_top.h).
 *
 * Center 240x160 pixels are copied verbatim from mGBA's rendered frame (preserving BG0 dialogue boxes, Start menu,
 * shop menu, map-name popups, and all center sprites pixel-for-pixel). The extra 22px left and 22px right margins are
 * rendered read-only from:
 *   - gBackupMapLayout (plus MapLayout.border for MAPGRID_UNDEFINED 0x3FF and out-of-bounds coordinates),
 *   - gMapHeader.mapLayout->primaryTileset / secondaryTileset (metatile tile entries and layer types),
 *   - live BG VRAM (decompressed & animated tileset graphics) and live Palette RAM (with all fades & tints applied),
 *   - per-scanline DISPCNT, BG1/2/3 CNT/HOFS/VOFS, WIN0/1, and BLDCNT/BLDALPHA/BLDY captured during scanline drawing,
 *   - active gObjectEvents (ignoring the GBA's 240px offScreen/sprite.invisible culling) and visible gSprites whose
 *     screen bounds overlap the 22px left/right margins.
 *
 * Strictly read-only against GBA memory; zero heap allocation (all state is static). */
#include "overworld_top.h"

#include <string.h>

#include <mgba/core/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>
#include <mgba/internal/gba/video.h>

#define LINES 160
#define MAP_OFFSET 7
#define MAPGRID_UNDEFINED 0x03FFu
#define OBJECT_EVENTS_COUNT 16
#define SPRITES_COUNT 64
#define OBJ_TILES_BASE 0x10000u
#define VRAM_SIZE 0x18000u

/* Per-scanline PPU register snapshot captured as mGBA draws each scanline. */
struct OwLine {
	uint16_t dispcnt;
	uint16_t bgcnt[4];
	uint16_t bghofs[4];
	uint16_t bgvofs[4];
	uint16_t win0h, win1h, win0v, win1v;
	uint16_t winin, winout;
	uint16_t mosaic;
	uint16_t bldcnt, bldalpha, bldy;
};

struct OwSprite {
	int x, y, w, h;
	int sw, sh;
	bool affine;
	int16_t pa, pb, pc, pd;
	bool hflip, vflip;
	bool full; /* 256 colours */
	unsigned tile;
	int bank;
	int priority;
	bool semi;
	int sortKey; /* lower drawn first (behind), higher drawn last (in front) */
};

struct OwSprites {
	struct OwSprite s[SPRITES_COUNT];
	int count;
	bool linear;
};

struct OwState {
	struct GBA* gba;
	struct GBAVideoRenderer* renderer;
	void (*next)(struct GBAVideoRenderer* renderer, int y);
	struct OwLine lines[LINES];
	uint32_t frames;
	bool enabled;
	struct EmuOverworldTop cfg;
	/* Temporal continuity for world origin (prevents +/-16px jumps on uniform tiles). */
	bool prevOriginValid;
	int prevWx0;
	int prevWy0;
	int prevHx;
	int prevHy;
	uint32_t prevMapAddr;
	uint32_t prevLayoutAddr;
	/* Double-buffered side-margin sprites: CB2_Overworld updates EWRAM gSprites/gSpriteCoordOffset for frame N+1
	 * before VCount 160, so sprites collected at the end of frame N-1 match mGBA's OAM on frame N pixel-for-pixel. */
	bool prevSpritesValid;
	struct OwSprites prevSprites;
};

static struct OwState g_ow;

static void ow_follow_scanline(struct GBAVideoRenderer* renderer, int y) {
	struct OwState* s = &g_ow;
	if (y >= 0 && y < LINES) {
		const uint16_t* io = s->gba->memory.io;
		struct OwLine* l = &s->lines[y];
		l->dispcnt = io[REG_DISPCNT >> 1];
		for (int b = 0; b < 4; b++) {
			l->bgcnt[b] = io[(REG_BG0CNT >> 1) + b];
			l->bghofs[b] = io[(REG_BG0HOFS >> 1) + b * 2];
			l->bgvofs[b] = io[(REG_BG0VOFS >> 1) + b * 2];
		}
		l->win0h = io[REG_WIN0H >> 1];
		l->win1h = io[REG_WIN1H >> 1];
		l->win0v = io[REG_WIN0V >> 1];
		l->win1v = io[REG_WIN1V >> 1];
		l->winin = io[REG_WININ >> 1];
		l->winout = io[REG_WINOUT >> 1];
		l->mosaic = io[REG_MOSAIC >> 1];
		l->bldcnt = io[REG_BLDCNT >> 1];
		l->bldalpha = io[REG_BLDALPHA >> 1];
		l->bldy = io[REG_BLDY >> 1];
		if (y == LINES - 1) {
			s->frames++;
		}
	}
	s->next(renderer, y);
}

void overworld_top_attach(struct mCore* core) {
	overworld_top_detach();
	if (!core || core->platform(core) != mPLATFORM_GBA) {
		return;
	}
	struct GBA* gba = core->board;
	struct GBAVideoRenderer* r = gba->video.renderer;
	if (!r || !r->drawScanline) {
		return;
	}
	bool enabled = g_ow.enabled;
	struct EmuOverworldTop cfg = g_ow.cfg;
	memset(&g_ow, 0, sizeof(g_ow));
	g_ow.gba = gba;
	g_ow.renderer = r;
	g_ow.next = r->drawScanline;
	g_ow.enabled = enabled;
	g_ow.cfg = cfg;
	r->drawScanline = ow_follow_scanline;
}

void overworld_top_detach(void) {
	struct OwState* s = &g_ow;
	if (s->renderer && s->renderer->drawScanline == ow_follow_scanline) {
		s->renderer->drawScanline = s->next;
	}
	memset(s, 0, sizeof(*s));
}

void overworld_top_restart(void) {
	g_ow.prevOriginValid = false;
	g_ow.prevSpritesValid = false;
}

void overworld_top_set_config(const struct EmuOverworldTop* config) {
	if (config) {
		g_ow.cfg = *config;
		g_ow.enabled = true;
	} else {
		g_ow.enabled = false;
	}
	overworld_top_restart();
}

/* ---- Read-only GBA bus helpers ---- */

static inline bool is_ewram(uint32_t addr, uint32_t len) {
	return addr >= 0x02000000u && addr <= 0x02040000u && len <= 0x02040000u - addr;
}

static inline bool is_iwram(uint32_t addr, uint32_t len) {
	return addr >= 0x03000000u && addr <= 0x03008000u && len <= 0x03008000u - addr;
}

static inline bool is_rom(const struct GBA* gba, uint32_t addr, uint32_t len) {
	if (addr < 0x08000000u || !gba->memory.rom) {
		return false;
	}
	uint32_t off = addr - 0x08000000u;
	return off <= gba->memory.romSize && len <= gba->memory.romSize - off;
}

static inline const uint8_t* bus_ptr(const struct GBA* gba, uint32_t addr, uint32_t len) {
	if (is_ewram(addr, len)) {
		return (const uint8_t*) gba->memory.wram + (addr - 0x02000000u);
	}
	if (is_iwram(addr, len)) {
		return (const uint8_t*) gba->memory.iwram + (addr - 0x03000000u);
	}
	if (is_rom(gba, addr, len)) {
		return (const uint8_t*) gba->memory.rom + (addr - 0x08000000u);
	}
	return NULL;
}

static inline uint8_t rd8(const struct GBA* gba, uint32_t addr) {
	const uint8_t* p = bus_ptr(gba, addr, 1);
	return p ? p[0] : 0;
}

static inline uint16_t rd16(const struct GBA* gba, uint32_t addr) {
	const uint8_t* p = bus_ptr(gba, addr, 2);
	return p ? (uint16_t) (p[0] | ((uint16_t) p[1] << 8)) : 0;
}

static inline uint32_t rd32(const struct GBA* gba, uint32_t addr) {
	const uint8_t* p = bus_ptr(gba, addr, 4);
	return p ? ((uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24)) : 0;
}

/* ---- Resolved map & tileset pointers for the current frame ---- */

struct OwMap {
	int width;
	int height;
	uint32_t mapAddr;
	uint32_t layoutAddr;
	const uint8_t* map; /* EWRAM BackupMapLayout.map, width * height * 2 bytes */
	const uint8_t* border;
	int borderW;
	int borderH;
	const uint8_t* primMetatiles;
	const uint8_t* primAttr;
	const uint8_t* secMetatiles;
	const uint8_t* secAttr;
	uint16_t primaryCount;
	bool isFrlg;
};

static bool resolve_map(const struct GBA* gba, const struct EmuOverworldTop* cfg, struct OwMap* out) {
	int32_t bw = (int32_t) rd32(gba, cfg->backupMapLayout + 0);
	int32_t bh = (int32_t) rd32(gba, cfg->backupMapLayout + 4);
	uint32_t mapAddr = rd32(gba, cfg->backupMapLayout + 8);
	if (bw <= 0 || bw > 512 || bh <= 0 || bh > 512) {
		return false;
	}
	uint32_t mapBytes = (uint32_t) bw * (uint32_t) bh * 2u;
	const uint8_t* mapPtr = bus_ptr(gba, mapAddr, mapBytes);
	if (!mapPtr) {
		return false;
	}
	uint32_t layoutAddr = rd32(gba, cfg->mapHeader + 0);
	if (!is_rom(gba, layoutAddr, 0x1Cu)) {
		return false;
	}
	uint32_t borderAddr = rd32(gba, layoutAddr + 8);
	uint32_t primTs = rd32(gba, layoutAddr + 16);
	uint32_t secTs = rd32(gba, layoutAddr + 20);
	if (!is_rom(gba, primTs, 0x18u) || !is_rom(gba, secTs, 0x18u)) {
		return false;
	}
	uint32_t attrOff = cfg->isFrlg ? 20u : 16u;
	uint32_t primMtAddr = rd32(gba, primTs + 12);
	uint32_t primAttrAddr = rd32(gba, primTs + attrOff);
	uint32_t secMtAddr = rd32(gba, secTs + 12);
	uint32_t secAttrAddr = rd32(gba, secTs + attrOff);
	uint32_t primCount = cfg->primaryMetatiles;
	uint32_t secCount = 1024u - primCount;
	uint32_t attrElem = cfg->isFrlg ? 4u : 2u;
	const uint8_t* primMt = bus_ptr(gba, primMtAddr, primCount * 16u);
	const uint8_t* primAttr = bus_ptr(gba, primAttrAddr, primCount * attrElem);
	const uint8_t* secMt = bus_ptr(gba, secMtAddr, secCount * 16u);
	const uint8_t* secAttr = bus_ptr(gba, secAttrAddr, secCount * attrElem);
	if (!primMt || !primAttr || !secMt || !secAttr) {
		return false;
	}
	int borderW = 2;
	int borderH = 2;
	if (cfg->isFrlg) {
		int w = rd8(gba, layoutAddr + 0x18);
		int h = rd8(gba, layoutAddr + 0x19);
		if (w > 0 && w <= 16) borderW = w;
		if (h > 0 && h <= 16) borderH = h;
	}
	const uint8_t* borderPtr = bus_ptr(gba, borderAddr, (uint32_t) (borderW * borderH) * 2u);
	out->width = bw;
	out->height = bh;
	out->mapAddr = mapAddr;
	out->layoutAddr = layoutAddr;
	out->map = mapPtr;
	out->border = borderPtr;
	out->borderW = borderW;
	out->borderH = borderH;
	out->primMetatiles = primMt;
	out->primAttr = primAttr;
	out->secMetatiles = secMt;
	out->secAttr = secAttr;
	out->primaryCount = cfg->primaryMetatiles;
	out->isFrlg = cfg->isFrlg;
	return true;
}

static bool bg_layout_is_overworld(const struct OwLine* l) {
	if (l->dispcnt & 0x80) {
		return true; /* forced blank during a single warp frame: keep width */
	}
	if ((l->dispcnt & 7) != 0) {
		return false; /* must be Mode 0 */
	}
	/* BG1, BG2, BG3: 4bpp (bit 7 == 0), 32x32 tiles (bits 14-15 == 0), charBase 0 (bits 2-3 == 0). */
	for (int b = 1; b <= 3; b++) {
		uint16_t cnt = l->bgcnt[b];
		if ((cnt & 0xC08Cu) != 0) {
			return false;
		}
	}
	return true;
}

bool overworld_top_ready(void) {
	const struct OwState* s = &g_ow;
	if (!s->enabled || !s->gba || s->frames == 0) {
		return false;
	}
	const struct EmuOverworldTop* cfg = &s->cfg;
	if ((rd8(s->gba, cfg->gMain + cfg->inBattleOffset) & 0x02u) != 0) {
		return false;
	}
	if (rd32(s->gba, cfg->gMain + 4) != cfg->overworldCb2) {
		return false;
	}
	if (cfg->helpActive != 0 && rd8(s->gba, cfg->helpActive) != 0) {
		return false;
	}
	bool anyNonBlank = false;
	for (int y = 0; y < LINES; y++) {
		if (!bg_layout_is_overworld(&s->lines[y])) {
			return false;
		}
		if (!(s->lines[y].dispcnt & 0x80)) {
			anyNonBlank = true;
		}
	}
	if (!anyNonBlank) {
		return true; /* entire frame forced-blank while in CB2_Overworld: stay 284x160 white */
	}
	struct OwMap map;
	return resolve_map(s->gba, cfg, &map);
}

/* ---- Metatile lookup & BG1/BG2/BG3 tile entries ---- */

static inline uint16_t le16(const uint8_t* p) {
	return (uint16_t) (p[0] | ((uint16_t) p[1] << 8));
}

static inline uint32_t le32(const uint8_t* p) {
	return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static inline int pos_mod(int v, int m) {
	int r = v % m;
	return r < 0 ? r + m : r;
}

static uint16_t map_metatile_id(const struct OwMap* m, int mx, int my) {
	uint16_t mt = MAPGRID_UNDEFINED;
	if (mx >= 0 && mx < m->width && my >= 0 && my < m->height) {
		mt = le16(m->map + ((size_t) my * (size_t) m->width + (size_t) mx) * 2u) & 0x03FFu;
	}
	if (mt == MAPGRID_UNDEFINED && m->border) {
		int bx = pos_mod(mx - MAP_OFFSET, m->borderW);
		int by = pos_mod(my - MAP_OFFSET, m->borderH);
		mt = le16(m->border + ((size_t) by * (size_t) m->borderW + (size_t) bx) * 2u) & 0x03FFu;
	}
	return mt;
}

static inline int floor_div16(int v) {
	return v >= 0 ? v / 16 : -((-v + 15) / 16);
}

static inline int floor_div8(int v) {
	return v >= 0 ? v / 8 : -((-v + 7) / 8);
}

/* Returns the 3 GBA tilemap entries (BG1, BG2, BG3) for world pixel (wx, wy). */
static void metatile_bg_entries(const struct OwMap* m, int wx, int wy, uint16_t out[3]) {
	int mx = floor_div16(wx);
	int my = floor_div16(wy);
	int sub = ((floor_div8(wy) & 1) << 1) | (floor_div8(wx) & 1);
	uint16_t mt = map_metatile_id(m, mx, my);
	const uint8_t* mtBase;
	unsigned ltype;
	if (mt < m->primaryCount) {
		mtBase = m->primMetatiles + (size_t) mt * 16u;
		ltype = m->isFrlg ? ((le32(m->primAttr + (size_t) mt * 4u) >> 29) & 3u)
		                  : ((le16(m->primAttr + (size_t) mt * 2u) >> 12) & 0xFu);
	} else {
		uint32_t lid = (uint32_t) mt - m->primaryCount;
		mtBase = m->secMetatiles + (size_t) lid * 16u;
		ltype = m->isFrlg ? ((le32(m->secAttr + (size_t) lid * 4u) >> 29) & 3u)
		                  : ((le16(m->secAttr + (size_t) lid * 2u) >> 12) & 0xFu);
	}
	uint16_t bottom = le16(mtBase + (size_t) sub * 2u);
	uint16_t top = le16(mtBase + (size_t) (4 + sub) * 2u);
	if (ltype == 1) { /* METATILE_LAYER_TYPE_COVERED */
		out[0] = 0;
		out[1] = top;
		out[2] = bottom;
	} else if (ltype == 2) { /* METATILE_LAYER_TYPE_SPLIT */
		out[0] = top;
		out[1] = 0;
		out[2] = bottom;
	} else { /* METATILE_LAYER_TYPE_NORMAL (0) */
		out[0] = top;
		out[1] = bottom;
		out[2] = 0x3014u;
	}
}

/* ---- World origin resolution (synced pixel-exact to live VRAM BG1/BG2/BG3 tilemaps) ---- */

static inline uint16_t vram_map_entry(const uint8_t* vram, uint16_t bgcnt, int tx, int ty) {
	uint32_t sb = ((uint32_t) (bgcnt >> 8) & 31u) * 0x800u;
	uint32_t at = sb + (uint32_t) (((ty & 31) * 32) + (tx & 31)) * 2u;
	return le16(vram + at);
}

static inline int signed8(int v) {
	v &= 0xFF;
	return v >= 128 ? v - 256 : v;
}

#define SCORE_POINTS 21
#define SCORE_MAX (SCORE_POINTS * 3)

static int score_origin(const struct OwMap* m, const uint8_t* vram, const struct OwLine* ref, int wx0, int wy0) {
	/* 21 points covering both left (x=0) and right (x=224) seam columns plus an interior grid, so uniform interiors
	 * (grass/floor/water) cannot override trees/walls/houses at the 240x160 boundaries. */
	static const int pts[SCORE_POINTS][2] = {
		{ 0, 16 },   { 0, 48 },   { 0, 80 },   { 0, 112 },  { 0, 144 },
		{ 224, 16 }, { 224, 48 }, { 224, 80 }, { 224, 112 }, { 224, 144 },
		{ 32, 32 },  { 80, 16 },  { 128, 32 }, { 176, 32 },
		{ 48, 80 },  { 112, 72 }, { 176, 80 },
		{ 48, 128 }, { 112, 128 }, { 176, 128 }, { 208, 128 },
	};
	int hx = ref->bghofs[2] & 0xFF;
	int hy = ref->bgvofs[2] & 0xFF;
	int score = 0;
	for (int i = 0; i < SCORE_POINTS; i++) {
		int sx = pts[i][0];
		int sy = pts[i][1];
		uint16_t entries[3];
		metatile_bg_entries(m, wx0 + sx, wy0 + sy, entries);
		int vtx = ((sx + hx) >> 3) & 31;
		int vty = ((sy + hy) >> 3) & 31;
		for (int b = 0; b < 3; b++) {
			if (entries[b] == vram_map_entry(vram, ref->bgcnt[b + 1], vtx, vty)) {
				score++;
			}
		}
	}
	return score;
}

static void find_world_origin(struct OwState* s, const struct OwMap* m, const struct OwLine* ref, bool sameMap,
                              int* outWx0, int* outWy0) {
	const struct GBA* gba = s->gba;
	const struct EmuOverworldTop* cfg = &s->cfg;
	const uint8_t* vram = (const uint8_t*) gba->video.vram;
	uint32_t sb1 = rd32(gba, cfg->saveBlock1Ptr);
	int16_t posX = (int16_t) rd16(gba, sb1 + 0);
	int16_t posY = (int16_t) rd16(gba, sb1 + 2);
	int hx = ref->bghofs[2] & 0xFF;
	int hy = ref->bgvofs[2] & 0xFF;
	int estX = (int) posX * 16 + (hx & 15);
	int estY = (int) posY * 16 + 32 + (hy & 15);

	int bestScore = -1;
	int bestX = estX;
	int bestY = estY;

	/* 1. Temporal continuity: test previous frame's origin advanced by the exact PPU scroll delta first.
	 * Only a strictly higher score may displace it, preventing +/-16px mid-step jumps on uniform tiles. */
	if (sameMap) {
		int predX = s->prevWx0 + signed8(hx - s->prevHx);
		int predY = s->prevWy0 + signed8(hy - s->prevHy);
		bestScore = score_origin(m, vram, ref, predX, predY);
		bestX = predX;
		bestY = predY;
		if (bestScore == SCORE_MAX) {
			goto done;
		}
	}

	/* 2. Direct estimate from SaveBlock1.pos + BG2HOFS/VOFS. */
	{
		int sc = score_origin(m, vram, ref, estX, estY);
		if (sc > bestScore) {
			bestScore = sc;
			bestX = estX;
			bestY = estY;
			if (bestScore == SCORE_MAX) {
				goto done;
			}
		}
	}

	/* 3. Mid-step walking or screen shake: +/- 1 metatile. */
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			if (dx == 0 && dy == 0) continue;
			int sc = score_origin(m, vram, ref, estX + dx * 16, estY + dy * 16);
			if (sc > bestScore) {
				bestScore = sc;
				bestX = estX + dx * 16;
				bestY = estY + dy * 16;
				if (bestScore == SCORE_MAX) {
					goto done;
				}
			}
		}
	}

	/* 4. Cutscene camera panning: +/- 6 metatiles. */
	for (int dy = -6; dy <= 6; dy++) {
		for (int dx = -6; dx <= 6; dx++) {
			if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) continue;
			int sc = score_origin(m, vram, ref, estX + dx * 16, estY + dy * 16);
			if (sc > bestScore) {
				bestScore = sc;
				bestX = estX + dx * 16;
				bestY = estY + dy * 16;
				if (bestScore == SCORE_MAX) {
					goto done;
				}
			}
		}
	}

done:
	s->prevWx0 = bestX;
	s->prevWy0 = bestY;
	s->prevHx = hx;
	s->prevHy = hy;
	s->prevMapAddr = m->mapAddr;
	s->prevLayoutAddr = m->layoutAddr;
	s->prevOriginValid = true;
	*outWx0 = bestX;
	*outWy0 = bestY;
}

/* ---- Side-margin NPCs & sprites (Phase 2) ---- */

struct OwObjPx {
	uint16_t index;
	uint8_t priority;
	uint8_t semi;
};

static const uint8_t OW_SPRITE_W[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
static const uint8_t OW_SPRITE_H[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };

static inline int imin(int a, int b) {
	return a < b ? a : b;
}

static inline int imax(int a, int b) {
	return a > b ? a : b;
}

static void add_gba_sprite(const struct GBA* gba, const struct EmuOverworldTop* cfg, int spriteId, bool ignoreInvisible,
                           int coordOffX, int coordOffY, int topBar, int botBar, struct OwSprites* out) {
	if (out->count >= SPRITES_COUNT) {
		return;
	}
	uint32_t sp = cfg->sprites + (uint32_t) spriteId * 0x44u;
	uint8_t flags = rd8(gba, sp + 0x3E);
	if (!(flags & 0x01u)) {
		return; /* !inUse */
	}
	if (!ignoreInvisible && (flags & 0x04u)) {
		return; /* invisible */
	}
	uint16_t a0 = rd16(gba, sp + 0);
	uint16_t a1 = rd16(gba, sp + 2);
	uint16_t a2 = rd16(gba, sp + 4);
	bool affine = (a0 & 0x100u) != 0;
	if (!affine && (a0 & 0x200u)) {
		return; /* hidden via OAM attr0 */
	}
	if (((a0 >> 10) & 3u) >= 2u) {
		return; /* OBJ window or invalid */
	}
	int shape = a0 >> 14;
	int size = a1 >> 14;
	if (shape == 3) {
		return;
	}
	int sw = OW_SPRITE_W[shape][size];
	int sh = OW_SPRITE_H[shape][size];
	bool twice = affine && (a0 & 0x200u);
	int w = twice ? sw * 2 : sw;
	int h = twice ? sh * 2 : sh;
	int pos1x = (int16_t) rd16(gba, sp + 0x20);
	int pos1y = (int16_t) rd16(gba, sp + 0x22);
	int pos2x = (int16_t) rd16(gba, sp + 0x24);
	int pos2y = (int16_t) rd16(gba, sp + 0x26);
	int cx = (int8_t) rd8(gba, sp + 0x28);
	int cy = (int8_t) rd8(gba, sp + 0x29);
	bool coordOff = (flags & 0x02u) != 0;
	int sx = pos1x + pos2x + cx + (coordOff ? coordOffX : 0);
	int sy = pos1y + pos2y + cy + (coordOff ? coordOffY : 0);

	/* Must overlap the extended viewport [-22, 262) x [-topBar, 160 + botBar) and at least one outer margin. */
	if (sy >= LINES + botBar || sy + h <= -topBar) {
		return;
	}
	if (sx >= OVERWORLD_TOP_W - OVERWORLD_TOP_LEFT || sx + w <= -OVERWORLD_TOP_LEFT) {
		return;
	}
	bool inLeft = sx < 0;
	bool inRight = sx + w > GBA_VIDEO_HORIZONTAL_PIXELS;
	bool inTop = topBar > 0 && sy < 0;
	bool inBot = botBar > 0 && sy + h > LINES;
	if (!inLeft && !inRight && !inTop && !inBot) {
		return;
	}

	struct OwSprite* s = &out->s[out->count++];
	s->x = sx;
	s->y = sy;
	s->w = w;
	s->h = h;
	s->sw = sw;
	s->sh = sh;
	s->affine = affine;
	if (affine) {
		int group = (a1 >> 9) & 31;
		const uint16_t* oam = gba->video.oam.raw;
		s->pa = (int16_t) oam[group * 16 + 3];
		s->pb = (int16_t) oam[group * 16 + 7];
		s->pc = (int16_t) oam[group * 16 + 11];
		s->pd = (int16_t) oam[group * 16 + 15];
		s->hflip = false;
		s->vflip = false;
	} else {
		s->pa = s->pb = s->pc = s->pd = 0;
		s->hflip = (a1 & 0x1000u) != 0;
		s->vflip = (a1 & 0x2000u) != 0;
	}
	s->full = (a0 & 0x2000u) != 0;
	s->tile = a2 & 0x3FFu;
	s->bank = s->full ? 0 : (int) ((a2 >> 12) << 4);
	s->priority = (a2 >> 10) & 3;
	s->semi = ((a0 >> 10) & 3u) == 1u;
	int subprio = rd8(gba, sp + 0x43);
	/* Lower foot Y drawn first (behind), higher foot Y drawn last (in front); lower subpriority in front. */
	s->sortKey = ((sy + h) << 8) - subprio;
}

static void sprites_collect(const struct GBA* gba, const struct EmuOverworldTop* cfg, uint16_t dispcnt, int topBar,
                            int botBar, struct OwSprites* out) {
	out->count = 0;
	out->linear = (dispcnt & 0x40u) != 0;
	if (!(dispcnt & 0x1000u)) {
		return;
	}
	int coordOffX = (int16_t) rd16(gba, cfg->spriteCoordOffset + 0);
	int coordOffY = (int16_t) rd16(gba, cfg->spriteCoordOffset + 2);
	bool seen[SPRITES_COUNT];
	memset(seen, 0, sizeof(seen));

	/* 1. Active gObjectEvents (ignoring the GBA's 240x160 offScreen / sprite->invisible culling). */
	for (int i = 0; i < OBJECT_EVENTS_COUNT; i++) {
		uint32_t oe = cfg->objectEvents + (uint32_t) i * 0x24u;
		uint32_t flags = rd32(gba, oe + 0);
		if (!(flags & 1u)) {
			continue; /* !active */
		}
		if (flags & (1u << 13)) {
			continue; /* objEvent->invisible */
		}
		uint8_t sid = rd8(gba, oe + 4);
		if (sid >= SPRITES_COUNT || seen[sid]) {
			continue;
		}
		seen[sid] = true;
		add_gba_sprite(gba, cfg, sid, true, coordOffX, coordOffY, topBar, botBar, out);
	}

	/* 2. Other visible gSprites overlapping the margins (shadows, tall grass overlays, weather, etc.). */
	for (int sid = 0; sid < SPRITES_COUNT; sid++) {
		if (seen[sid]) {
			continue;
		}
		add_gba_sprite(gba, cfg, sid, false, coordOffX, coordOffY, topBar, botBar, out);
	}

	/* Sort back-to-front (ascending sortKey, so higher Y / frontmost sprite is drawn last and wins). */
	for (int i = 1; i < out->count; i++) {
		struct OwSprite tmp = out->s[i];
		int j = i - 1;
		while (j >= 0 && out->s[j].sortKey > tmp.sortKey) {
			out->s[j + 1] = out->s[j];
			j--;
		}
		out->s[j + 1] = tmp;
	}
}

static inline int sprite_texel(const uint8_t* vram, const struct OwSprites* all, const struct OwSprite* s, int tx,
                               int ty) {
	unsigned tilesWide = (unsigned) s->sw >> 3;
	unsigned tile;
	uint32_t at;
	if (s->full) {
		tile = s->tile + (all->linear ? ((unsigned) (ty >> 3) * tilesWide + (unsigned) (tx >> 3)) * 2u
		                              : (unsigned) (ty >> 3) * 32u + (unsigned) (tx >> 3) * 2u);
		at = OBJ_TILES_BASE + (tile & 0x3FFu) * 32u + (uint32_t) ((ty & 7) * 8 + (tx & 7));
		return at < VRAM_SIZE ? vram[at] : 0;
	}
	tile = s->tile + (all->linear ? (unsigned) (ty >> 3) * tilesWide + (unsigned) (tx >> 3)
	                              : (unsigned) (ty >> 3) * 32u + (unsigned) (tx >> 3));
	at = OBJ_TILES_BASE + (tile & 0x3FFu) * 32u + (uint32_t) ((ty & 7) * 4 + ((tx & 7) >> 1));
	if (at >= VRAM_SIZE) {
		return 0;
	}
	int index = (tx & 1) ? (vram[at] >> 4) : (vram[at] & 15);
	return index ? (s->bank | index) : 0;
}

static bool sprite_run(const uint8_t* vram, const struct OwSprites* all, int y, int x0, int n, struct OwObjPx* out) {
	bool any = false;
	for (int i = 0; i < all->count; i++) {
		const struct OwSprite* s = &all->s[i];
		if (y < s->y || y >= s->y + s->h) {
			continue;
		}
		int from = imax(x0, s->x);
		int to = imin(x0 + n, s->x + s->w);
		if (from >= to) {
			continue;
		}
		if (!any) {
			memset(out, 0, (size_t) n * sizeof(*out));
			any = true;
		}
		int py = y - s->y;
		for (int x = from; x < to; x++) {
			int px = x - s->x;
			int tx, ty;
			if (s->affine) {
				int cx = px - s->w / 2;
				int cy = py - s->h / 2;
				tx = ((s->pa * cx + s->pb * cy) >> 8) + s->sw / 2;
				ty = ((s->pc * cx + s->pd * cy) >> 8) + s->sh / 2;
				if (tx < 0 || tx >= s->sw || ty < 0 || ty >= s->sh) {
					continue;
				}
			} else {
				tx = s->hflip ? s->sw - 1 - px : px;
				ty = s->vflip ? s->sh - 1 - py : py;
			}
			int index = sprite_texel(vram, all, s, tx, ty);
			if (!index) {
				continue;
			}
			struct OwObjPx* o = &out[x - x0];
			if (o->index && o->priority < s->priority) {
				continue;
			}
			o->index = (uint16_t) (256 + index);
			o->priority = (uint8_t) s->priority;
			o->semi = s->semi ? 1 : 0;
		}
	}
	return any;
}

/* ---- Windows, blending & brightness (matching mGBA's software renderer to the bit) ---- */

static inline bool inside_win(uint16_t range, int at, int limit) {
	int from = range >> 8;
	int to = range & 0xFF;
	if (to > limit) {
		to = limit;
	}
	return from <= to ? (at >= from && at < to) : (at >= from || at < to);
}

static inline uint8_t window_control(const struct OwLine* l, int edgeX, int y) {
	if (!(l->dispcnt & 0xE000u)) {
		return 0x3Fu;
	}
	if ((l->dispcnt & 0x2000u) && inside_win(l->win0h, edgeX, GBA_VIDEO_HORIZONTAL_PIXELS) &&
	    inside_win(l->win0v, y, GBA_VIDEO_VERTICAL_PIXELS)) {
		return (uint8_t) (l->winin & 0x3Fu);
	}
	if ((l->dispcnt & 0x4000u) && inside_win(l->win1h, edgeX, GBA_VIDEO_HORIZONTAL_PIXELS) &&
	    inside_win(l->win1v, y, GBA_VIDEO_VERTICAL_PIXELS)) {
		return (uint8_t) ((l->winin >> 8) & 0x3Fu);
	}
	return (uint8_t) (l->winout & 0x3Fu);
}

static inline color_t brighten(color_t color, int y) {
	color_t c = 0;
	color_t a = color & 0xFFu;
	c |= (a + ((0xFFu - a) * (unsigned) y) / 16u) & 0xFFu;
	a = color & 0xFF00u;
	c |= (a + ((0xFF00u - a) * (unsigned) y) / 16u) & 0xFF00u;
	a = color & 0xFF0000u;
	c |= (a + ((0xFF0000u - a) * (unsigned) y) / 16u) & 0xFF0000u;
	return c;
}

static inline color_t darken(color_t color, int y) {
	color_t c = 0;
	color_t a = color & 0xFFu;
	c |= (a - (a * (unsigned) y) / 16u) & 0xFFu;
	a = color & 0xFF00u;
	c |= (a - (a * (unsigned) y) / 16u) & 0xFF00u;
	a = color & 0xFF0000u;
	c |= (a - (a * (unsigned) y) / 16u) & 0xFF0000u;
	return c;
}

static inline int clamp16(int v) {
	return v > 16 ? 16 : v;
}

static inline int bg_tile_pixel(const uint8_t* vram, uint16_t entry, int wx, int wy) {
	int fx = wx & 7;
	int fy = wy & 7;
	if (entry & 0x400u) fx = 7 - fx;
	if (entry & 0x800u) fy = 7 - fy;
	uint8_t pair = vram[(uint32_t) (entry & 0x3FFu) * 32u + (uint32_t) (fy * 4 + (fx >> 1))];
	int index = (fx & 1) ? (pair >> 4) : (pair & 15);
	return index ? (((entry >> 12) << 4) | index) : 0;
}

/* Composites one margin pixel from BG1, BG2, BG3, optional sprite, and backdrop under line [l] and window [control]. */
static color_t compose_pixel(const color_t colors[512], const struct OwLine* l, uint8_t control,
                             const int bgIdx[3], const struct OwObjPx* obj) {
	int layer[5];
	int rank[5];
	color_t col[5];
	int count = 0;

	for (int b = 0; b < 3; b++) {
		int bg = b + 1; /* 1, 2, 3 */
		if (bgIdx[b] && (l->dispcnt & (0x100u << bg)) && (control & (1u << bg))) {
			layer[count] = bg;
			rank[count] = (l->bgcnt[bg] & 3) * 8 + 1 + bg;
			col[count++] = colors[bgIdx[b]];
		}
	}
	if (obj && obj->index && (l->dispcnt & 0x1000u) && (control & 0x10u)) {
		layer[count] = 4;
		rank[count] = (int) obj->priority * 8;
		col[count++] = colors[obj->index];
	}
	layer[count] = 5; /* backdrop */
	rank[count] = 99;
	col[count++] = colors[0];

	/* Insertion sort by ascending rank (frontmost first). */
	for (int i = 1; i < count; i++) {
		int tl = layer[i];
		int tr = rank[i];
		color_t tc = col[i];
		int j = i - 1;
		while (j >= 0 && rank[j] > tr) {
			layer[j + 1] = layer[j];
			rank[j + 1] = rank[j];
			col[j + 1] = col[j];
			j--;
		}
		layer[j + 1] = tl;
		rank[j + 1] = tr;
		col[j + 1] = tc;
	}

	color_t out = col[0];
	int effect = (l->bldcnt >> 6) & 3;
	bool under = count > 1 && (l->bldcnt & (0x100u << layer[1])) != 0;
	if (layer[0] == 4 && obj && obj->semi && under && (control & 0x20u)) {
		out = mColorMix5Bit(clamp16((l->bldalpha >> 8) & 0x1F), col[1], clamp16(l->bldalpha & 0x1F), out) & 0xFFFFFFu;
	} else if (effect && (control & 0x20u) && (l->bldcnt & (1u << layer[0]))) {
		if (effect == 1) {
			if (under) {
				out = mColorMix5Bit(clamp16((l->bldalpha >> 8) & 0x1F), col[1], clamp16(l->bldalpha & 0x1F), out) &
				      0xFFFFFFu;
			}
		} else {
			int y = clamp16(l->bldy & 0x1F);
			out = effect == 2 ? brighten(out, y) : darken(out, y);
		}
	}
	return out;
}

static void draw_margin_run(const struct OwMap* m, const uint8_t* vram, const color_t colors[512],
                            const struct OwSprites* sprites, const struct OwLine* l, int y, int wx0, int wy0,
                            int hofsRef, int vofsRef, int x0, int n, int edgeX, color_t* to) {
	if (l->dispcnt & 0x80u) {
		for (int i = 0; i < n; i++) {
			to[i] = 0xFFFFFFu;
		}
		return;
	}
	int winY = y < 0 ? 0 : y >= LINES ? LINES - 1 : y;
	bool perPixelWin = edgeX < 0 && (l->dispcnt & 0xE000u) != 0;
	uint8_t fixedControl = perPixelWin ? 0x3Fu : window_control(l, edgeX < 0 ? 0 : edgeX, winY);
	struct OwObjPx objs[OVERWORLD_TOP_W];
	bool hasObj = sprite_run(vram, sprites, y, x0, n, objs);

	int dh[3], dv[3];
	bool sameScroll = true;
	for (int b = 0; b < 3; b++) {
		dh[b] = signed8((int) l->bghofs[b + 1] - hofsRef);
		dv[b] = signed8((int) l->bgvofs[b + 1] - vofsRef);
		if (b > 0 && (dh[b] != dh[0] || dv[b] != dv[0])) {
			sameScroll = false;
		}
	}

	int bgMosH = (l->mosaic & 0xFu) + 1;
	int bgMosV = ((l->mosaic >> 4) & 0xFu) + 1;
	bool hasMosaic = (bgMosH > 1 || bgMosV > 1) &&
	                 ((l->bgcnt[1] | l->bgcnt[2] | l->bgcnt[3]) & 0x0040u) != 0;

	for (int i = 0; i < n; i++) {
		int sx = x0 + i;
		uint8_t control = fixedControl;
		if (perPixelWin) {
			int winX = sx < 0 ? 0 : sx >= GBA_VIDEO_HORIZONTAL_PIXELS ? GBA_VIDEO_HORIZONTAL_PIXELS - 1 : sx;
			control = window_control(l, winX, winY);
		}
		int bgIdx[3];
		if (sameScroll && !hasMosaic) {
			int wx = wx0 + sx + dh[0];
			int wy = wy0 + y + dv[0];
			uint16_t entries[3];
			metatile_bg_entries(m, wx, wy, entries);
			for (int b = 0; b < 3; b++) {
				bgIdx[b] = entries[b] ? bg_tile_pixel(vram, entries[b], wx, wy) : 0;
			}
		} else {
			for (int b = 0; b < 3; b++) {
				bool mos = hasMosaic && (l->bgcnt[b + 1] & 0x0040u) != 0;
				int sxB = mos && bgMosH > 1 ? (sx - pos_mod(sx, bgMosH)) : sx;
				int yB = mos && bgMosV > 1 ? (y - pos_mod(y, bgMosV)) : y;
				int wx = wx0 + sxB + dh[b];
				int wy = wy0 + yB + dv[b];
				uint16_t entries[3];
				metatile_bg_entries(m, wx, wy, entries);
				bgIdx[b] = entries[b] ? bg_tile_pixel(vram, entries[b], wx, wy) : 0;
			}
		}
		to[i] = compose_pixel(colors, l, control, bgIdx, hasObj ? &objs[i] : NULL);
	}
}

static bool bg0_opaque_at(const uint8_t* vram, const struct OwLine* l, int sx, int y) {
	if ((l->dispcnt & 0x80u) || !(l->dispcnt & 0x0100u)) {
		return false;
	}
	uint16_t cnt = l->bgcnt[0];
	unsigned charBase = ((cnt >> 2) & 3u) * 0x4000u;
	unsigned mapBase = ((cnt >> 8) & 0x1Fu) * 0x800u;
	bool full = (cnt & 0x0080u) != 0;
	unsigned screenSize = (cnt >> 14) & 3u;
	int bx = (sx + (int) (l->bghofs[0] & 0x1FFu)) & ((screenSize & 1u) ? 511 : 255);
	int by = (y + (int) (l->bgvofs[0] & 0x1FFu)) & ((screenSize & 2u) ? 511 : 255);
	int tx = bx >> 3;
	int ty = by >> 3;
	unsigned sb = 0;
	if (tx >= 32) {
		sb += 1u;
		tx -= 32;
	}
	if (ty >= 32) {
		sb += (screenSize == 3u) ? 2u : 1u;
		ty -= 32;
	}
	unsigned mapOff = mapBase + sb * 0x800u + (unsigned) (ty * 32 + tx) * 2u;
	if (mapOff + 2u > VRAM_SIZE) {
		return false;
	}
	uint16_t entry = (uint16_t) (vram[mapOff] | ((uint16_t) vram[mapOff + 1] << 8));
	unsigned tile = entry & 0x03FFu;
	int px = (entry & 0x0400u) ? (7 - (bx & 7)) : (bx & 7);
	int py = (entry & 0x0800u) ? (7 - (by & 7)) : (by & 7);
	if (full) {
		unsigned off = charBase + tile * 64u + (unsigned) (py * 8 + px);
		return off < VRAM_SIZE && vram[off] != 0;
	}
	unsigned off = charBase + tile * 32u + (unsigned) (py * 4 + (px >> 1));
	if (off >= VRAM_SIZE) {
		return false;
	}
	uint8_t byte = vram[off];
	return ((px & 1) ? (byte >> 4) : (byte & 0x0Fu)) != 0;
}

void overworld_top_compose(const color_t* frame, unsigned stride, color_t* out, unsigned outH) {
	if (outH < LINES) {
		outH = LINES;
	}
	if (outH > OVERWORLD_TOP_H) {
		outH = OVERWORLD_TOP_H;
	}
	int topBar = (int) (outH - LINES) / 2;
	int botBar = (int) outH - LINES - topBar;

	struct OwState* s = &g_ow;
	struct OwMap map;
	bool hasMap = resolve_map(s->gba, &s->cfg, &map);

	static color_t colors[512];
	const uint16_t* pal = s->gba->video.palette;
	for (int i = 0; i < 512; i++) {
		colors[i] = mColorFrom555(pal[i]) & 0xFFFFFFu;
	}

	const uint8_t* vram = (const uint8_t*) s->gba->video.vram;
	const struct OwLine* lines = s->lines;

	/* Pick a non-forced-blank reference scanline for world origin matching. */
	int refY = -1;
	for (int y = 0; y < LINES; y++) {
		if (!(lines[y].dispcnt & 0x80u)) {
			refY = y;
			break;
		}
	}

	int wx0 = 0;
	int wy0 = 0;
	int hofsRef = 0;
	int vofsRef = 0;
	static struct OwSprites liveSprites;
	static struct OwSprites drawSprites;
	drawSprites.count = 0;
	if (hasMap && refY >= 0) {
		bool sameMap = s->prevOriginValid && s->prevMapAddr == map.mapAddr && s->prevLayoutAddr == map.layoutAddr;
		hofsRef = lines[refY].bghofs[2] & 0xFF;
		vofsRef = lines[refY].bgvofs[2] & 0xFF;
		find_world_origin(s, &map, &lines[refY], sameMap, &wx0, &wy0);
		sprites_collect(s->gba, &s->cfg, lines[refY].dispcnt, topBar, botBar, &liveSprites);
		if (sameMap && s->prevSpritesValid) {
			drawSprites = s->prevSprites;
		} else {
			drawSprites = liveSprites;
		}
		s->prevSprites = liveSprites;
		s->prevSpritesValid = true;
	} else {
		s->prevOriginValid = false;
		s->prevSpritesValid = false;
	}

	const int rightW = OVERWORLD_TOP_W - OVERWORLD_TOP_LEFT - GBA_VIDEO_HORIZONTAL_PIXELS;
	for (int y = 0; y < LINES; y++) {
		color_t* row = out + (size_t) (topBar + y) * OVERWORLD_TOP_W;
		const color_t* srcRow = frame + (size_t) y * stride;
		memcpy(row + OVERWORLD_TOP_LEFT, srcRow, GBA_VIDEO_HORIZONTAL_PIXELS * sizeof(color_t));
		if (!hasMap || refY < 0) {
			color_t fill = (lines[y].dispcnt & 0x80u) ? 0xFFFFFFu : 0u;
			for (int x = 0; x < OVERWORLD_TOP_LEFT; x++) {
				row[x] = fill;
			}
			for (int x = 0; x < rightW; x++) {
				row[OVERWORLD_TOP_LEFT + GBA_VIDEO_HORIZONTAL_PIXELS + x] = fill;
			}
			continue;
		}
		if (bg0_opaque_at(vram, &lines[y], 0, y) &&
		    bg0_opaque_at(vram, &lines[y], GBA_VIDEO_HORIZONTAL_PIXELS - 1, y)) {
			color_t left = srcRow[0];
			color_t right = srcRow[GBA_VIDEO_HORIZONTAL_PIXELS - 1];
			for (int x = 0; x < OVERWORLD_TOP_LEFT; x++) {
				row[x] = left;
			}
			for (int x = 0; x < rightW; x++) {
				row[OVERWORLD_TOP_LEFT + GBA_VIDEO_HORIZONTAL_PIXELS + x] = right;
			}
			continue;
		}
		draw_margin_run(&map, vram, colors, &drawSprites, &lines[y], y, wx0, wy0, hofsRef, vofsRef,
		                -OVERWORLD_TOP_LEFT, OVERWORLD_TOP_LEFT, 0, row);
		draw_margin_run(&map, vram, colors, &drawSprites, &lines[y], y, wx0, wy0, hofsRef, vofsRef,
		                GBA_VIDEO_HORIZONTAL_PIXELS, rightW, GBA_VIDEO_HORIZONTAL_PIXELS - 1,
		                row + OVERWORLD_TOP_LEFT + GBA_VIDEO_HORIZONTAL_PIXELS);
	}

	if (topBar > 0) {
		bool fullBg0Top = hasMap && refY >= 0 && bg0_opaque_at(vram, &lines[0], 0, 0) &&
		                  bg0_opaque_at(vram, &lines[0], GBA_VIDEO_HORIZONTAL_PIXELS - 1, 0);
		for (int y = -topBar; y < 0; y++) {
			color_t* row = out + (size_t) (topBar + y) * OVERWORLD_TOP_W;
			if (!hasMap || refY < 0) {
				color_t fill = (lines[0].dispcnt & 0x80u) ? 0xFFFFFFu : 0u;
				for (int x = 0; x < OVERWORLD_TOP_W; x++) {
					row[x] = fill;
				}
			} else if (fullBg0Top) {
				memcpy(row, out + (size_t) topBar * OVERWORLD_TOP_W, OVERWORLD_TOP_W * sizeof(color_t));
			} else {
				draw_margin_run(&map, vram, colors, &drawSprites, &lines[0], y, wx0, wy0, hofsRef, vofsRef,
				                -OVERWORLD_TOP_LEFT, OVERWORLD_TOP_W, -1, row);
			}
		}
	}

	if (botBar > 0) {
		const struct OwLine* last = &lines[LINES - 1];
		bool fullBg0Bot = hasMap && refY >= 0 && bg0_opaque_at(vram, last, 0, LINES - 1) &&
		                  bg0_opaque_at(vram, last, GBA_VIDEO_HORIZONTAL_PIXELS - 1, LINES - 1);
		for (int y = LINES; y < LINES + botBar; y++) {
			color_t* row = out + (size_t) (topBar + y) * OVERWORLD_TOP_W;
			if (!hasMap || refY < 0) {
				color_t fill = (last->dispcnt & 0x80u) ? 0xFFFFFFu : 0u;
				for (int x = 0; x < OVERWORLD_TOP_W; x++) {
					row[x] = fill;
				}
			} else if (fullBg0Bot) {
				memcpy(row, out + (size_t) (topBar + LINES - 1) * OVERWORLD_TOP_W, OVERWORLD_TOP_W * sizeof(color_t));
			} else {
				draw_margin_run(&map, vram, colors, &drawSprites, last, y, wx0, wy0, hofsRef, vofsRef,
				                -OVERWORLD_TOP_LEFT, OVERWORLD_TOP_W, -1, row);
			}
		}
	}
}
