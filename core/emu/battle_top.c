// The Gen III battle on the top screen, widened with the battle background (see battle_top.h).
//
// The background layer (BG3) of every Gen III battle has the same map: 64x32 tiles, the terrain in tile rows 0-13 (the
// visible 240x112), every tile row one ground tile repeated except where the platforms sit (the foe's in tile rows 2-10,
// columns 12-31; the player's top half in tile rows 11-13, columns 0-17), tile rows 14-29 empty. So beside the frame
// the map simply goes on; above it the sky's stripes repeat upward every [period] rows (row -k is row -k mod period,
// the same as the map's own sky rows); below it the ground's stripes repeat downward from the bottom rows, from each
// row's plain ground tile (texture kept, platforms left out). The player's platform is replaced by the foe's, whole:
// inside the frame only where the frame shows the plain background (so sprites, health boxes and animations stay as
// the game drew them), below the frame wholly.
//
// Every pixel is drawn with the registers of the frame's line it continues (scroll, windows, blending, brightness),
// noted per line while the frame was drawn, so the margins follow the intro's slide, the windows and the fades.
//
// During the intro, BG1's grass wipe is drawn all round the frame (its map is the grass all the way round). Below the
// frame the game's text box hides it while the game parks it there for the rest of the slide, so there it keeps
// sinking at its last speed until it is out of the picture. At other times BG1 and BG2 hold text windows (the level-up
// box) or a move animation's background (only drawn for the visible 240 columns, garbage beyond), which stay inside
// the frame.
//
// Sprites of priority 2 and 3 (the trainers and the Pokemon, the thrown ball) go on beside and above the frame, so a
// trainer sliding out or a Pokemon sliding in carries on past its edge. Not the health boxes, the party balls and the
// ball's sparks (priority 0 and 1), and not below the frame's middle, where the text box hides them in the game (the
// player's Pokemon stays cut at row 111). BG0 never goes beyond the frame.

#include <math.h>
#include <string.h>

#include <mgba/core/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>
#include <mgba/internal/gba/renderers/video-software.h>
#include <mgba/internal/gba/video.h>

#include "battle_top.h"

#define LINES 160
#define MAP_W 512 /* the map in pixels */
#define MAP_H 256
#define MAP_BASE 0xD000u
#define TILE_BASE 0x8000u
#define GROUND_COLUMN 63 /* a tile column with no platform in any row */

/* The platforms' tile areas, in map pixels. */
#define FOE_X0 96
#define FOE_X1 256
#define FOE_Y0 16
#define FOE_Y1 88
#define PLAYER_X1 144
#define PLAYER_Y0 88

/* A line's registers as the line was drawn. */
struct Line {
    uint16_t dispcnt;
    uint16_t bg0cnt, bg0hofs, bg0vofs;
    uint16_t bg3cnt;
    uint16_t hofs;
    uint16_t vofs;
    uint16_t win0h, win1h, win0v, win1v;
    uint16_t winin, winout;
    uint16_t bldcnt, bldalpha, bldy;
    uint16_t artcnt[2], arthofs[2], artvofs[2]; /* BG1, BG2 */
};

/* In-battle Yes/No popup (B_WIN_YESNO) bounds on BG0 tilemap: FR/LG uses cols 23..29, Emerald cols 24..29,
 * both in tile rows 8..13 (scanlines 64..111) with BG0 scrolled to (0, 0). */
#define YESNO_TY_MIN 8
#define YESNO_TX_MIN 21
#define YESNO_TX_MAX 29
#define YESNO_Y_MIN (YESNO_TY_MIN * 8)

struct Follow {
    struct GBA* gba;
    struct GBAVideoRenderer* renderer;
    void (*next)(struct GBAVideoRenderer* renderer, int y);
    struct Line lines[LINES];
    uint32_t frames; /* lines noted since attach, by frame (0 = nothing yet) */
    bool maskYesNo;  /* enabled while a widened Gen III battle split is active */
    bool frameMaskBg0;
    bool lineMasked[LINES];
};

static struct Follow g_follow;

/* True when BG0's top 14 tile rows (0..111) have non-zero tiles solely inside the Yes/No box corner, so masking BG0
 * hides B_WIN_YESNO (both while open and while left on BG0 during post-selection fades/animations) without hiding
 * full-width top BG0 windows such as Emerald Battle Arena judging or Link VS banners. */
static bool bg0_has_only_yesno(const struct GBA* gba, const struct Line* l) {
    if ((l->dispcnt & 7) != 0 || !(l->dispcnt & 0x100) || l->bg3cnt != BATTLE_TOP_BG3CNT) return false;
    if ((l->bg0hofs & 0x1FF) != 0 || (l->bg0vofs & 0x1FF) != 0) return false;
    uint32_t mapBase = (uint32_t) ((l->bg0cnt >> 8) & 31) * 0x800u;
    if (mapBase + (uint32_t) (BATTLE_TOP_SCENE_H / 8) * 64u > 0x10000u) return false;
    const uint8_t* vram = (const uint8_t*) gba->video.vram;
    bool any = false;
    for (int ty = 0; ty < BATTLE_TOP_SCENE_H / 8; ty++) {
        uint32_t row = mapBase + (uint32_t) (ty * 32) * 2u;
        for (int tx = 0; tx < 30; tx++) {
            uint16_t entry = (uint16_t) (vram[row + (uint32_t) tx * 2u] | (vram[row + (uint32_t) tx * 2u + 1u] << 8));
            if ((entry & 0x3FFu) == 0) continue;
            if (ty < YESNO_TY_MIN || tx < YESNO_TX_MIN || tx > YESNO_TX_MAX) return false;
            any = true;
        }
    }
    return any;
}

static void follow_scanline(struct GBAVideoRenderer* renderer, int y) {
    struct Follow* f = &g_follow;
    bool mask = false;
    if (y >= 0 && y < LINES) {
        const uint16_t* io = f->gba->memory.io;
        struct Line* l = &f->lines[y];
        l->dispcnt = io[REG_DISPCNT >> 1];
        l->bg0cnt = io[REG_BG0CNT >> 1];
        l->bg0hofs = io[REG_BG0HOFS >> 1];
        l->bg0vofs = io[REG_BG0VOFS >> 1];
        l->bg3cnt = io[REG_BG3CNT >> 1];
        l->hofs = io[REG_BG3HOFS >> 1];
        l->vofs = io[REG_BG3VOFS >> 1];
        l->win0h = io[REG_WIN0H >> 1];
        l->win1h = io[REG_WIN1H >> 1];
        l->win0v = io[REG_WIN0V >> 1];
        l->win1v = io[REG_WIN1V >> 1];
        l->winin = io[REG_WININ >> 1];
        l->winout = io[REG_WINOUT >> 1];
        l->bldcnt = io[REG_BLDCNT >> 1];
        l->bldalpha = io[REG_BLDALPHA >> 1];
        l->bldy = io[REG_BLDY >> 1];
        for (int b = 0; b < 2; b++) {
            l->artcnt[b] = io[(REG_BG1CNT >> 1) + b];
            l->arthofs[b] = io[(REG_BG1HOFS >> 1) + b * 2];
            l->artvofs[b] = io[(REG_BG1VOFS >> 1) + b * 2];
        }
        if (y == YESNO_Y_MIN) {
            f->frameMaskBg0 = f->maskYesNo && bg0_has_only_yesno(f->gba, l);
        }
        if (y >= YESNO_Y_MIN && y < BATTLE_TOP_SCENE_H) {
            mask = f->frameMaskBg0 && (l->dispcnt & 7) == 0 && l->bg3cnt == BATTLE_TOP_BG3CNT;
        }
        if (mask != f->lineMasked[y]) {
            struct GBAVideoSoftwareRenderer* sw = (struct GBAVideoSoftwareRenderer*) renderer;
            sw->scanlineDirty[y >> 5] |= 1U << (y & 0x1F);
            f->lineMasked[y] = mask;
        }
        if (y == LINES - 1) f->frames++;
    }
    bool saved = renderer->disableBG[0];
    if (mask) renderer->disableBG[0] = true;
    f->next(renderer, y);
    renderer->disableBG[0] = saved;
}

void battle_top_attach(struct mCore* core) {
    battle_top_detach();
    if (!core || core->platform(core) != mPLATFORM_GBA) return;
    struct GBA* gba = core->board;
    struct GBAVideoRenderer* r = gba->video.renderer;
    if (!r || !r->drawScanline) return;
    memset(&g_follow, 0, sizeof(g_follow));
    g_follow.gba = gba;
    g_follow.renderer = r;
    g_follow.next = r->drawScanline;
    r->drawScanline = follow_scanline;
}

void battle_top_detach(void) {
    struct Follow* f = &g_follow;
    /* only while nothing wraps it (the layer probe is switched off first) */
    if (f->renderer && f->renderer->drawScanline == follow_scanline) f->renderer->drawScanline = f->next;
    memset(f, 0, sizeof(*f));
}

bool battle_top_ready(void) {
    const struct Follow* f = &g_follow;
    if (!f->gba || f->frames == 0) return false;
    for (int y = 0; y < BATTLE_TOP_SCENE_H; y++) {
        const struct Line* l = &f->lines[y];
        if ((l->dispcnt & 7) != 0 || l->bg3cnt != BATTLE_TOP_BG3CNT) return false;
    }
    return true;
}


/* ---- the background, pixel by pixel ---------------------------------------------- */

struct Draw {
    const uint8_t* vram;     /* BG3's tiles and map: the battle's terrain as it was loaded (see struct Terrain) */
    const uint8_t* live;     /* the VRAM as it is now */
    const uint16_t* palette; /* the game's, BGR555 */
    color_t colors[512];     /* the background palettes, then the sprites', converted */
    struct BattleTopLook look;
};

/* Colour index (palette * 16 + index, 0 = transparent) of the map pixel (mx, my) drawn with map entry [entry]. */
static inline int tile_pixel(const uint8_t* vram, uint16_t entry, int mx, int my) {
    int fx = mx & 7;
    int fy = my & 7;
    if (entry & 0x400) fx = 7 - fx;
    if (entry & 0x800) fy = 7 - fy;
    uint8_t pair = vram[TILE_BASE + (uint32_t) (entry & 0x3FF) * 32u + (uint32_t) (fy * 4 + (fx >> 1))];
    int index = (fx & 1) ? pair >> 4 : pair & 15;
    return index ? ((entry >> 12) << 4) | index : 0;
}

static inline uint16_t map_entry(const uint8_t* vram, int tx, int ty) {
    uint32_t at = MAP_BASE + (uint32_t) (tx >> 5) * 0x800u + (uint32_t) ((ty & 31) * 32 + (tx & 31)) * 2u;
    return (uint16_t) (vram[at] | vram[at + 1] << 8);
}

/* The map's pixel; mx 0..511, my 0..255. */
static inline int map_pixel(const struct Draw* d, int mx, int my) {
    return tile_pixel(d->vram, map_entry(d->vram, mx >> 3, my >> 3), mx, my);
}

/* The plain ground of map row [my] at [mx] (the row's tile where no platform is). */
static inline int ground_pixel(const struct Draw* d, int mx, int my) {
    return tile_pixel(d->vram, map_entry(d->vram, GROUND_COLUMN, my >> 3), mx, my);
}

static inline uint16_t raw_color(const struct Draw* d, int index) {
    return d->palette[index] & 0x7FFF;
}

/* Part of a platform: the map's colour differs from the plain ground's (texture and stripes are the same tile). */
static inline bool platform(const struct Draw* d, int mx, int my) {
    return raw_color(d, map_pixel(d, mx, my)) != raw_color(d, ground_pixel(d, mx, my));
}

/*
 * The widened background at map column [mx] (0..511) and row [r]: rows 0-111 are the map's, r < 0 the sky above it,
 * r >= 112 the ground below it. The player's platform is the foe's, whole.
 */
static int widened_pixel(const struct Draw* d, int mx, int r) {
    int period = d->look.period;
    int sx = mx + d->look.dx;
    int sy = r + d->look.dy;
    if (sx >= FOE_X0 && sx < FOE_X1 && sy >= FOE_Y0 && sy < FOE_Y1 && platform(d, sx, sy)) return map_pixel(d, sx, sy);
    if (r < 0) return map_pixel(d, mx, ((r % period) + period) % period);
    if (r >= BATTLE_TOP_SCENE_H) return ground_pixel(d, mx, BATTLE_TOP_SCENE_H - period + (r - BATTLE_TOP_SCENE_H) % period);
    if (r >= PLAYER_Y0 && mx < PLAYER_X1 && platform(d, mx, r)) return ground_pixel(d, mx, r);
    return map_pixel(d, mx, r);
}

/* ---- the terrain, kept for the whole battle ---------------------------------------------- */

/*
 * Some move animations (Psychic, ...) load their own background over BG3's tiles, map and palettes while they cover
 * it, and the game loads the terrain again after. So BG3 is drawn from a copy of the terrain taken when the battle's
 * picture starts (battle_top_restart), as soon as the map has the terrain's shape (tile rows 0-13 one ground tile
 * each, except in the platforms' places); and while the map is not the terrain's, the margins are black, as the
 * picture was before (an animation that covers the whole scene usually darkens it first, so the margins fade out with
 * it and back in after).
 */
struct Terrain {
    bool valid;
    uint8_t vram[0x10000]; /* the backgrounds' VRAM, BG3's part (from TILE_BASE) filled in */
};

static struct Terrain g_terrain;

static bool terrain_shaped(const uint8_t* vram) {
    bool platforms = false;
    for (int ty = 0; ty < BATTLE_TOP_SCENE_H / 8; ty++) {
        uint16_t ground = map_entry(vram, GROUND_COLUMN, ty);
        for (int tx = 0; tx < MAP_W / 8; tx++) {
            int x = tx * 8;
            int y = ty * 8;
            bool foe = x >= FOE_X0 && x < FOE_X1 && y >= FOE_Y0 && y < FOE_Y1;
            bool player = x < PLAYER_X1 && y >= PLAYER_Y0;
            bool plain = map_entry(vram, tx, ty) == ground;
            if (!foe && !player && !plain) return false;
            if (foe && !plain) platforms = true;
        }
    }
    return platforms; /* not a map still empty */
}

/* The terrain shows now (taking the copy first if there is none yet). */
static bool terrain_update(const uint8_t* live) {
    struct Terrain* t = &g_terrain;
    if (!t->valid) {
        if (!terrain_shaped(live)) return false;
        memcpy(t->vram + TILE_BASE, live + TILE_BASE, sizeof(t->vram) - TILE_BASE);
        t->valid = true;
    }
    return memcmp(t->vram + MAP_BASE, live + MAP_BASE, 0x1000) == 0;
}

void battle_top_restart(void) {
    g_terrain.valid = false;
    g_follow.frameMaskBg0 = false;
}

void battle_top_set_mask_yesno(bool on) {
    g_follow.maskYesNo = on;
    if (!on) g_follow.frameMaskBg0 = false;
}

/* ---- the platforms' area, kept between frames ----------------------------------------- */

/* Rows of the widened background that can be drawn: the sky's above the frame to the ground's below it. */
#define WIDE_ROWS (BATTLE_TOP_H - BATTLE_TOP_SKY)

/* The widened background where it is not simply map, sky or ground (where the platforms are moved), worked out again
 * only when what it is made of changes: the map's terrain rows, their tiles, the palettes or the look. */
struct Area {
    bool valid;
    struct BattleTopLook look;
    int row0, row1; /* map rows [row0, row1), columns [0, cols) */
    int cols;
    int16_t index[WIDE_ROWS][FOE_X1];
    uint8_t map[2][BATTLE_TOP_SCENE_H / 8 * 64]; /* the terrain rows of both map blocks */
    uint16_t palette[256];
    unsigned tile0, tile1; /* the tiles they use, [tile0, tile1) */
    uint8_t tiles[1024 * 32];
};

static struct Area g_area;

static inline int imin(int a, int b) {
    return a < b ? a : b;
}

static inline int imax(int a, int b) {
    return a > b ? a : b;
}

/* The area's inputs as they are now, kept; true when they differ from the kept ones. */
static bool area_changed(const struct Draw* d) {
    struct Area* a = &g_area;
    bool changed = !a->valid || memcmp(&a->look, &d->look, sizeof(d->look)) != 0;
    size_t mapBytes = sizeof(a->map[0]);
    for (int b = 0; b < 2; b++) {
        const uint8_t* map = d->vram + MAP_BASE + (uint32_t) b * 0x800u;
        if (changed || memcmp(a->map[b], map, mapBytes) != 0) {
            memcpy(a->map[b], map, mapBytes);
            changed = true;
        }
    }
    if (changed || memcmp(a->palette, d->palette, sizeof(a->palette)) != 0) {
        memcpy(a->palette, d->palette, sizeof(a->palette));
        changed = true;
    }
    unsigned tile0 = 1024;
    unsigned tile1 = 0;
    for (int b = 0; b < 2; b++) {
        for (size_t i = 0; i < mapBytes; i += 2) {
            unsigned tile = (a->map[b][i] | a->map[b][i + 1] << 8) & 0x3FF;
            if (tile < tile0) tile0 = tile;
            if (tile + 1 > tile1) tile1 = tile + 1;
        }
    }
    size_t tileBytes = (size_t) (tile1 - tile0) * 32u;
    const uint8_t* tiles = d->vram + TILE_BASE + tile0 * 32u;
    if (changed || tile0 != a->tile0 || tile1 != a->tile1 || memcmp(a->tiles, tiles, tileBytes) != 0) {
        memcpy(a->tiles, tiles, tileBytes);
        a->tile0 = tile0;
        a->tile1 = tile1;
        changed = true;
    }
    return changed;
}

static void area_update(const struct Draw* d) {
    struct Area* a = &g_area;
    if (!area_changed(d)) return;
    a->look = d->look;
    /* where a pixel can come from the foe's platform, and where the player's is cleared */
    a->row0 = imax(0, imin(FOE_Y0 - d->look.dy, PLAYER_Y0));
    a->row1 = imin(WIDE_ROWS, imax(FOE_Y1 - d->look.dy, BATTLE_TOP_SCENE_H));
    a->cols = imax(0, imin(FOE_X1, imax(FOE_X1 - d->look.dx, PLAYER_X1)));
    for (int r = a->row0; r < a->row1; r++) {
        for (int mx = 0; mx < a->cols; mx++) a->index[r][mx] = (int16_t) widened_pixel(d, mx, r);
    }
    a->valid = true;
}

/* widened_pixel, from the area where it is kept. */
static inline int widened(const struct Draw* d, int mx, int r) {
    const struct Area* a = &g_area;
    if (r >= a->row0 && r < a->row1 && mx < a->cols) return a->index[r][mx];
    return map_pixel(d, mx, r);
}

/* Colour indices of map row [my] from map column [mx] on, [n] of them (wrapping), the entries from tile column
 * [column] (-1: each column's own), a tile at a time. */
static void map_run(const struct Draw* d, int my, int mx, int n, int column, int16_t* out) {
    while (n > 0) {
        uint16_t entry = map_entry(d->vram, column < 0 ? mx >> 3 : column, my >> 3);
        int fy = (entry & 0x800) ? 7 - (my & 7) : my & 7;
        const uint8_t* pairs = d->vram + TILE_BASE + (uint32_t) (entry & 0x3FF) * 32u + (uint32_t) fy * 4u;
        int bank = (entry >> 12) << 4;
        bool flip = (entry & 0x400) != 0;
        for (int fx = mx & 7; fx < 8 && n > 0; fx++, n--) {
            int sx = flip ? 7 - fx : fx;
            int index = (sx & 1) ? pairs[sx >> 1] >> 4 : pairs[sx >> 1] & 15;
            *out++ = (int16_t) (index ? bank | index : 0);
        }
        mx = ((mx | 7) + 1) & (MAP_W - 1);
    }
}

/* widened_pixel for [n] map columns from [mx] on (wrapping) of row [r]. */
static void widened_run(const struct Draw* d, int r, int mx, int n, int16_t* out) {
    int period = d->look.period;
    if (r < 0) {
        map_run(d, ((r % period) + period) % period, mx, n, -1, out);
    } else if (r >= BATTLE_TOP_SCENE_H) {
        map_run(d, BATTLE_TOP_SCENE_H - period + (r - BATTLE_TOP_SCENE_H) % period, mx, n, GROUND_COLUMN, out);
    } else {
        map_run(d, r, mx, n, -1, out);
    }
    const struct Area* a = &g_area;
    if (r < a->row0 || r >= a->row1) return;
    for (int i = 0; i < n; i++) {
        int at = (mx + i) & (MAP_W - 1);
        if (at < a->cols) out[i] = a->index[r][at];
    }
}

/* The map row a screen row [y] shows at vertical scroll [vofs]: 0..111 the terrain, 112..191 the ground below, and
 * 192..255 the sky above (negative, down to -64 for 192px tall top targets plus scroll). */
static inline int map_row(int y, uint16_t vofs) {
    int r = (y + (int) vofs) & (MAP_H - 1);
    return r >= MAP_H - 64 ? r - MAP_H : r;
}

/* ---- windows and colour effects, as the GBA applies them to BG3 and the backdrop ---- */

static inline bool inside(uint16_t range, int at, int limit) {
    int from = range >> 8;
    int to = range & 0xFF;
    if (to > limit) to = limit;
    return from <= to ? at >= from && at < to : at >= from || at < to;
}

/* Rows below the frame (the bottom margin): the intro's reveal opens a window from the middle, top and bottom edges at
 * the same speed; below the frame its bottom edge goes on at the top edge's speed so that it reaches the picture's last
 * row as the top edge reaches row 0 and both bars are gone on the same frame. Above the frame, row 0's. */
static inline bool inside_rows(uint16_t range, int y, int pictureRows) {
    if (y < BATTLE_TOP_SCENE_H) return inside(range, y < 0 ? 0 : y, GBA_VIDEO_VERTICAL_PIXELS);
    if (!inside(range, BATTLE_TOP_SCENE_H - 1, GBA_VIDEO_VERTICAL_PIXELS)) return false;
    int from = range >> 8;
    if (from > (range & 0xFF)) return true; /* wrapping round: as the frame's bottom line */
    return y < pictureRows - from;
}

/* The window control (bit 3 BG3 shown, bit 5 effects on) at screen (x, y) of line [l] (y any row of the picture, see
 * inside_rows). The sprite window is taken as outside (no sprites beside the frame). */
static inline uint8_t window_control(const struct Line* l, int x, int y, int pictureRows) {
    if (!(l->dispcnt & 0xE000)) return 0x3F;
    if ((l->dispcnt & 0x2000) && inside(l->win0h, x, GBA_VIDEO_HORIZONTAL_PIXELS) && inside_rows(l->win0v, y, pictureRows)) {
        return (uint8_t) (l->winin & 0x3F);
    }
    if ((l->dispcnt & 0x4000) && inside(l->win1h, x, GBA_VIDEO_HORIZONTAL_PIXELS) && inside_rows(l->win1v, y, pictureRows)) {
        return (uint8_t) ((l->winin >> 8) & 0x3F);
    }
    return (uint8_t) (l->winout & 0x3F);
}

/* The first column after [x] where a window's edge may change the control (the frame's width if none). */
static inline int window_edge(const struct Line* l, int x) {
    int edge = GBA_VIDEO_HORIZONTAL_PIXELS;
    if (!(l->dispcnt & 0xE000)) return edge;
    uint16_t ranges[2] = { l->win0h, l->win1h };
    for (int w = 0; w < 2; w++) {
        int from = ranges[w] >> 8;
        int to = ranges[w] & 0xFF;
        if (from > x && from < edge) edge = from;
        if (to > x && to < edge) edge = to;
    }
    return edge;
}

/* mGBA's software renderer's brightness steps (video-software.c), so the margins match the frame to the bit. */
static inline color_t brighten(color_t color, int y) {
    color_t c = 0;
    color_t a = color & 0xFF;
    c |= (a + ((0xFF - a) * y) / 16) & 0xFF;
    a = color & 0xFF00;
    c |= (a + ((0xFF00 - a) * y) / 16) & 0xFF00;
    a = color & 0xFF0000;
    c |= (a + ((0xFF0000 - a) * y) / 16) & 0xFF0000;
    return c;
}

static inline color_t darken(color_t color, int y) {
    color_t c = 0;
    color_t a = color & 0xFF;
    c |= (a - (a * y) / 16) & 0xFF;
    a = color & 0xFF00;
    c |= (a - (a * y) / 16) & 0xFF00;
    a = color & 0xFF0000;
    c |= (a - (a * y) / 16) & 0xFF0000;
    return c;
}

static inline int clamp16(int v) {
    return v > 16 ? 16 : v;
}

/* What the GBA shows for background colour index [index] (0 = transparent: the backdrop) on line [l] under window
 * control [control]. */
static color_t shade(const struct Draw* d, const struct Line* l, uint8_t control, int index) {
    if (l->dispcnt & 0x80) return 0xFFFFFF; /* forced blank */
    bool bg = index && (l->dispcnt & 0x800) && (control & 0x08);
    color_t color = d->colors[bg ? index : 0];
    int effect = (l->bldcnt >> 6) & 3;
    if (!effect || !(control & 0x20)) return color;
    if (!(l->bldcnt & (bg ? 0x08 : 0x20))) return color;
    if (effect == 1) {
        /* only the backdrop is under the background out here */
        if (!bg || !(l->bldcnt & 0x2000)) return color;
        return mColorMix5Bit(clamp16(l->bldalpha >> 8 & 0x1F), d->colors[0], clamp16(l->bldalpha & 0x1F), color) & 0xFFFFFF;
    }
    int y = clamp16(l->bldy & 0x1F);
    return effect == 2 ? brighten(color, y) : darken(color, y);
}

/* [shade] for all 256 indices at once, for a few register sets per frame (most frames have one). */
#define SHADES 4

struct Shades {
    uint16_t dispcnt, bldcnt, bldalpha, bldy;
    uint8_t control;
    color_t color[256];
};

struct Palettes {
    struct Shades set[SHADES];
    int count;
    int next;
};

static const color_t* shades(const struct Draw* d, struct Palettes* p, const struct Line* l, uint8_t control) {
    uint16_t dispcnt = l->dispcnt & 0x880; /* what shade() reads of it */
    for (int i = 0; i < p->count; i++) {
        struct Shades* s = &p->set[i];
        if (s->dispcnt == dispcnt && s->bldcnt == l->bldcnt && s->bldalpha == l->bldalpha && s->bldy == l->bldy && s->control == control) {
            return s->color;
        }
    }
    struct Shades* s = &p->set[p->next];
    p->next = (p->next + 1) % SHADES;
    if (p->count < SHADES) p->count++;
    s->dispcnt = dispcnt;
    s->bldcnt = l->bldcnt;
    s->bldalpha = l->bldalpha;
    s->bldy = l->bldy;
    s->control = control;
    for (int i = 0; i < 256; i++) s->color[i] = shade(d, l, control, i);
    return s->color;
}

/* ---- the art layers (BG1, BG2) --------------------------------------------------------- */

struct Art {
    int bg;       /* 1 or 2 */
    int priority;
    uint32_t tiles;
    uint32_t map;
    int w, h;     /* in pixels */
    bool full;    /* 256 colours */
    int hofs, vofs;
};

/* BG1 and BG2 as the battle intro sets them up (both games): BG1 the grass wipe (priority 0, tiles at 0x4000, map at
 * 0xE000, 32x64 tiles), BG2 at character base 1 too. Move animations load BG1 at character base 1 as well, but never
 * with BG2 like this. */
#define INTRO_BG1CNT 0x9C04
#define INTRO_BG2CNT 0x5E05

/* The art layers line [l] shows beside the frame, front first (by priority, then number): BG1 during the intro (BG2
 * is on then but empty), none otherwise. */
static int art_layers(const struct Line* l, struct Art* art) {
    int count = 0;
    if (l->artcnt[0] != INTRO_BG1CNT || l->artcnt[1] != INTRO_BG2CNT) return 0;
    for (int b = 0; b < 1; b++) {
        uint16_t cnt = l->artcnt[b];
        if (!(l->dispcnt & (0x200 << b))) continue;
        struct Art* a = &art[count++];
        a->bg = 1 + b;
        a->priority = cnt & 3;
        a->tiles = ((cnt >> 2) & 3) * 0x4000u;
        a->map = ((cnt >> 8) & 31) * 0x800u;
        a->w = (cnt & 0x4000) ? 512 : 256;
        a->h = (cnt & 0x8000) ? 512 : 256;
        a->full = (cnt & 0x80) != 0;
        a->hofs = l->arthofs[b] & 0x1FF;
        a->vofs = l->artvofs[b] & 0x1FF;
    }
    if (count == 2 && art[1].priority < art[0].priority) {
        struct Art t = art[0];
        art[0] = art[1];
        art[1] = t;
    }
    return count;
}

/* Colour indices (0 = transparent) of art layer [a] on screen row [y], screen columns from [x] on, [n] of them. */
static void art_run(const struct Draw* d, const struct Art* a, int y, int x, int n, int16_t* out) {
    int my = (y + a->vofs) & (a->h - 1);
    int mx = (x + a->hofs) & (a->w - 1);
    int ty = my >> 3;
    while (n > 0) {
        int tx = mx >> 3;
        uint32_t at = a->map + (uint32_t) ((tx >> 5) + (ty >> 5) * (a->w >> 8)) * 0x800u + (uint32_t) ((ty & 31) * 32 + (tx & 31)) * 2u;
        if (at + 1 >= 0x10000u) at = 0; /* a map can only be in the backgrounds' 64 KB */
        uint16_t entry = (uint16_t) (d->live[at] | d->live[at + 1] << 8);
        int fy = (entry & 0x800) ? 7 - (my & 7) : my & 7;
        bool flip = (entry & 0x400) != 0;
        for (int fx = mx & 7; fx < 8 && n > 0; fx++, n--) {
            int sx = flip ? 7 - fx : fx;
            int index;
            if (a->full) {
                uint32_t t = a->tiles + (uint32_t) (entry & 0x3FF) * 64u + (uint32_t) (fy * 8 + sx);
                index = t < 0x10000u ? d->live[t] : 0;
            } else {
                uint32_t t = a->tiles + (uint32_t) (entry & 0x3FF) * 32u + (uint32_t) (fy * 4 + (sx >> 1));
                int pair = t < 0x10000u ? d->live[t] : 0;
                index = (sx & 1) ? pair >> 4 : pair & 15;
                if (index) index |= (entry >> 12) << 4;
            }
            *out++ = (int16_t) index;
        }
        mx = ((mx | 7) + 1) & (a->w - 1);
    }
}

/* ---- the sprites ---------------------------------------------------------------------------- */

#define OBJ_TILES 0x10000u
#define VRAM_SIZE 0x18000u

/* A sprite as it can show beside the frame. */
struct Sprite {
    int x, y, w, h;     /* where it covers the screen (double size included) */
    int sw, sh;         /* its own size */
    bool affine;
    int16_t pa, pb, pc, pd;
    bool hflip, vflip;
    bool full;          /* 256 colours */
    unsigned tile;
    int bank;           /* palette * 16 (16 colours) */
    int priority;
    bool semi;          /* semi-transparent */
};

/* A sprite's pixel on a row: index into Draw.colors (256 up), 0 = none. */
struct ObjPx {
    uint16_t index;
    uint8_t priority;
    uint8_t semi;
};

#define SPRITES 128

struct Sprites {
    struct Sprite s[SPRITES]; /* front last, so the front one is drawn last */
    int count;
    bool linear;              /* 1D tile mapping */
};

static const uint8_t SPRITE_W[3][4] = { { 8, 16, 32, 64 }, { 16, 32, 32, 64 }, { 8, 8, 16, 32 } };
static const uint8_t SPRITE_H[3][4] = { { 8, 16, 32, 64 }, { 8, 8, 16, 32 }, { 16, 32, 32, 64 } };

/* Whether screen (x, y) is beside or above the frame, where sprites are drawn. */
static inline bool sprite_margin(int x, int y) {
    return y < 0 || x < 0 || x >= GBA_VIDEO_HORIZONTAL_PIXELS;
}

/* The sprites that reach the margins this frame, from OAM as it was drawn. */
static void sprites_update(const struct Draw* d, const uint16_t* oam, uint16_t dispcnt, struct Sprites* out, int sky,
                           int outH) {
    out->count = 0;
    out->linear = (dispcnt & 0x40) != 0;
    if (!(dispcnt & 0x1000)) return;
    for (int i = SPRITES - 1; i >= 0; i--) {
        uint16_t a0 = oam[i * 4];
        uint16_t a1 = oam[i * 4 + 1];
        uint16_t a2 = oam[i * 4 + 2];
        bool affine = (a0 & 0x100) != 0;
        if (!affine && (a0 & 0x200)) continue;          /* hidden */
        if (((a0 >> 10) & 3) >= 2) continue;            /* the sprite window, or invalid */
        int shape = a0 >> 14;
        int size = a1 >> 14;
        if (shape == 3) continue;
        int priority = (a2 >> 10) & 3;
        if (priority < 2) continue;                     /* health boxes, party balls, sparks */
        struct Sprite* s = &out->s[out->count];
        s->sw = SPRITE_W[shape][size];
        s->sh = SPRITE_H[shape][size];
        bool twice = affine && (a0 & 0x200);
        s->w = twice ? s->sw * 2 : s->sw;
        s->h = twice ? s->sh * 2 : s->sh;
        s->x = a1 & 0x1FF;
        if (s->x >= 256) s->x -= 512;
        s->y = a0 & 0xFF;
        if (s->y + s->h > 256) s->y -= 256;
        /* only those that reach the picture outside the frame and the bottom margin's middle */
        if (s->x >= BATTLE_TOP_W - BATTLE_TOP_LEFT || s->x + s->w <= -BATTLE_TOP_LEFT) continue;
        if (s->y >= outH - sky || s->y + s->h <= -sky) continue;
        if (s->y >= 0 && s->x >= 0 && s->x + s->w <= GBA_VIDEO_HORIZONTAL_PIXELS) continue;
        s->affine = affine;
        if (affine) {
            int group = (a1 >> 9) & 31;
            s->pa = (int16_t) oam[group * 16 + 3];
            s->pb = (int16_t) oam[group * 16 + 7];
            s->pc = (int16_t) oam[group * 16 + 11];
            s->pd = (int16_t) oam[group * 16 + 15];
            s->hflip = s->vflip = false;
        } else {
            s->hflip = (a1 & 0x1000) != 0;
            s->vflip = (a1 & 0x2000) != 0;
        }
        s->full = (a0 & 0x2000) != 0;
        s->tile = a2 & 0x3FF;
        s->bank = s->full ? 0 : (a2 >> 12) << 4;
        s->priority = priority;
        s->semi = ((a0 >> 10) & 3) == 1;
        out->count++;
    }
    (void) d;
}

/* Colour index (0 = transparent) of sprite [s]'s pixel (tx, ty) of its own art. */
static inline int sprite_texel(const struct Draw* d, const struct Sprites* all, const struct Sprite* s, int tx, int ty) {
    unsigned tilesWide = (unsigned) s->sw >> 3;
    unsigned tile;
    uint32_t at;
    if (s->full) {
        tile = s->tile + (all->linear ? ((unsigned) (ty >> 3) * tilesWide + (unsigned) (tx >> 3)) * 2u
                                      : (unsigned) (ty >> 3) * 32u + (unsigned) (tx >> 3) * 2u);
        at = OBJ_TILES + (tile & 0x3FFu) * 32u + (uint32_t) ((ty & 7) * 8 + (tx & 7));
        return at < VRAM_SIZE ? d->live[at] : 0;
    }
    tile = s->tile + (all->linear ? (unsigned) (ty >> 3) * tilesWide + (unsigned) (tx >> 3)
                                  : (unsigned) (ty >> 3) * 32u + (unsigned) (tx >> 3));
    at = OBJ_TILES + (tile & 0x3FFu) * 32u + (uint32_t) ((ty & 7) * 4 + ((tx & 7) >> 1));
    if (at >= VRAM_SIZE) return 0;
    int index = (tx & 1) ? d->live[at] >> 4 : d->live[at] & 15;
    return index ? s->bank | index : 0;
}

/* The sprites' pixels on screen row [y], screen columns [x0, x0 + n), into [out]; false when there are none. */
static bool sprite_run(const struct Draw* d, const struct Sprites* all, int y, int x0, int n, struct ObjPx* out) {
    bool any = false;
    for (int i = 0; i < all->count; i++) {
        const struct Sprite* s = &all->s[i];
        if (y < s->y || y >= s->y + s->h) continue;
        int from = imax(x0, s->x);
        int to = imin(x0 + n, s->x + s->w);
        if (from >= to) continue;
        if (!any) {
            memset(out, 0, (size_t) n * sizeof(*out));
            any = true;
        }
        int py = y - s->y;
        for (int x = from; x < to; x++) {
            if (!sprite_margin(x, y)) continue;
            int px = x - s->x;
            int tx, ty;
            if (s->affine) {
                int cx = px - s->w / 2;
                int cy = py - s->h / 2;
                tx = ((s->pa * cx + s->pb * cy) >> 8) + s->sw / 2;
                ty = ((s->pc * cx + s->pd * cy) >> 8) + s->sh / 2;
                if (tx < 0 || tx >= s->sw || ty < 0 || ty >= s->sh) continue;
            } else {
                tx = s->hflip ? s->sw - 1 - px : px;
                ty = s->vflip ? s->sh - 1 - py : py;
            }
            int index = sprite_texel(d, all, s, tx, ty);
            if (!index) continue;
            struct ObjPx* o = &out[x - x0];
            /* the front sprite (lower OAM number) of the same priority wins; drawn front last */
            if (o->index && o->priority < s->priority) continue;
            o->index = (uint16_t) (256 + index);
            o->priority = (uint8_t) s->priority;
            o->semi = s->semi;
        }
    }
    return any;
}

/* ---- putting the layers together ----------------------------------------------------- */

/* One pixel the way the GBA puts layers together: the frontmost two of the art layers' pixels ([art] indices), a
 * sprite's ([obj], may be NULL), BG3's ([bg3]) and the backdrop, then blending or brightness. */
static color_t compose(const struct Draw* d, const struct Line* l, uint8_t control, const struct Art* art, int arts,
                       const int16_t* artIndex, const struct ObjPx* obj, int bg3, color_t alpha) {
    if (l->dispcnt & 0x80) return 0xFFFFFF; /* forced blank */
    /* the front layer: by priority; a sprite before a background of the same priority, then by number */
    int frontRank = 99;
    int front = 5;
    color_t frontColor = d->colors[0];
    for (int i = 0; i < arts; i++) {
        int rank = art[i].priority * 8 + 1 + art[i].bg;
        if (artIndex[i] && (control & (1 << art[i].bg)) && rank < frontRank) {
            frontRank = rank;
            front = art[i].bg;
            frontColor = d->colors[artIndex[i]];
        }
    }
    if (obj && obj->index && (control & 0x10) && obj->priority * 8 < frontRank) {
        frontRank = obj->priority * 8;
        front = 4;
        frontColor = d->colors[obj->index];
    }
    if (bg3 && (l->dispcnt & 0x800) && (control & 0x08) && (BATTLE_TOP_BG3CNT & 3) * 8 + 4 < frontRank) {
        front = 3;
        frontColor = d->colors[bg3];
    }
    bool blends = (control & 0x20) &&
                  ((((l->bldcnt >> 6) & 3) && (l->bldcnt & (1 << front))) || (front == 4 && obj->semi));
    if (!blends) return frontColor | (front != 5 ? alpha : 0);
    /* blending: the two front layers */
    int layer[5] = { 5, 5, 5, 5, 5 };
    int rank[5];
    color_t color[5];
    int count = 0;
    for (int i = 0; i < arts; i++) {
        if (artIndex[i] && (control & (1 << art[i].bg))) {
            layer[count] = art[i].bg;
            rank[count] = art[i].priority * 8 + 1 + art[i].bg;
            color[count++] = d->colors[artIndex[i]];
        }
    }
    if (obj && obj->index && (control & 0x10)) {
        layer[count] = 4;
        rank[count] = obj->priority * 8;
        color[count++] = d->colors[obj->index];
    }
    if (bg3 && (l->dispcnt & 0x800) && (control & 0x08)) {
        layer[count] = 3;
        rank[count] = (BATTLE_TOP_BG3CNT & 3) * 8 + 4;
        color[count++] = d->colors[bg3];
    }
    layer[count] = 5; /* the backdrop */
    rank[count] = 99;
    color[count++] = d->colors[0];
    for (int i = 1; i < count; i++) {
        for (int j = i; j > 0 && rank[j] < rank[j - 1]; j--) {
            int t = layer[j]; layer[j] = layer[j - 1]; layer[j - 1] = t;
            t = rank[j]; rank[j] = rank[j - 1]; rank[j - 1] = t;
            color_t c = color[j]; color[j] = color[j - 1]; color[j - 1] = c;
        }
    }
    color_t out = color[0];
    int effect = (l->bldcnt >> 6) & 3;
    bool under = (l->bldcnt & (0x100 << layer[1])) != 0;
    if (layer[0] == 4 && obj->semi && under && (control & 0x20)) {
        /* a semi-transparent sprite blends with what is under it whatever the effect */
        out = mColorMix5Bit(clamp16(l->bldalpha >> 8 & 0x1F), color[1], clamp16(l->bldalpha & 0x1F), out) & 0xFFFFFF;
    } else if (effect && (control & 0x20) && (l->bldcnt & (1 << layer[0]))) {
        if (effect == 1) {
            if (under) out = mColorMix5Bit(clamp16(l->bldalpha >> 8 & 0x1F), color[1], clamp16(l->bldalpha & 0x1F), out) & 0xFFFFFF;
        } else {
            int y = clamp16(l->bldy & 0x1F);
            out = effect == 2 ? brighten(out, y) : darken(out, y);
        }
    }
    return out | (layer[0] != 5 ? alpha : 0);
}

/* ---- the intro's grass below the frame ------------------------------------------------- */

/* How far below the frame the grass may sink past where the game parks it: then it is out of the picture. */
#define WIPE_SINK 64

struct Wipe {
    bool on;
    int vofs;   /* BG1's vertical scroll last frame */
    int step;   /* its last change */
    int extra;  /* how much further it has sunk below the frame since the game stopped it */
    int start;  /* its vertical scroll when the wipe began */
    int hofs;   /* its horizontal scroll last frame */
    int across; /* how far it has scrolled sideways since the wipe began (across the 512 px wrap) */
    int top;    /* the grass's first and last rows + 1 in BG1's map; top -1: not looked for yet, -2: none */
    int bottom;
    int kind;   /* 0 not known yet, 1 the grass wipe, 2 another intro */
};

/* The grass wipe (pret's BattleIntroSlide1: grass, long grass, pond, mountain, cave) scrolls BG1 sideways 6 px a frame;
 * the other intros (sand, water, buildings) 8, or blend it. */
#define WIPE_GRASS_STEP 6

static struct Wipe g_wipe;

/* Once a frame, with the bottom line's registers: while the game scrolls the grass down it follows the game; once the
 * game stops it (parked under its text box until the slide ends) it keeps going at the same speed below the frame. */
static void wipe_update(const struct Line* l) {
    struct Wipe* w = &g_wipe;
    if (l->artcnt[0] != INTRO_BG1CNT || l->artcnt[1] != INTRO_BG2CNT) {
        memset(w, 0, sizeof(*w));
        return;
    }
    int vofs = l->artvofs[0] & 0x1FF;
    int hofs = l->arthofs[0] & 0x1FF;
    if (!w->on) {
        w->start = vofs;
        w->hofs = hofs;
        w->across = 0;
        w->top = -1;
        w->kind = 0;
    }
    int slide = ((hofs - w->hofs + 256) & 0x1FF) - 256;
    if (slide && !w->kind) w->kind = slide == WIPE_GRASS_STEP && !(l->bldcnt & 0xC0) ? 1 : 2;
    w->across += slide;
    w->hofs = hofs;
    if (w->on) {
        int step = ((vofs - w->vofs + 256) & 0x1FF) - 256;
        if (step) {
            w->step = step;
            w->extra = 0;
        } else if (w->step < 0 && w->extra > -WIPE_SINK) {
            w->extra += w->step;
        }
    }
    w->on = true;
    w->vofs = vofs;
}

/* ---- the grass below the game's: parallax copies ------------------------------------------ */

/*
 * During the wipe, copies of the game's own grass fill the band its text box covered (below the frame), stacked under
 * the game's grass, each lower one in front: the lowest one's bottom on the picture's last row, the others evenly
 * between. They stand still until the game's grass starts sinking, then sink and slide slower the lower they are, each
 * by the share of its way out, so all of them leave the picture on the frame the game's grass does.
 */
#define WIPE_COPIES 3
#define WIPE_STAGGER 97 /* each copy's sideways offset from the one above, so the blades don't line up */

static inline int signed9(int v) {
    return v >= 256 ? v - 512 : v;
}

/* Where the grass is in BG1's map: the rows the frame shows as the wipe begins with any of its pixels. */
static void wipe_find_grass(const struct Draw* d, const struct Art* a) {
    struct Wipe* w = &g_wipe;
    int16_t pixels[GBA_VIDEO_HORIZONTAL_PIXELS];
    w->top = -2;
    for (int y = 0; y < GBA_VIDEO_VERTICAL_PIXELS; y++) {
        struct Art at = *a;
        at.vofs = w->start;
        at.hofs = 0;
        art_run(d, &at, y, 0, GBA_VIDEO_HORIZONTAL_PIXELS, pixels);
        bool any = false;
        for (int x = 0; x < GBA_VIDEO_HORIZONTAL_PIXELS && !any; x++) any = pixels[x] != 0;
        if (!any) continue;
        int row = (y + w->start) & (a->h - 1);
        if (w->top < 0) w->top = row;
        w->bottom = row + 1;
    }
}

/* BG1's colour [index] as the GBA shows it on line [l] under window control [control] (brightness only: the wipe does
 * not blend). */
static inline color_t art_shade(const struct Draw* d, const struct Line* l, uint8_t control, int index) {
    color_t color = d->colors[index];
    int effect = (l->bldcnt >> 6) & 3;
    if (effect >= 2 && (control & 0x20) && (l->bldcnt & 0x02)) {
        int y = clamp16(l->bldy & 0x1F);
        color = effect == 2 ? brighten(color, y) : darken(color, y);
    }
    return color;
}

static void draw_wipe_copies(const struct Draw* d, const struct Line* lines, color_t* out, color_t alpha, int sky,
                             int outH) {
    struct Wipe* w = &g_wipe;
    const struct Line* bottom = &lines[BATTLE_TOP_SCENE_H - 1];
    struct Art art[2];
    if (!w->on || w->kind != 1 || art_layers(bottom, art) == 0 || art[0].bg != 1) return;
    if (w->top == -1) wipe_find_grass(d, &art[0]);
    if (w->top < 0) return;
    int pictureRows = outH - sky;
    int band = w->bottom - w->top;
    int top0 = w->top - signed9(w->start);            /* the game's grass's top row on screen as the wipe begins */
    int last = pictureRows - band;                    /* the lowest copy's top: its bottom on the last row */
    if (last <= top0 || top0 >= pictureRows) return;
    int sunk = signed9(w->start) - signed9(w->vofs) - w->extra; /* how far the game's grass has sunk */
    int16_t pixels[BATTLE_TOP_W];
    for (int k = 1; k <= WIPE_COPIES; k++) {
        double top = top0 + (double) k * (last - top0) / WIPE_COPIES;
        double share = (pictureRows - top) / (pictureRows - top0);
        int y0 = (int) floor(top + share * sunk + 0.5);
        int hofs = (int) floor(WIPE_STAGGER * k + share * w->across + 0.5);
        for (int y = imax(y0, -sky); y < imin(y0 + band, pictureRows); y++) {
            const struct Line* l = &lines[y < 0 ? 0 : y >= BATTLE_TOP_SCENE_H ? BATTLE_TOP_SCENE_H - 1 : y];
            if (l->dispcnt & 0x80) continue; /* forced blank */
            struct Art copy = art[0];
            copy.hofs = hofs & (copy.w - 1);
            copy.vofs = (w->top + (y - y0) - y) & (copy.h - 1); /* screen row y shows the grass's row y - y0 */
            art_run(d, &copy, y, -BATTLE_TOP_LEFT, BATTLE_TOP_W, pixels);
            color_t* to = out + (size_t) (y + sky) * BATTLE_TOP_W;
            int x = -BATTLE_TOP_LEFT;
            while (x < BATTLE_TOP_W - BATTLE_TOP_LEFT) {
                /* a run of columns under one window control, as in draw_widened */
                int end;
                uint8_t control;
                if (x < 0) {
                    end = 0;
                    control = window_control(l, 0, y, pictureRows);
                } else if (x >= GBA_VIDEO_HORIZONTAL_PIXELS) {
                    end = BATTLE_TOP_W - BATTLE_TOP_LEFT;
                    control = window_control(l, GBA_VIDEO_HORIZONTAL_PIXELS - 1, y, pictureRows);
                } else {
                    end = window_edge(l, x);
                    control = window_control(l, x, y, pictureRows);
                }
                if (!(control & 0x02)) {
                    x = end;
                    continue;
                }
                for (; x < end; x++) {
                    int index = pixels[x + BATTLE_TOP_LEFT];
                    if (index) to[x + BATTLE_TOP_LEFT] = art_shade(d, l, control, index) | alpha;
                }
            }
        }
    }
}

/* ---- the picture ------------------------------------------------------------------- */

/* Screen columns [x0, x1) of screen row [y] (any row, also above and below the frame) with the registers of line
 * [l] (the frame's row it continues), into [to] (indexed by screen column + BATTLE_TOP_LEFT). Columns outside the frame
 * take the window of the frame's nearest column. */
static void draw_widened(const struct Draw* d, struct Palettes* p, const struct Sprites* sprites, const struct Line* l,
                         int y, int x0, int x1, color_t* to, color_t alpha, int pictureRows) {
    int16_t indices[BATTLE_TOP_W];
    int16_t artIndices[2][BATTLE_TOP_W];
    struct ObjPx objs[BATTLE_TOP_W];
    struct Art art[2];
    int hofs = l->hofs & (MAP_W - 1);
    widened_run(d, map_row(y, l->vofs), (x0 + hofs) & (MAP_W - 1), x1 - x0, indices);
    int arts = art_layers(l, art);
    for (int i = 0; i < arts; i++) {
        if (y >= BATTLE_TOP_SCENE_H && art[i].bg == 1) art[i].vofs = (art[i].vofs + g_wipe.extra) & 0x1FF;
        art_run(d, &art[i], y, x0, x1 - x0, artIndices[i]);
    }
    bool sprite = sprite_run(d, sprites, y, x0, x1 - x0, objs);
    int x = x0;
    while (x < x1) {
        /* a run of columns under one window control */
        int end;
        uint8_t control;
        if (x < 0) {
            end = imin(x1, 0);
            control = window_control(l, 0, y, pictureRows);
        } else if (x >= GBA_VIDEO_HORIZONTAL_PIXELS) {
            end = x1;
            control = window_control(l, GBA_VIDEO_HORIZONTAL_PIXELS - 1, y, pictureRows);
        } else {
            end = imin(x1, window_edge(l, x));
            control = window_control(l, x, y, pictureRows);
        }
        const color_t* color = shades(d, p, l, control);
        color_t shown = (control & 0x08) ? alpha : 0;
        if (!arts && !sprite) {
            for (; x < end; x++) {
                int index = indices[x - x0];
                to[x + BATTLE_TOP_LEFT] = color[index] | (index ? shown : 0);
            }
            continue;
        }
        for (; x < end; x++) {
            int i = x - x0;
            int index = indices[i];
            bool more = (sprite && objs[i].index) || (arts > 0 && artIndices[0][i]) || (arts > 1 && artIndices[1][i]);
            if (more) {
                /* an art layer's or a sprite's pixel here: all of them together */
                int16_t at[2] = { arts > 0 ? artIndices[0][i] : 0, arts > 1 ? artIndices[1][i] : 0 };
                to[x + BATTLE_TOP_LEFT] = compose(d, l, control, art, arts, at, sprite ? &objs[i] : NULL, index, alpha);
            } else {
                to[x + BATTLE_TOP_LEFT] = color[index] | (index ? shown : 0);
            }
        }
    }
}

/* Inside the frame, row [y]: where the frame shows what the plain background would give and the widened one differs
 * (the player's platform), what the widened one gives. */
static void swap_platform(const struct Draw* d, struct Palettes* p, const struct Line* l, int y, color_t* to,
                          int pictureRows) {
    int r = map_row(y, l->vofs);
    if (r < PLAYER_Y0 || r >= BATTLE_TOP_SCENE_H) return;
    int hofs = l->hofs & (MAP_W - 1);
    struct Art art[2];
    int16_t artIndices[2][GBA_VIDEO_HORIZONTAL_PIXELS];
    int arts = art_layers(l, art);
    for (int i = 0; i < arts; i++) art_run(d, &art[i], y, 0, GBA_VIDEO_HORIZONTAL_PIXELS, artIndices[i]);
    uint8_t control = 0x3F;
    const color_t* color = shades(d, p, l, control);
    for (int x = 0; x < GBA_VIDEO_HORIZONTAL_PIXELS; x++) {
        int mx = (x + hofs) & (MAP_W - 1);
        if (mx >= g_area.cols) continue;
        int plain = map_pixel(d, mx, r);
        int wide = widened(d, mx, r);
        if (raw_color(d, plain) == raw_color(d, wide)) continue;
        uint8_t now = window_control(l, x, y, pictureRows);
        if (now != control) {
            control = now;
            color = shades(d, p, l, control);
        }
        color_t* px = &to[x + BATTLE_TOP_LEFT];
        color_t was, becomes;
        if (arts) {
            int16_t at[2] = { artIndices[0][x], arts > 1 ? artIndices[1][x] : 0 };
            was = compose(d, l, control, art, arts, at, NULL, plain, 0);
            becomes = compose(d, l, control, art, arts, at, NULL, wide, 0);
        } else {
            was = color[plain];
            becomes = color[wide];
        }
        if ((*px & 0xFFFFFF) != was) continue; /* something the game drew over it */
        *px = (*px & 0xFF000000u) | becomes;
    }
}
void battle_top_compose(const struct BattleTopLook* look, const color_t* frame, unsigned stride, color_t* out,
                        color_t bgAlpha, unsigned outH) {
    if (outH < GBA_VIDEO_VERTICAL_PIXELS) outH = GBA_VIDEO_VERTICAL_PIXELS;
    if (outH > BATTLE_TOP_H) outH = BATTLE_TOP_H;
    int sky = BATTLE_TOP_SKY + (int) (outH - GBA_VIDEO_VERTICAL_PIXELS) / 2;
    int pictureRows = (int) outH - sky;
    bool ready = battle_top_ready() && look->period > 0;
    static struct Draw d;
    static struct Palettes palettes;
    static struct Sprites sprites;
    if (ready) {
        d.live = (const uint8_t*) g_follow.gba->video.vram;
        ready = terrain_update(d.live);
    }
    if (ready) {
        d.vram = g_terrain.vram;
        d.palette = g_follow.gba->video.palette;
        for (int i = 0; i < 512; i++) d.colors[i] = mColorFrom555(d.palette[i]) & 0xFFFFFF;
        d.look = *look;
        palettes.count = 0;
        palettes.next = 0;
        area_update(&d);
    }
    const struct Line* lines = g_follow.lines;
    wipe_update(&lines[BATTLE_TOP_SCENE_H - 1]);
    if (ready) sprites_update(&d, g_follow.gba->video.oam.raw, lines[0].dispcnt, &sprites, sky, (int) outH);
    for (int row = 0; row < (int) outH; row++) {
        int y = row - sky;
        color_t* to = out + (size_t) row * BATTLE_TOP_W;
        bool scene = y >= 0 && y < BATTLE_TOP_SCENE_H;
        if (scene) memcpy(to + BATTLE_TOP_LEFT, frame + (size_t) y * stride, GBA_VIDEO_HORIZONTAL_PIXELS * sizeof(color_t));
        if (!ready) {
            if (scene) {
                memset(to, 0, BATTLE_TOP_LEFT * sizeof(color_t));
                memset(to + BATTLE_TOP_LEFT + GBA_VIDEO_HORIZONTAL_PIXELS, 0,
                       (BATTLE_TOP_W - BATTLE_TOP_LEFT - GBA_VIDEO_HORIZONTAL_PIXELS) * sizeof(color_t));
            } else {
                memset(to, 0, BATTLE_TOP_W * sizeof(color_t));
            }
            continue;
        }
        if (scene) {
            const struct Line* l = &lines[y];
            draw_widened(&d, &palettes, &sprites, l, y, -BATTLE_TOP_LEFT, 0, to, bgAlpha, pictureRows);
            draw_widened(&d, &palettes, &sprites, l, y, GBA_VIDEO_HORIZONTAL_PIXELS, BATTLE_TOP_W - BATTLE_TOP_LEFT, to, bgAlpha, pictureRows);
            swap_platform(&d, &palettes, l, y, to, pictureRows);
        } else {
            int line = y < 0 ? 0 : BATTLE_TOP_SCENE_H - 1;
            draw_widened(&d, &palettes, &sprites, &lines[line], y, -BATTLE_TOP_LEFT, BATTLE_TOP_W - BATTLE_TOP_LEFT, to,
                         bgAlpha, pictureRows);
        }
    }
    if (ready) draw_wipe_copies(&d, lines, out, bgAlpha, sky, (int) outH);
}

/* ---- widened title sequence and Main Menu (284x160) -------------------------------------- */

static inline uint8_t title_window_control(const struct Line* l, int edgeX, int y) {
    if (!(l->dispcnt & 0xE000)) return 0x3F;
    if ((l->dispcnt & 0x2000) && inside(l->win0h, edgeX, GBA_VIDEO_HORIZONTAL_PIXELS) &&
        inside(l->win0v, y, GBA_VIDEO_VERTICAL_PIXELS)) {
        return (uint8_t) (l->winin & 0x3F);
    }
    if ((l->dispcnt & 0x4000) && inside(l->win1h, edgeX, GBA_VIDEO_HORIZONTAL_PIXELS) &&
        inside(l->win1v, y, GBA_VIDEO_VERTICAL_PIXELS)) {
        return (uint8_t) ((l->winin >> 8) & 0x3F);
    }
    return (uint8_t) (l->winout & 0x3F);
}

static void title_bg_init(struct Art* a, int bg, uint16_t cnt, uint16_t hofs, uint16_t vofs) {
    a->bg = bg;
    a->priority = cnt & 3;
    a->tiles = ((cnt >> 2) & 3) * 0x4000u;
    a->map = ((cnt >> 8) & 31) * 0x800u;
    a->w = (cnt & 0x4000) ? 512 : 256;
    a->h = (cnt & 0x8000) ? 512 : 256;
    a->full = (cnt & 0x80) != 0;
    a->hofs = hofs & 0x1FF;
    a->vofs = vofs & 0x1FF;
}

/* One pixel of regular BG [a] at screen (x, y); clamped to [clampX] when clampX >= 0 (Emerald BG0 sky gradient). */
static int title_bg_pixel(const uint8_t* vram, const struct Art* a, int x, int y, int clampX) {
    int sx = clampX >= 0 ? clampX : x;
    int mx = (sx + a->hofs) & (a->w - 1);
    int my = (y + a->vofs) & (a->h - 1);
    int tx = mx >> 3;
    int ty = my >> 3;
    uint32_t at = a->map + (uint32_t) ((tx >> 5) + (ty >> 5) * (a->w >> 8)) * 0x800u +
                  (uint32_t) ((ty & 31) * 32 + (tx & 31)) * 2u;
    if (at + 1 >= 0x10000u) return 0;
    uint16_t entry = (uint16_t) (vram[at] | vram[at + 1] << 8);
    int fx = (entry & 0x400) ? 7 - (mx & 7) : (mx & 7);
    int fy = (entry & 0x800) ? 7 - (my & 7) : (my & 7);
    if (a->full) {
        uint32_t t = a->tiles + (uint32_t) (entry & 0x3FF) * 64u + (uint32_t) (fy * 8 + fx);
        return t < 0x10000u ? vram[t] : 0;
    }
    uint32_t t = a->tiles + (uint32_t) (entry & 0x3FF) * 32u + (uint32_t) (fy * 4 + (fx >> 1));
    int pair = t < 0x10000u ? vram[t] : 0;
    int index = (fx & 1) ? pair >> 4 : pair & 15;
    return index ? (((entry >> 12) << 4) | index) : 0;
}

/* Priority-3 sprites that reach the left or right margin (flames in FireRed, leaves/wind in LeafGreen).
 * Also emits +/-240px tiled copies into the +22px side margins so FireRed's rising flames fill the margins cleanly. */
static void title_sprites_update(const uint16_t* oam, uint16_t dispcnt, struct Sprites* out) {
    out->count = 0;
    out->linear = (dispcnt & 0x40) != 0;
    if (!(dispcnt & 0x1000)) return;
    static const int shifts[3] = { 0, -GBA_VIDEO_HORIZONTAL_PIXELS, GBA_VIDEO_HORIZONTAL_PIXELS };
    for (int i = SPRITES - 1; i >= 0; i--) {
        uint16_t a0 = oam[i * 4];
        uint16_t a1 = oam[i * 4 + 1];
        uint16_t a2 = oam[i * 4 + 2];
        bool affine = (a0 & 0x100) != 0;
        if (!affine && (a0 & 0x200)) continue;
        if (((a0 >> 10) & 3) >= 2) continue;
        int shape = a0 >> 14;
        int size = a1 >> 14;
        if (shape == 3) continue;
        int priority = (a2 >> 10) & 3;
        if (priority != 3) continue;
        struct Sprite base;
        base.sw = SPRITE_W[shape][size];
        base.sh = SPRITE_H[shape][size];
        bool twice = affine && (a0 & 0x200);
        base.w = twice ? base.sw * 2 : base.sw;
        base.h = twice ? base.sh * 2 : base.sh;
        base.x = a1 & 0x1FF;
        if (base.x >= 256) base.x -= 512;
        base.y = a0 & 0xFF;
        if (base.y + base.h > 256) base.y -= 256;
        if (base.y >= GBA_VIDEO_VERTICAL_PIXELS || base.y + base.h <= 0) continue;
        base.affine = affine;
        if (affine) {
            int group = (a1 >> 9) & 31;
            base.pa = (int16_t) oam[group * 16 + 3];
            base.pb = (int16_t) oam[group * 16 + 7];
            base.pc = (int16_t) oam[group * 16 + 11];
            base.pd = (int16_t) oam[group * 16 + 15];
            base.hflip = base.vflip = false;
        } else {
            base.hflip = (a1 & 0x1000) != 0;
            base.vflip = (a1 & 0x2000) != 0;
        }
        base.full = (a0 & 0x2000) != 0;
        base.tile = a2 & 0x3FF;
        base.bank = base.full ? 0 : (a2 >> 12) << 4;
        base.priority = priority;
        base.semi = ((a0 >> 10) & 3) == 1;
        for (int k = 0; k < 3 && out->count < SPRITES; k++) {
            int sx = base.x + shifts[k];
            if (sx >= BATTLE_TOP_W - BATTLE_TOP_LEFT || sx + base.w <= -BATTLE_TOP_LEFT) continue;
            if (sx >= 0 && sx + base.w <= GBA_VIDEO_HORIZONTAL_PIXELS) continue;
            if (k > 0 && (sx < 0 && sx + base.w > 0)) continue;
            if (k > 0 && (sx < GBA_VIDEO_HORIZONTAL_PIXELS && sx + base.w > GBA_VIDEO_HORIZONTAL_PIXELS)) continue;
            struct Sprite* s = &out->s[out->count++];
            *s = base;
            s->x = sx;
        }
    }
}

/* Compose up to 2 background layers, an optional sprite pixel, and the backdrop with GBA priority and blending. */
static color_t title_compose_pixel(const struct Draw* d, const struct Line* l, uint8_t control, const struct Art* bgs,
                                   int bgCount, const int* bgIdx, const struct ObjPx* obj, color_t alpha) {
    if (l->dispcnt & 0x80) return 0xFFFFFF;
    int layer[4];
    int rank[4];
    color_t color[4];
    int count = 0;
    for (int i = 0; i < bgCount; i++) {
        if (bgIdx[i] && (control & (1 << bgs[i].bg))) {
            layer[count] = bgs[i].bg;
            rank[count] = bgs[i].priority * 8 + 1 + bgs[i].bg;
            color[count++] = d->colors[bgIdx[i]];
        }
    }
    if (obj && obj->index && (control & 0x10)) {
        layer[count] = 4;
        rank[count] = obj->priority * 8;
        color[count++] = d->colors[obj->index];
    }
    layer[count] = 5; /* backdrop */
    rank[count] = 99;
    color[count++] = d->colors[0];
    for (int i = 1; i < count; i++) {
        for (int j = i; j > 0 && rank[j] < rank[j - 1]; j--) {
            int t = layer[j]; layer[j] = layer[j - 1]; layer[j - 1] = t;
            t = rank[j]; rank[j] = rank[j - 1]; rank[j - 1] = t;
            color_t c = color[j]; color[j] = color[j - 1]; color[j - 1] = c;
        }
    }
    color_t out = color[0];
    int effect = (l->bldcnt >> 6) & 3;
    bool under = count > 1 && (l->bldcnt & (0x100 << layer[1])) != 0;
    if (layer[0] == 4 && obj && obj->semi && under && (control & 0x20)) {
        out = mColorMix5Bit(clamp16(l->bldalpha >> 8 & 0x1F), color[1], clamp16(l->bldalpha & 0x1F), out) & 0xFFFFFF;
    } else if (effect && (control & 0x20) && (l->bldcnt & (1 << layer[0]))) {
        if (effect == 1) {
            if (under) {
                out = mColorMix5Bit(clamp16(l->bldalpha >> 8 & 0x1F), color[1], clamp16(l->bldalpha & 0x1F), out) &
                      0xFFFFFF;
            }
        } else {
            int y = clamp16(l->bldy & 0x1F);
            out = effect == 2 ? brighten(out, y) : darken(out, y);
        }
    }
    return out | (layer[0] != 5 ? alpha : 0);
}

/* Selects the background layers extended on title screens and TITLE_TOP_BG1 menus (none for Main Menu, which uses
 * backdrop only). */
static int title_select_bgs(enum TitleTopMode mode, const struct Line* l, struct Art bgs[2], bool clampBg[2]) {
    int bgCount = 0;
    int videoMode = l->dispcnt & 7;
    clampBg[0] = clampBg[1] = false;
    if (mode == TITLE_TOP_FRLG && videoMode == 0) {
        if (l->dispcnt & 0x400) title_bg_init(&bgs[bgCount++], 2, l->artcnt[1], l->arthofs[1], l->artvofs[1]);
        if (l->dispcnt & 0x800) title_bg_init(&bgs[bgCount++], 3, l->bg3cnt, l->hofs, l->vofs);
    } else if (mode == TITLE_TOP_EMERALD && videoMode == 1) {
        if (l->dispcnt & 0x100) {
            clampBg[bgCount] = true; /* BG0 cols 0 and 29 are pure sky gradient; cols 30-31 are empty */
            title_bg_init(&bgs[bgCount++], 0, l->bg0cnt, l->bg0hofs, l->bg0vofs);
        }
        if (l->dispcnt & 0x200) title_bg_init(&bgs[bgCount++], 1, l->artcnt[0], l->arthofs[0], l->artvofs[0]);
    } else if (mode == TITLE_TOP_BG1 && videoMode == 0) {
        if (l->dispcnt & 0x200) {
            clampBg[bgCount] = true; /* BG1's map fills its first 30 columns: the edge column's (plain stripes) */
            title_bg_init(&bgs[bgCount++], 1, l->artcnt[0], l->arthofs[0], l->artvofs[0]);
        }
    }
    return bgCount;
}

static void title_draw_margin(const struct Draw* d, const struct Sprites* sprites, enum TitleTopMode mode,
                              const struct Line* l, int y, int x0, int x1, color_t* to, color_t alpha) {
    int edgeX = x0 < 0 ? 0 : GBA_VIDEO_HORIZONTAL_PIXELS - 1;
    uint8_t control = title_window_control(l, edgeX, y);
    if (l->dispcnt & 0x80) {
        for (int x = x0; x < x1; x++) to[x + BATTLE_TOP_LEFT] = 0xFFFFFF;
        return;
    }
    struct Art bgs[2];
    bool clampBg[2];
    int bgCount = title_select_bgs(mode, l, bgs, clampBg);
    struct ObjPx objs[BATTLE_TOP_LEFT];
    bool hasSprites = sprites->count > 0 && sprite_run(d, sprites, y, x0, x1 - x0, objs);
    for (int x = x0; x < x1; x++) {
        int idx[2] = { 0, 0 };
        for (int i = 0; i < bgCount; i++) idx[i] = title_bg_pixel(d->live, &bgs[i], x, y, clampBg[i] ? edgeX : -1);
        const struct ObjPx* obj = hasSprites ? &objs[x - x0] : NULL;
        to[x + BATTLE_TOP_LEFT] = title_compose_pixel(d, l, control, bgs, bgCount, idx, obj, alpha);
    }
}

/* Fills a full-width top or bottom vertical bar band using edgeY (0 or 159) background layers and backdrop. */
static void title_fill_vertical_bar(const struct Draw* d, bool ready, enum TitleTopMode mode, const struct Line* l,
                                    int edgeY, color_t* firstRow, unsigned rows, color_t alpha) {
    if (rows == 0) return;
    if (!ready) {
        memset(firstRow, 0, (size_t) rows * BATTLE_TOP_W * sizeof(color_t));
        return;
    }
    if (l->dispcnt & 0x80) {
        for (int x = 0; x < BATTLE_TOP_W; x++) firstRow[x] = 0xFFFFFF;
    } else {
        struct Art bgs[2];
        bool clampBg[2];
        int bgCount = title_select_bgs(mode, l, bgs, clampBg);
        for (int x = -BATTLE_TOP_LEFT; x < BATTLE_TOP_W - BATTLE_TOP_LEFT; x++) {
            int clampedX = x < 0 ? 0 : x >= GBA_VIDEO_HORIZONTAL_PIXELS ? GBA_VIDEO_HORIZONTAL_PIXELS - 1 : x;
            uint8_t control = title_window_control(l, clampedX, edgeY);
            int idx[2] = { 0, 0 };
            for (int i = 0; i < bgCount; i++) {
                idx[i] = title_bg_pixel(d->live, &bgs[i], x, edgeY, clampBg[i] ? clampedX : -1);
            }
            firstRow[x + BATTLE_TOP_LEFT] = title_compose_pixel(d, l, control, bgs, bgCount, idx, NULL, alpha);
        }
    }
    for (unsigned r = 1; r < rows; r++) {
        memcpy(firstRow + (size_t) r * BATTLE_TOP_W, firstRow, BATTLE_TOP_W * sizeof(color_t));
    }
}

void title_top_compose(enum TitleTopMode mode, const color_t* frame, unsigned stride, color_t* out, color_t bgAlpha,
                       unsigned outH) {
    if (outH < GBA_VIDEO_VERTICAL_PIXELS) outH = GBA_VIDEO_VERTICAL_PIXELS;
    if (outH > BATTLE_TOP_H) outH = BATTLE_TOP_H;
    unsigned topBar = (outH - GBA_VIDEO_VERTICAL_PIXELS) / 2;
    const struct Follow* f = &g_follow;
    bool ready = f->gba && f->frames > 0 && mode != TITLE_TOP_NONE;
    static struct Draw d;
    static struct Sprites sprites;
    sprites.count = 0;
    if (ready) {
        d.live = (const uint8_t*) f->gba->video.vram;
        d.palette = f->gba->video.palette;
        for (int i = 0; i < 512; i++) d.colors[i] = mColorFrom555(d.palette[i]) & 0xFFFFFF;
        if (mode == TITLE_TOP_FRLG) {
            title_sprites_update(f->gba->video.oam.raw, f->lines[0].dispcnt, &sprites);
        }
    }
    for (int y = 0; y < GBA_VIDEO_VERTICAL_PIXELS; y++) {
        color_t* to = out + (size_t) (topBar + (unsigned) y) * BATTLE_TOP_W;
        memcpy(to + BATTLE_TOP_LEFT, frame + (size_t) y * stride, GBA_VIDEO_HORIZONTAL_PIXELS * sizeof(color_t));
        if (!ready) {
            memset(to, 0, BATTLE_TOP_LEFT * sizeof(color_t));
            memset(to + BATTLE_TOP_LEFT + GBA_VIDEO_HORIZONTAL_PIXELS, 0,
                   (BATTLE_TOP_W - BATTLE_TOP_LEFT - GBA_VIDEO_HORIZONTAL_PIXELS) * sizeof(color_t));
            continue;
        }
        const struct Line* l = &f->lines[y];
        title_draw_margin(&d, &sprites, mode, l, y, -BATTLE_TOP_LEFT, 0, to, bgAlpha);
        title_draw_margin(&d, &sprites, mode, l, y, GBA_VIDEO_HORIZONTAL_PIXELS, BATTLE_TOP_W - BATTLE_TOP_LEFT, to,
                          bgAlpha);
    }
    title_fill_vertical_bar(&d, ready, mode, &f->lines[0], 0, out, topBar, bgAlpha);
    unsigned botStart = topBar + GBA_VIDEO_VERTICAL_PIXELS;
    title_fill_vertical_bar(&d, ready, mode, &f->lines[GBA_VIDEO_VERTICAL_PIXELS - 1], GBA_VIDEO_VERTICAL_PIXELS - 1,
                            out + (size_t) botStart * BATTLE_TOP_W, outH - botStart, bgAlpha);
}
