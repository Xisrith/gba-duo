/* HelpScreen.c: FR/LG L/R Help System rebuilt as a native 213x160 bottom screen. */
#include "menu/HelpScreen.h"

#include "Snapshot.h"

#include <stdlib.h>
#include <string.h>

#define BLACK 0xFF000000u
#define GBA_W 240
#define GBA_H 160
#define W MenuLayers_WIDTH
#define H MenuLayers_HEIGHT

/* FR/LG Help System renders directly on BG0: charBase 3 (0x0600C000), screenBase 15 (0x06007800).
 * We verify screenBase 15 first and fall back to 31 if empty. */
static int32_t detectHelpMapBase(const struct Gen3Mem* mem) {
	int32_t bases[2] = { 15, 31 };
	for (int32_t b = 0; b < 2; ++b) {
		int32_t base = Snapshot_OFF_VRAM + bases[b] * 0x800;
		int32_t nonZero = 0;
		for (int32_t i = 0; i < 30 * 20; ++i) {
			int32_t tx = i % 30;
			int32_t ty = i / 30;
			int32_t off = base + (ty * 32 + tx) * 2;
			int32_t entry = (Snapshot_get(mem, off) | (Snapshot_get(mem, off + 1) << 8)) & 0xFFFF;
			if ((entry & 0x3FF) != 0) {
				nonZero++;
			}
		}
		if (nonZero >= 32) {
			return bases[b];
		}
	}
	return 15;
}

bool HelpScreen_init(struct HelpScreen* s) {
	memset(s, 0, sizeof(*s));
	s->pixels = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	s->fullFrame = calloc(GBA_W * GBA_H, sizeof(uint32_t));
	bool okScratch = MenuLayers_Scratch_init(&s->scratch);
	if (!s->pixels || !s->fullFrame || !okScratch) {
		HelpScreen_free(s);
		return false;
	}
	return true;
}

void HelpScreen_free(struct HelpScreen* s) {
	free(s->pixels);
	free(s->fullFrame);
	MenuLayers_Scratch_free(&s->scratch);
	s->pixels = NULL;
	s->fullFrame = NULL;
}

void HelpScreen_restart(struct HelpScreen* s) {
	s->active = false;
	if (s->pixels) {
		memset(s->pixels, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
}

/* Decodes FR/LG Help System's BG0 (240x160) from VRAM + live palette RAM into dst (240x160 ARGB). */
static void decodeHelpBg0(const struct Gen3Mem* mem, uint32_t bgPal[256], uint32_t* dst) {
	int32_t mapBase = detectHelpMapBase(mem);
	int32_t mapOff = Snapshot_OFF_VRAM + mapBase * 0x800;
	int32_t charOff = Snapshot_OFF_VRAM + 3 * 0x4000;
	uint32_t backdrop = bgPal[0];
	for (int32_t i = 0; i < GBA_W * GBA_H; ++i) {
		dst[i] = backdrop;
	}
	for (int32_t ty = 0; ty < 20; ++ty) {
		for (int32_t tx = 0; tx < 30; ++tx) {
			int32_t off = mapOff + (ty * 32 + tx) * 2;
			int32_t entry = (Snapshot_get(mem, off) | (Snapshot_get(mem, off + 1) << 8)) & 0xFFFF;
			int32_t tile = entry & 0x3FF;
			bool hf = (entry & 0x400) != 0;
			bool vf = (entry & 0x800) != 0;
			int32_t pal = (entry >> 12) & 0xF;
			int32_t tOff = charOff + tile * 32;
			for (int32_t py = 0; py < 8; ++py) {
				int32_t tpy = vf ? 7 - py : py;
				uint32_t* row = dst + (size_t) (ty * 8 + py) * GBA_W + tx * 8;
				for (int32_t px = 0; px < 8; ++px) {
					int32_t tpx = hf ? 7 - px : px;
					int32_t addr = tOff + tpy * 4 + (tpx >> 1);
					if (addr >= Snapshot_OFF_VRAM + 0x10000) {
						continue;
					}
					int32_t v = Snapshot_get(mem, addr);
					int32_t ci = (tpx & 1) == 0 ? (v & 0xF) : (v >> 4);
					if (ci != 0) {
						row[px] = bgPal[pal * 16 + ci];
					}
				}
			}
		}
	}
}

/* Finds the dominant background color in rows [y0, y1), columns [x0, x1) of the 240x160 decoded frame. */
static uint32_t dominantColor(const uint32_t* frame, int32_t x0, int32_t x1, int32_t y0, int32_t y1) {
	uint32_t colors[16];
	int32_t counts[16];
	int32_t n = 0;
	for (int32_t y = y0; y < y1; ++y) {
		const uint32_t* row = frame + (size_t) y * GBA_W;
		for (int32_t x = x0; x < x1; ++x) {
			uint32_t c = row[x];
			int32_t found = -1;
			for (int32_t k = 0; k < n; ++k) {
				if (colors[k] == c) {
					found = k;
					break;
				}
			}
			if (found >= 0) {
				counts[found]++;
			} else if (n < 16) {
				colors[n] = c;
				counts[n] = 1;
				n++;
			}
		}
	}
	int32_t best = 0;
	for (int32_t k = 1; k < n; ++k) {
		if (counts[k] > counts[best]) {
			best = k;
		}
	}
	return n > 0 ? colors[best] : BLACK;
}

/* Detects the horizontal inner bounds [outL, outR) of a panel with color `panelBg` on rows [y0, y1). */
static void findPanelXBounds(const uint32_t* frame, int32_t y0, int32_t y1, uint32_t panelBg, int32_t* outL,
                             int32_t* outR) {
	int32_t midY = (y0 + y1) / 2;
	const uint32_t* row = frame + (size_t) midY * GBA_W;
	int32_t l = 0;
	while (l < GBA_W && row[l] != panelBg) {
		l++;
	}
	int32_t r = GBA_W;
	while (r > l && row[r - 1] != panelBg) {
		r--;
	}
	if (r - l < 32) {
		l = 8;
		r = GBA_W - 8;
	}
	*outL = l;
	*outR = r;
}

/* Copies a horizontal band [y0, y1) from 240px frame into 213px dst:
 * - fills [0, W) with outerBg
 * - fills [dstBoxL, dstBoxR) with innerBg
 * - if content fits inside [dstBoxL+padX, dstBoxR-padX), copies shifted cleanly;
 *   otherwise reflows with Reflow_render starting at the first printed row so lines are never sliced! */
static void adaptBodyRegion(struct HelpScreen* s, int32_t y0, int32_t y1, int32_t srcX0, int32_t srcX1, int32_t dstBoxL,
                            int32_t dstBoxR, int32_t padX, uint32_t outerBg, uint32_t innerBg, int32_t pitch) {
	int32_t srcW = srcX1 - srcX0;
	int32_t availW = (dstBoxR - dstBoxL) - 2 * padX;

	for (int32_t y = y0; y < y1; ++y) {
		uint32_t* row = s->pixels + (size_t) y * W;
		for (int32_t x = 0; x < W; ++x) {
			row[x] = (x >= dstBoxL && x < dstBoxR) ? innerBg : outerBg;
		}
	}

	/* Identify horizontal rule rows (uniform wide bars, e.g. bottom divider) so they don't trigger paragraph reflow. */
	bool isRule[GBA_H];
	uint32_t ruleColor[GBA_H];
	memset(isRule, 0, sizeof(isRule));
	for (int32_t y = y0; y < y1; ++y) {
		const uint32_t* row = s->fullFrame + (size_t) y * GBA_W + srcX0;
		int32_t nonBg = 0;
		uint32_t c = row[8];
		int32_t match = 0;
		for (int32_t x = 0; x < srcW; ++x) {
			if (row[x] != innerBg) {
				nonBg++;
				if (row[x] == c) {
					match++;
				}
			}
		}
		if (c != innerBg && nonBg >= srcW - 24 && match * 5 >= nonBg * 4) {
			isRule[y] = true;
			ruleColor[y] = c;
		}
	}

	/* Find bounding box of printed (non-innerBg, non-rule) pixels inside [srcX0, srcX1) x [y0, y1). */
	int32_t firstX = srcW;
	int32_t lastX = -1;
	int32_t maxRowSpan = 0;
	for (int32_t y = y0; y < y1; ++y) {
		if (isRule[y]) {
			uint32_t* dstRow = s->pixels + (size_t) y * W;
			for (int32_t x = dstBoxL + padX; x < dstBoxR - padX; ++x) {
				dstRow[x] = ruleColor[y];
			}
			continue;
		}
		const uint32_t* row = s->fullFrame + (size_t) y * GBA_W + srcX0;
		int32_t rFirst = srcW, rLast = -1;
		for (int32_t x = 0; x < srcW; ++x) {
			if (row[x] != innerBg) {
				if (x < firstX) {
					firstX = x;
				}
				if (x > lastX) {
					lastX = x;
				}
				if (x < rFirst) {
					rFirst = x;
				}
				if (x > rLast) {
					rLast = x;
				}
			}
		}
		if (rLast >= rFirst && (rLast - rFirst + 1) > maxRowSpan) {
			maxRowSpan = rLast - rFirst + 1;
		}
	}
	if (lastX < firstX) {
		return; /* empty region */
	}

	int32_t contentW = lastX - firstX + 1;
	int32_t dstX0 = dstBoxL + padX;
	if (contentW <= availW || maxRowSpan <= availW) {
		/* Fits without reflow: preserve exact original line breaks and cursor alignment. */
		int32_t shiftBase = contentW <= availW ? firstX : firstX + (contentW - availW) / 2;
		for (int32_t y = y0; y < y1; ++y) {
			if (isRule[y]) {
				continue;
			}
			const uint32_t* srcRow = s->fullFrame + (size_t) y * GBA_W + srcX0;
			uint32_t* dstRow = s->pixels + (size_t) y * W;
			for (int32_t x = firstX; x <= lastX; ++x) {
				uint32_t c = srcRow[x];
				if (c != innerBg) {
					int32_t dx = dstX0 + (x - shiftBase);
					if (dx >= dstBoxL && dx < dstBoxR) {
						dstRow[dx] = c;
					}
				}
			}
		}
		return;
	}

	/* Too wide: detect actual text line bands (separated by empty rows of innerBg) so we never slice glyphs
	 * regardless of whether Help System uses 14px, 15px, or 16px line spacing, then word-wrap into availW. */
	int32_t lineTop[16];
	int32_t lineBot[16];
	int32_t lineCount = 0;
	int32_t y = y0;
	while (y < y1 && lineCount < 16) {
		if (isRule[y]) {
			y++;
			continue;
		}
		bool any = false;
		const uint32_t* row = s->fullFrame + (size_t) y * GBA_W + srcX0;
		for (int32_t x = 0; x < srcW; ++x) {
			if (row[x] != innerBg) {
				any = true;
				break;
			}
		}
		if (!any) {
			y++;
			continue;
		}
		int32_t top = y;
		while (y < y1 && !isRule[y]) {
			bool rowAny = false;
			const uint32_t* r = s->fullFrame + (size_t) y * GBA_W + srcX0;
			for (int32_t x = 0; x < srcW; ++x) {
				if (r[x] != innerBg) {
					rowAny = true;
					break;
				}
			}
			if (!rowAny) {
				break;
			}
			y++;
		}
		lineTop[lineCount] = top;
		lineBot[lineCount] = y;
		lineCount++;
	}
	if (lineCount == 0) {
		return;
	}
	/* Pack each detected line into a uniform `pitch`-tall band in scratch->windowPixels for Reflow_render. */
	int32_t maxLineH = 0;
	for (int32_t i = 0; i < lineCount; ++i) {
		int32_t lh = lineBot[i] - lineTop[i];
		if (lh > maxLineH) {
			maxLineH = lh;
		}
	}
	int32_t usePitch = maxLineH + 2;
	if (usePitch < 14) {
		usePitch = 14;
	}
	if (usePitch > pitch) {
		usePitch = pitch;
	}
	int32_t packedH = lineCount * usePitch;
	if (packedH * srcW > GameWindows_MAX_PIXELS) {
		lineCount = GameWindows_MAX_PIXELS / (srcW * usePitch);
		packedH = lineCount * usePitch;
	}
	struct Pixels region;
	region.width = srcW;
	region.height = packedH;
	region.argb = s->scratch.windowPixels;
	for (int32_t i = 0; i < srcW * packedH; ++i) {
		region.argb[i] = innerBg;
	}
	for (int32_t i = 0; i < lineCount; ++i) {
		int32_t lh = lineBot[i] - lineTop[i];
		if (lh > usePitch) {
			lh = usePitch;
		}
		for (int32_t r = 0; r < lh; ++r) {
			memcpy(region.argb + (size_t) (i * usePitch + r) * srcW,
			       s->fullFrame + (size_t) (lineTop[i] + r) * GBA_W + srcX0, (size_t) srcW * sizeof(uint32_t));
		}
	}
	int32_t refY0 = lineTop[0];
	int32_t maxLines = (y1 - refY0) / usePitch;
	if (maxLines < 1) {
		maxLines = 1;
	}
	struct Pixels wrapped =
	    Reflow_render(&s->scratch.reflow, &region, innerBg, availW, maxLines, usePitch, s->scratch.reflowPixels);
	for (int32_t ry = 0; ry < wrapped.height && refY0 + ry < y1; ++ry) {
		const uint32_t* srcRow = wrapped.argb + (size_t) ry * wrapped.width;
		uint32_t* dstRow = s->pixels + (size_t) (refY0 + ry) * W;
		for (int32_t x = 0; x < wrapped.width; ++x) {
			uint32_t c = srcRow[x];
			if (c != 0 && c != innerBg) {
				int32_t dx = dstX0 + x;
				if (dx >= dstBoxL && dx < dstBoxR) {
					dstRow[dx] = c;
				}
			}
		}
	}
}

void HelpScreen_build(struct HelpScreen* s, const struct Gen3Mem* snapshot) {
	uint32_t bgPal[256];
	uint32_t objPal[256];
	MenuLayers_readLivePalette(snapshot, bgPal, objPal);
	decodeHelpBg0(snapshot, bgPal, s->fullFrame);

	/* 1. Top header bar (rows 0..15):
	 * Left side ("HELP" at x=8..48) -> src 8..80 -> dst 4..76 (with header bg fill at 0..3).
	 * Right side (button hints at x=128..232) -> src 103..232 -> dst 76..205 (with header bg fill at 205..212). */
	for (int32_t y = 0; y < 16; ++y) {
		const uint32_t* src = s->fullFrame + (size_t) y * GBA_W;
		uint32_t* dst = s->pixels + (size_t) y * W;
		uint32_t hdrBg = src[80];
		for (int32_t x = 0; x < 4; ++x) {
			dst[x] = hdrBg;
		}
		memcpy(dst + 4, src + 8, 72 * sizeof(uint32_t));
		memcpy(dst + 76, src + 103, 129 * sizeof(uint32_t));
		for (int32_t x = 205; x < W; ++x) {
			dst[x] = hdrBg;
		}
	}

	/* 2. Detect whether there is a distinct bottom description panel (e.g., white box at rows 112..151). */
	uint32_t upperBg = dominantColor(s->fullFrame, 16, 224, 24, 104);
	uint32_t lowerBg = dominantColor(s->fullFrame, 16, 224, 120, 148);
	int32_t bodyTop = 16;
	/* Copy rows 16..19 divider line directly if it's a uniform horizontal rule (all same color across middle). */
	while (bodyTop < 22) {
		uint32_t c = s->fullFrame[(size_t) bodyTop * GBA_W + 120];
		bool uniform = true;
		for (int32_t x = 24; x < 216; ++x) {
			if (s->fullFrame[(size_t) bodyTop * GBA_W + x] != c) {
				uniform = false;
				break;
			}
		}
		if (!uniform) {
			break;
		}
		uint32_t* dst = s->pixels + (size_t) bodyTop * W;
		for (int32_t x = 0; x < W; ++x) {
			dst[x] = c;
		}
		bodyTop++;
	}

	if (lowerBg != upperBg) {
		/* Find exact vertical bounds [boxTop, boxBot) of the lower panel. */
		int32_t boxTop = 112;
		for (int32_t y = 80; y < 130; ++y) {
			if (s->fullFrame[(size_t) y * GBA_W + 120] == lowerBg &&
			    s->fullFrame[(size_t) y * GBA_W + 40] == lowerBg) {
				boxTop = y;
				break;
			}
		}
		int32_t boxBot = 152;
		for (int32_t y = GBA_H - 1; y > boxTop; --y) {
			if (s->fullFrame[(size_t) y * GBA_W + 120] == lowerBg &&
			    s->fullFrame[(size_t) y * GBA_W + 40] == lowerBg) {
				boxBot = y + 1;
				break;
			}
		}
		int32_t boxSrcL, boxSrcR;
		findPanelXBounds(s->fullFrame, boxTop, boxBot, lowerBg, &boxSrcL, &boxSrcR);
		/* Upper list area: [bodyTop, boxTop) */
		adaptBodyRegion(s, bodyTop, boxTop, 8, 232, 0, W, 4, upperBg, upperBg, 16);
		/* Lower description box: [boxTop, boxBot), white box at [4, W-4) */
		adaptBodyRegion(s, boxTop, boxBot, boxSrcL, boxSrcR, 4, W - 4, 4, upperBg, lowerBg, 16);
		/* Bottom margin below box: [boxBot, H) */
		for (int32_t y = boxBot; y < H; ++y) {
			uint32_t* dst = s->pixels + (size_t) y * W;
			for (int32_t x = 0; x < W; ++x) {
				dst[x] = upperBg;
			}
		}
	} else {
		/* Full-body help text (greeting or topic detail): [bodyTop, H) */
		adaptBodyRegion(s, bodyTop, H, 8, 232, 0, W, 4, upperBg, upperBg, 16);
	}
}

bool HelpScreen_render(struct HelpScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                       const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                       bool redraw) {
	bool help = buffer ? Gen3Battle_helpActive(battle, buffer) : s->active;
	if (!help) {
		s->active = false;
		return false;
	}
	s->active = true;
	if (buffer) {
		HelpScreen_build(s, buffer);
	} else if (!redraw) {
		return true;
	}
	MenuLayers_drawToTarget(target, s->pixels, surfaceW, surfaceH, scale, BLACK);
	return true;
}
