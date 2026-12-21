/* MenuLayers.c: shared 213x160 GBA BG/window/OAM compositor and horizontal layout remapper. */
#include "menu/MenuLayers.h"

#include "BottomFit.h"
#include "Canvas.h"
#include "Snapshot.h"

#include <stdlib.h>
#include <string.h>

static const int32_t OAM_SIZES[] = {
	8 << 8 | 8, 16 << 8 | 16, 32 << 8 | 32, 64 << 8 | 64,
	16 << 8 | 8, 32 << 8 | 8, 32 << 8 | 16, 64 << 8 | 32,
	8 << 8 | 16, 8 << 8 | 32, 16 << 8 | 32, 32 << 8 | 64,
};

static int32_t memU16(const struct Gen3Mem* mem, int64_t addr) {
	int32_t off = Snapshot_ramOffset(addr);
	if (off < 0 || off + 1 >= Snapshot_BYTES) {
		return 0;
	}
	return (Snapshot_get(mem, off) | (Snapshot_get(mem, off + 1) << 8)) & 0xFFFF;
}

static int64_t memU32(const struct Gen3Mem* mem, int64_t addr) {
	int32_t off = Snapshot_ramOffset(addr);
	if (off < 0 || off + 3 >= Snapshot_BYTES) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(mem, off) | ((uint32_t) Snapshot_get(mem, off + 1) << 8) |
	                  ((uint32_t) Snapshot_get(mem, off + 2) << 16) | ((uint32_t) Snapshot_get(mem, off + 3) << 24));
}

bool MenuLayers_Scratch_init(struct MenuLayers_Scratch* s) {
	memset(s, 0, sizeof(*s));
	s->spritePixels = calloc((size_t) GameWindows_MAX_SPRITES * GameWindows_SPRITE_PIXELS, sizeof(uint32_t));
	s->windowPixels = calloc(GameWindows_MAX_PIXELS, sizeof(uint32_t));
	s->reflowPixels = calloc(GameWindows_MAX_PIXELS, sizeof(uint32_t));
	bool okReflow = Reflow_init(&s->reflow);
	if (!s->spritePixels || !s->windowPixels || !s->reflowPixels || !okReflow) {
		MenuLayers_Scratch_free(s);
		return false;
	}
	return true;
}

void MenuLayers_Scratch_free(struct MenuLayers_Scratch* s) {
	free(s->spritePixels);
	free(s->windowPixels);
	free(s->reflowPixels);
	Reflow_free(&s->reflow);
	s->spritePixels = NULL;
	s->windowPixels = NULL;
	s->reflowPixels = NULL;
}

int32_t MenuLayers_mapX(const struct MenuLayout* layout, int32_t srcX, int32_t srcY) {
	const struct MenuBand* band = NULL;
	for (int32_t i = 0; i < layout->bandsSize; ++i) {
		if (srcY >= layout->bands[i].y0 && srcY < layout->bands[i].y1) {
			band = &layout->bands[i];
			break;
		}
	}
	if (!band || band->spansSize <= 0) {
		return srcX;
	}
	for (int32_t i = 0; i < band->spansSize; ++i) {
		const struct MenuXSpan* sp = &band->spans[i];
		if (srcX >= sp->srcX && srcX < sp->srcX + sp->width) {
			return sp->dstX + (srcX - sp->srcX);
		}
		if (srcX < sp->srcX) {
			if (i == 0) {
				return sp->dstX - (sp->srcX - srcX);
			}
			const struct MenuXSpan* prev = &band->spans[i - 1];
			int32_t mid = (prev->srcX + prev->width + sp->srcX) / 2;
			return srcX < mid ? prev->dstX + prev->width : sp->dstX;
		}
	}
	const struct MenuXSpan* last = &band->spans[band->spansSize - 1];
	return last->dstX + last->width + (srcX - (last->srcX + last->width));
}

void MenuLayers_readBgConfig(const struct Gen3Mem* mem, const struct WindowRelease* release, int32_t bg,
                             struct MenuBgConfig* out) {
	int32_t ctrl = memU16(mem, release->bgConfigs + bg * 4);
	out->visible = (ctrl & 1) != 0;
	out->screenSize = (ctrl >> 2) & 3;
	out->priority = (ctrl >> 4) & 3;
	out->charBase = (ctrl >> 8) & 3;
	out->mapBase = (ctrl >> 10) & 0x1F;
	out->tilemapPtr = memU32(mem, release->bgConfigs2 + bg * 16 + 4);
	int32_t rawX = (int32_t) (uint32_t) memU32(mem, release->bgConfigs2 + bg * 16 + 8);
	int32_t rawY = (int32_t) (uint32_t) memU32(mem, release->bgConfigs2 + bg * 16 + 12);
	out->scrollX = rawX >> 8;
	out->scrollY = rawY >> 8;
}

void MenuLayers_readUnfadedPalette(const struct Gen3Mem* mem, const struct WindowRelease* release, uint32_t bgPal[256],
                                   uint32_t objPal[256]) {
	for (int32_t i = 0; i < 256; ++i) {
		bgPal[i] = GameWindows_rgb(memU16(mem, release->unfaded + i * 2));
		objPal[i] = GameWindows_rgb(memU16(mem, release->unfaded + (256 + i) * 2));
	}
}

void MenuLayers_readLivePalette(const struct Gen3Mem* mem, uint32_t bgPal[256], uint32_t objPal[256]) {
	for (int32_t i = 0; i < 256; ++i) {
		int32_t bgOff = Snapshot_OFF_PALETTE + i * 2;
		int32_t objOff = Snapshot_OFF_PALETTE + (256 + i) * 2;
		int32_t cBg = (Snapshot_get(mem, bgOff) | (Snapshot_get(mem, bgOff + 1) << 8)) & 0xFFFF;
		int32_t cObj = (Snapshot_get(mem, objOff) | (Snapshot_get(mem, objOff + 1) << 8)) & 0xFFFF;
		bgPal[i] = GameWindows_rgb(cBg);
		objPal[i] = GameWindows_rgb(cObj);
	}
}

static int32_t readTilemapEntry(const struct Gen3Mem* mem, const struct MenuBgConfig* cfg, bool useVramMap, int32_t tx,
                                int32_t ty) {
	int32_t mapW = (cfg->screenSize == 1 || cfg->screenSize == 3) ? 64 : 32;
	int32_t mapH = (cfg->screenSize == 2 || cfg->screenSize == 3) ? 64 : 32;
	tx = ((tx % mapW) + mapW) % mapW;
	ty = ((ty % mapH) + mapH) % mapH;
	int32_t sb = 0;
	if (tx >= 32) {
		sb += 1;
		tx -= 32;
	}
	if (ty >= 32) {
		sb += (mapW == 64) ? 2 : 1;
		ty -= 32;
	}
	int32_t byteOff = sb * 0x800 + (ty * 32 + tx) * 2;
	if (!useVramMap && cfg->tilemapPtr != 0) {
		return memU16(mem, cfg->tilemapPtr + byteOff);
	}
	int32_t vramOff = Snapshot_OFF_VRAM + cfg->mapBase * 0x800 + byteOff;
	if (vramOff < Snapshot_OFF_VRAM || vramOff + 1 >= Snapshot_OFF_VRAM + 0x10000) {
		return 0;
	}
	return (Snapshot_get(mem, vramOff) | (Snapshot_get(mem, vramOff + 1) << 8)) & 0xFFFF;
}

static bool isExcluded(const struct MenuExcludeRect* excludes, int32_t excludesSize, int32_t bgIndex, int32_t sx,
                       int32_t sy) {
	for (int32_t i = 0; i < excludesSize; ++i) {
		const struct MenuExcludeRect* r = &excludes[i];
		if ((r->bg < 0 || r->bg == bgIndex) && sx >= r->x && sx < r->x + r->w && sy >= r->y && sy < r->y + r->h) {
			return true;
		}
	}
	return false;
}

void MenuLayers_renderBg(const struct Gen3Mem* mem, const struct MenuBgConfig* cfg, const uint32_t bgPal[256],
                         const struct MenuLayout* layout, bool useVramMap, const struct MenuExcludeRect* excludes,
                         int32_t excludesSize, int32_t bgIndex, uint32_t* dst) {
	int32_t charOff = Snapshot_OFF_VRAM + cfg->charBase * 0x4000;
	for (int32_t b = 0; b < layout->bandsSize; ++b) {
		const struct MenuBand* band = &layout->bands[b];
		int32_t y0 = band->y0 < 0 ? 0 : band->y0;
		int32_t y1 = band->y1 > MenuLayers_HEIGHT ? MenuLayers_HEIGHT : band->y1;
		for (int32_t y = y0; y < y1; ++y) {
			int32_t gy = y + cfg->scrollY;
			int32_t ty = gy >> 3;
			int32_t py = gy & 7;
			uint32_t* row = dst + (size_t) y * MenuLayers_WIDTH;
			for (int32_t s = 0; s < band->spansSize; ++s) {
				const struct MenuXSpan* sp = &band->spans[s];
				for (int32_t k = 0; k < sp->width; ++k) {
					int32_t dx = sp->dstX + k;
					if (dx < 0 || dx >= MenuLayers_WIDTH) {
						continue;
					}
					int32_t sx = sp->srcX + k;
					if (excludesSize > 0 && isExcluded(excludes, excludesSize, bgIndex, sx, y)) {
						continue;
					}
					int32_t gx = sx + cfg->scrollX;
					int32_t tx = gx >> 3;
					int32_t px = gx & 7;
					int32_t entry = readTilemapEntry(mem, cfg, useVramMap, tx, ty);
					int32_t tile = entry & 0x3FF;
					bool hf = (entry & 0x400) != 0;
					bool vf = (entry & 0x800) != 0;
					int32_t pal = (entry >> 12) & 0xF;
					int32_t tpx = hf ? 7 - px : px;
					int32_t tpy = vf ? 7 - py : py;
					int32_t addr = charOff + tile * 32 + tpy * 4 + (tpx >> 1);
					if (addr >= Snapshot_OFF_VRAM + 0x10000) {
						continue;
					}
					int32_t byte = Snapshot_get(mem, addr);
					int32_t ci = (tpx & 1) == 0 ? (byte & 0xF) : (byte >> 4);
					if (ci != 0) {
						row[dx] = bgPal[pal * 16 + ci];
					}
				}
			}
		}
	}
}

int32_t MenuLayers_readSprites(const struct Gen3Mem* mem, const uint32_t objPal[256], struct MenuLayers_Scratch* scratch) {
	int32_t size = 0;
	for (int32_t i = 0; i < 128; ++i) {
		int32_t at = Snapshot_OFF_OAM + i * 8;
		int32_t a0 = (Snapshot_get(mem, at) | (Snapshot_get(mem, at + 1) << 8)) & 0xFFFF;
		int32_t a1 = (Snapshot_get(mem, at + 2) | (Snapshot_get(mem, at + 3) << 8)) & 0xFFFF;
		int32_t a2 = (Snapshot_get(mem, at + 4) | (Snapshot_get(mem, at + 5) << 8)) & 0xFFFF;
		bool affine = ((a0 >> 8) & 1) != 0;
		if (!affine && ((a0 >> 9) & 1) != 0) {
			continue; /* hidden */
		}
		if (((a0 >> 10) & 3) == 2) {
			continue; /* OBJ window mask, not visible pixels */
		}
		if (affine) {
			/* Skip affine sprites whose 2x2 matrix is all-zero (scaled to invisible on GBA hardware). */
			int32_t m = (a1 >> 9) & 0x1F;
			int32_t mOff = Snapshot_OFF_OAM + m * 32;
			int32_t pa = (int16_t) (Snapshot_get(mem, mOff + 6) | (Snapshot_get(mem, mOff + 7) << 8));
			int32_t pb = (int16_t) (Snapshot_get(mem, mOff + 14) | (Snapshot_get(mem, mOff + 15) << 8));
			int32_t pc = (int16_t) (Snapshot_get(mem, mOff + 22) | (Snapshot_get(mem, mOff + 23) << 8));
			int32_t pd = (int16_t) (Snapshot_get(mem, mOff + 30) | (Snapshot_get(mem, mOff + 31) << 8));
			if (pa == 0 && pb == 0 && pc == 0 && pd == 0) {
				continue;
			}
		}
		if (((a0 >> 13) & 1) != 0) {
			continue; /* 8bpp */
		}
		int32_t shape = a0 >> 14;
		int32_t sz = a1 >> 14;
		if (shape == 3) {
			continue;
		}
		int32_t w = OAM_SIZES[shape * 4 + sz] >> 8;
		int32_t h = OAM_SIZES[shape * 4 + sz] & 0xFF;
		int32_t x = a1 & 0x1FF;
		int32_t y = a0 & 0xFF;
		if (x >= 240) {
			x -= 512;
		}
		if (y >= 160) {
			y -= 256;
		}
		if (affine && ((a0 >> 9) & 1) != 0) {
			/* Double-size affine sprite: OAM (x, y) is the top-left of a 2w x 2h bounding box. */
			x += w / 2;
			y += h / 2;
		}
		if (x + w <= 0 || y + h <= 0) {
			continue;
		}
		bool hf = !affine && ((a1 >> 12) & 1) != 0;
		bool vf = !affine && ((a1 >> 13) & 1) != 0;
		int32_t tile = a2 & 0x3FF;
		int32_t pal = (a2 >> 12) & 0xF;
		struct Sprite* s = &scratch->sprites[size];
		Pixels_init(&s->pixels, w, h, scratch->spritePixels + (size_t) size * GameWindows_SPRITE_PIXELS);
		for (int32_t py = 0; py < h; ++py) {
			for (int32_t px = 0; px < w; ++px) {
				int32_t t = tile + (py / 8) * (w / 8) + px / 8;
				int32_t addr = Snapshot_OFF_VRAM + 0x10000 + t * 32 + (py % 8) * 4 + (px % 8) / 2;
				if (addr >= Snapshot_OFF_PALETTE) {
					continue;
				}
				int32_t v = Snapshot_get(mem, addr);
				int32_t c = (px & 1) == 0 ? (v & 0xF) : (v >> 4);
				if (c != 0) {
					s->pixels.argb[(vf ? h - 1 - py : py) * w + (hf ? w - 1 - px : px)] = objPal[pal * 16 + c];
				}
			}
		}
		s->x = x;
		s->y = y;
		s->priority = (a2 >> 10) & 3;
		size++;
	}
	return size;
}

static void blitPixels(const struct Pixels* px, int32_t dstX, int32_t dstY, uint32_t* dst) {
	for (int32_t y = 0; y < px->height; ++y) {
		int32_t dy = dstY + y;
		if (dy < 0 || dy >= MenuLayers_HEIGHT) {
			continue;
		}
		uint32_t* row = dst + (size_t) dy * MenuLayers_WIDTH;
		const uint32_t* src = px->argb + (size_t) y * px->width;
		for (int32_t x = 0; x < px->width; ++x) {
			int32_t dx = dstX + x;
			if (dx >= 0 && dx < MenuLayers_WIDTH && src[x] != 0) {
				row[dx] = src[x];
			}
		}
	}
}

void MenuLayers_compositeScene(const struct Gen3Mem* mem, const struct WindowRelease* release,
                               const struct MenuLayout* layout, uint32_t skipBgMask, bool useVramMap,
                               const struct MenuExcludeRect* excludes, int32_t excludesSize,
                               MenuLayers_SpritePlace* spritePlace, void* spriteContext,
                               struct MenuLayers_Scratch* scratch, uint32_t* dst) {
	uint32_t bgPal[256];
	uint32_t objPal[256];
	MenuLayers_readUnfadedPalette(mem, release, bgPal, objPal);
	for (int32_t i = 0; i < MenuLayers_PIXELS; ++i) {
		dst[i] = bgPal[0];
	}
	struct MenuBgConfig bgs[4];
	for (int32_t bg = 0; bg < 4; ++bg) {
		MenuLayers_readBgConfig(mem, release, bg, &bgs[bg]);
	}
	int32_t spriteCount = MenuLayers_readSprites(mem, objPal, scratch);

	for (int32_t prio = 3; prio >= 0; --prio) {
		for (int32_t bg = 3; bg >= 0; --bg) {
			if ((skipBgMask & (1u << bg)) != 0 || !bgs[bg].visible || bgs[bg].priority != prio) {
				continue;
			}
			MenuLayers_renderBg(mem, &bgs[bg], bgPal, layout, useVramMap, excludes, excludesSize, bg, dst);
		}
		/* Lower OAM index draws on top of higher OAM index. */
		for (int32_t i = spriteCount - 1; i >= 0; --i) {
			const struct Sprite* sp = &scratch->sprites[i];
			if (sp->priority != prio) {
				continue;
			}
			int32_t cx = sp->x + sp->pixels.width / 2;
			int32_t cy = sp->y + sp->pixels.height / 2;
			int32_t dx = MenuLayers_mapX(layout, cx, cy) - sp->pixels.width / 2;
			int32_t dy = sp->y;
			if (spritePlace && !spritePlace(spriteContext, sp, &dx, &dy)) {
				continue;
			}
			blitPixels(&sp->pixels, dx, dy, dst);
		}
	}
}

void MenuLayers_blitWindow(const struct GameWindows* gw, const struct GameWindow* w, int32_t dstX, int32_t dstY,
                           bool skipFill, struct MenuLayers_Scratch* scratch, uint32_t* dst) {
	struct Pixels px = GameWindows_pixels(gw, w, scratch->windowPixels);
	uint32_t fillColor = 0;
	if (skipFill) {
		int32_t fillIdx = GameWindows_fill(gw, w);
		fillColor = fillIdx == 0 ? 0 : GameWindows_color(gw, w->palette * 16 + fillIdx);
	}
	for (int32_t y = 0; y < px.height; ++y) {
		int32_t dy = dstY + y;
		if (dy < 0 || dy >= MenuLayers_HEIGHT) {
			continue;
		}
		uint32_t* row = dst + (size_t) dy * MenuLayers_WIDTH;
		const uint32_t* src = px.argb + (size_t) y * px.width;
		for (int32_t x = 0; x < px.width; ++x) {
			int32_t dx = dstX + x;
			uint32_t c = src[x];
			if (dx >= 0 && dx < MenuLayers_WIDTH && c != 0 && (!skipFill || c != fillColor)) {
				row[dx] = c;
			}
		}
	}
}

void MenuLayers_blitWindowSpans(const struct GameWindows* gw, const struct GameWindow* w, const struct MenuXSpan* spans,
                                int32_t spansSize, int32_t dstY, bool skipFill, struct MenuLayers_Scratch* scratch,
                                uint32_t* dst) {
	struct Pixels px = GameWindows_pixels(gw, w, scratch->windowPixels);
	uint32_t fillColor = 0;
	if (skipFill) {
		int32_t fillIdx = GameWindows_fill(gw, w);
		fillColor = fillIdx == 0 ? 0 : GameWindows_color(gw, w->palette * 16 + fillIdx);
	}
	for (int32_t y = 0; y < px.height; ++y) {
		int32_t dy = dstY + y;
		if (dy < 0 || dy >= MenuLayers_HEIGHT) {
			continue;
		}
		uint32_t* row = dst + (size_t) dy * MenuLayers_WIDTH;
		const uint32_t* src = px.argb + (size_t) y * px.width;
		for (int32_t s = 0; s < spansSize; ++s) {
			const struct MenuXSpan* sp = &spans[s];
			for (int32_t k = 0; k < sp->width; ++k) {
				int32_t sx = sp->srcX + k;
				int32_t dx = sp->dstX + k;
				if (sx < 0 || sx >= px.width || dx < 0 || dx >= MenuLayers_WIDTH) {
					continue;
				}
				uint32_t c = src[sx];
				if (c != 0 && (!skipFill || c != fillColor)) {
					row[dx] = c;
				}
			}
		}
	}
}

void MenuLayers_blitWindowReflow(const struct GameWindows* gw, const struct GameWindow* w, int32_t dstX, int32_t dstY,
                                 int32_t targetW, int32_t maxLines, int32_t pitch, struct MenuLayers_Scratch* scratch,
                                 uint32_t* dst) {
	struct Pixels px = GameWindows_pixels(gw, w, scratch->windowPixels);
	int32_t fillIdx = GameWindows_fill(gw, w);
	uint32_t fillColor = fillIdx == 0 ? 0 : GameWindows_color(gw, w->palette * 16 + fillIdx);
	struct Pixels wrapped = Reflow_render(&scratch->reflow, &px, fillColor, targetW, maxLines, pitch, scratch->reflowPixels);
	blitPixels(&wrapped, dstX, dstY, dst);
}

struct DrawTargetCtx {
	const uint32_t* pixels;
	int32_t surfaceW;
	int32_t surfaceH;
	int32_t scale;
	uint32_t edgeColor;
};

static void drawTargetBlock(void* context, const struct Canvas* canvas) {
	const struct DrawTargetCtx* d = context;
	Canvas_drawColor(canvas, d->edgeColor);
	struct Placement at = BottomFit_place(MenuLayers_WIDTH, MenuLayers_HEIGHT, d->surfaceW, d->surfaceH, d->scale);
	int32_t w = at.right - at.left < MenuLayers_WIDTH ? at.right - at.left : MenuLayers_WIDTH;
	int32_t h = at.bottom - at.top < MenuLayers_HEIGHT ? at.bottom - at.top : MenuLayers_HEIGHT;
	if (w > 0 && h > 0) {
		Canvas_drawBitmap(canvas, d->pixels, MenuLayers_WIDTH, MenuLayers_HEIGHT, 0, 0, w, h, at.left, at.top);
	}
}

void MenuLayers_drawToTarget(const struct BottomTarget* target, const uint32_t* pixels, int32_t surfaceW,
                             int32_t surfaceH, int32_t scale, uint32_t edgeColor) {
	struct DrawTargetCtx ctx = { pixels, surfaceW, surfaceH, scale, edgeColor };
	target->draw(target->self, drawTargetBlock, &ctx);
}
