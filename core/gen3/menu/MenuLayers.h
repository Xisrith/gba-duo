/* MenuLayers.h: shared 213x160 GBA BG/window/OAM compositor and horizontal layout remapper for rebuilt bottom-screen
 * menus (Summary Screen, TM Case, Berry Pouch, Pokeblock Case, and FR/LG Help System).
 *
 * Strictly read-only against struct Gen3Mem: renders directly from the game's VRAM tiles/tilemaps, gWindows, OAM
 * sprites, and palettes (gPlttBufferUnfaded or live palette RAM), with zero heap allocation after init. */
#ifndef GEN3_MENU_MENU_LAYERS_H
#define GEN3_MENU_MENU_LAYERS_H

#include "Frontend.h"
#include "Gen3BattleLayout.h"
#include "gen3_mem.h"
#include "popup/GameWindows.h"
#include "popup/Reflow.h"

#include <stdbool.h>
#include <stdint.h>

#define MenuLayers_WIDTH Gen3BattleLayout_WIDTH
#define MenuLayers_HEIGHT Gen3BattleLayout_HEIGHT
#define MenuLayers_PIXELS (MenuLayers_WIDTH * MenuLayers_HEIGHT)

#define MenuLayers_GBA_W 240
#define MenuLayers_GBA_H 160

/* A horizontal 1:1 copy span from the 240px GBA screen to the 213px canvas. */
struct MenuXSpan {
	int32_t srcX;
	int32_t dstX;
	int32_t width;
};

#define MenuBand_MAX_SPANS 6

/* A vertical band [y0, y1) and the horizontal spans that map it from 240px to 213px. */
struct MenuBand {
	int32_t y0;
	int32_t y1;
	struct MenuXSpan spans[MenuBand_MAX_SPANS];
	int32_t spansSize;
};

#define MenuLayout_MAX_BANDS 8

/* Screen-wide horizontal remapping table, split into vertical bands covering [0, 160). */
struct MenuLayout {
	struct MenuBand bands[MenuLayout_MAX_BANDS];
	int32_t bandsSize;
};

/* Decoded GBA BG configuration from sGpuBgConfigs / sGpuBgConfigs2. */
struct MenuBgConfig {
	bool visible;
	int32_t screenSize; /* 0: 256x256, 1: 512x256, 2: 256x512, 3: 512x512 */
	int32_t priority;   /* 0..3 */
	int32_t charBase;   /* 0..3 */
	int32_t mapBase;    /* 0..31 */
	int64_t tilemapPtr; /* EWRAM tilemap buffer address, or 0 to read VRAM screenblock directly */
	int32_t scrollX;    /* pixel scroll X */
	int32_t scrollY;    /* pixel scroll Y */
};

/* Optional filter/remapper for OAM sprites during MenuLayers_compositeScene.
 * Return false to skip drawing this sprite; otherwise set *dstX / *dstY and return true. */
typedef bool MenuLayers_SpritePlace(void* context, const struct Sprite* sprite, int32_t* dstX, int32_t* dstY);

/* Optional per-BG rect exclusion (in GBA source pixels) when rendering a BG layer, so windows that are redrawn
 * separately (e.g. reflowed or compacted) do not bleed through from the underlying BG tilemap. */
#define MenuLayers_MAX_EXCLUDES 16
struct MenuExcludeRect {
	int32_t bg; /* 0..3, or -1 for any */
	int32_t x;
	int32_t y;
	int32_t w;
	int32_t h;
};

/* Pre-allocated scratch buffers for MenuLayers (allocated once at init, freed at free; zero per-frame allocation). */
struct MenuLayers_Scratch {
	struct Sprite sprites[GameWindows_MAX_SPRITES];
	uint32_t* spritePixels; /* GameWindows_MAX_SPRITES * GameWindows_SPRITE_PIXELS */
	uint32_t* windowPixels; /* GameWindows_MAX_PIXELS */
	uint32_t* reflowPixels; /* GameWindows_MAX_PIXELS */
	struct Reflow reflow;
};

bool MenuLayers_Scratch_init(struct MenuLayers_Scratch* s);
void MenuLayers_Scratch_free(struct MenuLayers_Scratch* s);

/* Maps a GBA source X coordinate at row srcY to the 213px canvas using layout. */
int32_t MenuLayers_mapX(const struct MenuLayout* layout, int32_t srcX, int32_t srcY);

/* Reads BG `bg` (0..3) config from sGpuBgConfigs / sGpuBgConfigs2. */
void MenuLayers_readBgConfig(const struct Gen3Mem* mem, const struct WindowRelease* release, int32_t bg,
                             struct MenuBgConfig* out);

/* Reads unfaded BG + OBJ palettes (256 entries each, ARGB) from gPlttBufferUnfaded. */
void MenuLayers_readUnfadedPalette(const struct Gen3Mem* mem, const struct WindowRelease* release, uint32_t bgPal[256],
                                   uint32_t objPal[256]);

/* Reads live BG + OBJ palettes (256 entries each, ARGB) directly from palette RAM (0x05000000). */
void MenuLayers_readLivePalette(const struct Gen3Mem* mem, uint32_t bgPal[256], uint32_t objPal[256]);

/* Renders one 4bpp GBA BG layer through layout into dst (213x160 ARGB, color 0 transparent).
 * When useVramMap is true (or cfg->tilemapPtr == 0), reads directly from VRAM screenblock mapBase * 0x800;
 * otherwise reads from cfg->tilemapPtr in EWRAM. */
void MenuLayers_renderBg(const struct Gen3Mem* mem, const struct MenuBgConfig* cfg, const uint32_t bgPal[256],
                         const struct MenuLayout* layout, bool useVramMap, const struct MenuExcludeRect* excludes,
                         int32_t excludesSize, int32_t bgIndex, uint32_t* dst);

/* Renders visible OAM sprites (using live or unfaded objPal) into scratch->sprites and returns the count. */
int32_t MenuLayers_readSprites(const struct Gen3Mem* mem, const uint32_t objPal[256], struct MenuLayers_Scratch* scratch);

/* Composites backdrop + BGs 0..3 (skipping any BG with bit (1 << bg) set in skipBgMask) + OAM sprites in GBA
 * priority order (3 -> 2 -> 1 -> 0) into dst (213x160 ARGB). */
void MenuLayers_compositeScene(const struct Gen3Mem* mem, const struct WindowRelease* release,
                               const struct MenuLayout* layout, uint32_t skipBgMask, bool useVramMap,
                               const struct MenuExcludeRect* excludes, int32_t excludesSize,
                               MenuLayers_SpritePlace* spritePlace, void* spriteContext,
                               struct MenuLayers_Scratch* scratch, uint32_t* dst);

/* Composites a single GameWindow's pixels at (dstX, dstY) into dst (213x160), skipping color 0 (and optionally
 * skipping its fill color if skipFill is true). */
void MenuLayers_blitWindow(const struct GameWindows* gw, const struct GameWindow* w, int32_t dstX, int32_t dstY,
                           bool skipFill, struct MenuLayers_Scratch* scratch, uint32_t* dst);

/* Composites a GameWindow's pixels through custom horizontal spans (in window-local pixel coordinates) at (dstY)
 * into dst (213x160), skipping color 0 (and fill color if skipFill is true). */
void MenuLayers_blitWindowSpans(const struct GameWindows* gw, const struct GameWindow* w, const struct MenuXSpan* spans,
                                int32_t spansSize, int32_t dstY, bool skipFill, struct MenuLayers_Scratch* scratch,
                                uint32_t* dst);

/* Reflows a GameWindow's printed text to width `targetW` (at most `maxLines` lines of `pitch` rows) and composites
 * non-fill/non-transparent pixels at (dstX, dstY) into dst (213x160). */
void MenuLayers_blitWindowReflow(const struct GameWindows* gw, const struct GameWindow* w, int32_t dstX, int32_t dstY,
                                 int32_t targetW, int32_t maxLines, int32_t pitch, struct MenuLayers_Scratch* scratch,
                                 uint32_t* dst);

/* Blits a 213x160 picture onto target, centered via BottomFit_place, with edgeColor filling any border. */
void MenuLayers_drawToTarget(const struct BottomTarget* target, const uint32_t* pixels, int32_t surfaceW,
                             int32_t surfaceH, int32_t scale, uint32_t edgeColor);

#endif
