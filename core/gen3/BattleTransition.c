/* BattleTransition.c: bottom-screen battle transition fade and themed procedural wipes (GBA pixel grid). */
#include "BattleTransition.h"

#include "Canvas.h"
#include "Snapshot.h"

#include <string.h>

#define TASKS 16
#define TASK_SIZE 0x28
#define BLACK 0xFF000000u

static int32_t u8(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 ? 0 : Snapshot_get(b, it) & 0xFF;
}

static int32_t s16(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	if (it < 0 || it + 1 >= Snapshot_BYTES) {
		return 0;
	}
	return (int16_t) (uint16_t) (Snapshot_get(b, it) | (Snapshot_get(b, it + 1) << 8));
}

static uint32_t u32(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	if (it < 0 || it + 3 >= Snapshot_BYTES) {
		return 0;
	}
	return (uint32_t) Snapshot_get(b, it) | ((uint32_t) Snapshot_get(b, it + 1) << 8) |
	       ((uint32_t) Snapshot_get(b, it + 2) << 16) | ((uint32_t) Snapshot_get(b, it + 3) << 24);
}

void BattleTransition_init(struct BattleTransition* t) {
	memset(t, 0, sizeof(*t));
	t->stage = BattleTransition_IDLE;
}

struct BattleTransition_Probe BattleTransition_probe(const struct Gen3BattleTransition* config,
                                                     const struct Gen3Mem* snapshot) {
	struct BattleTransition_Probe out = { false, 0, false };
	if (!config || !snapshot) {
		return out;
	}
	out.trainer = (u32(snapshot, config->battleTypeFlags) & BattleTransition_FLAG_TRAINER) != 0;
	for (int32_t i = 0; i < TASKS; ++i) {
		int64_t base = config->tasks + (int64_t) i * TASK_SIZE;
		if (u8(snapshot, base + 4) == 0) {
			continue;
		}
		if ((int64_t) u32(snapshot, base) == config->transitionTask) {
			int32_t state = s16(snapshot, base + 8);
			out.active = true;
			out.phase = state >= 2 ? 2 : 1;
			return out;
		}
	}
	return out;
}

void BattleTransition_step(struct BattleTransition* t, const struct Gen3BattleTransition* config,
                           const struct Gen3Mem* snapshot, bool hasBattleState) {
	if (!config) {
		BattleTransition_init(t);
		return;
	}
	if (!snapshot) {
		return;
	}
	struct BattleTransition_Probe probe = BattleTransition_probe(config, snapshot);
	switch (t->stage) {
	case BattleTransition_IDLE:
		if (probe.active && !hasBattleState) {
			t->stage = BattleTransition_OUT;
			t->frame = 0;
			t->phase = probe.phase;
			t->phase2Frame = 0;
			t->blackFrames = 0;
			t->inFrame = 0;
			t->trainer = probe.trainer;
		}
		break;
	case BattleTransition_OUT:
		if (probe.active) {
			if (probe.trainer) {
				t->trainer = true;
			}
			t->frame++;
			if (probe.phase >= 2) {
				if (t->phase < 2) {
					t->phase = 2;
					t->phase2Frame = 0;
				} else if (t->phase2Frame < BattleTransition_OUT_FRAMES) {
					t->phase2Frame++;
				}
			}
		} else if (hasBattleState) {
			t->stage = BattleTransition_IN;
			t->inFrame = 0;
		} else {
			t->stage = BattleTransition_BLACK;
			t->blackFrames = 0;
		}
		break;
	case BattleTransition_BLACK:
		if (hasBattleState) {
			t->stage = BattleTransition_IN;
			t->inFrame = 0;
		} else if (probe.active) {
			t->stage = BattleTransition_OUT;
			t->phase = probe.phase;
		} else {
			t->blackFrames++;
			if (t->blackFrames >= BattleTransition_BLACK_MAX) {
				BattleTransition_init(t);
			}
		}
		break;
	case BattleTransition_IN:
		if (!hasBattleState) {
			BattleTransition_init(t);
		} else {
			t->inFrame++;
			if (t->inFrame >= BattleTransition_IN_FRAMES) {
				BattleTransition_init(t);
			}
		}
		break;
	}
}

/* Wild battle Phase 2 wipe: alternating 8px-tall horizontal GBA-tile blinds from left/right edges + fade to black. */
static void paintWildWipe(const struct Canvas* canvas, int32_t progress) {
	int32_t w = canvas->width;
	int32_t h = canvas->height;
	if (progress >= BattleTransition_OUT_FRAMES) {
		Canvas_drawColor(canvas, BLACK);
		return;
	}
	/* Smoothly darken the uncovered area across the second half of Phase 2 so it meets 100% black cleanly. */
	if (progress > BattleTransition_OUT_FRAMES / 2) {
		int32_t half = BattleTransition_OUT_FRAMES - BattleTransition_OUT_FRAMES / 2;
		int32_t level = (progress - BattleTransition_OUT_FRAMES / 2) * MenuFade_FULL / half;
		if (level > MenuFade_FULL) {
			level = MenuFade_FULL;
		}
		struct MenuFade fade = { level, false };
		MenuFade_paint(&fade, canvas);
	}
	/* 8px-tall horizontal bands (matching GBA tile height), alternating left->right and right->left, staggered. */
	const int32_t span = BattleTransition_OUT_FRAMES - 6;
	for (int32_t y = 0; y < h; ++y) {
		int32_t band = y / 8;
		int32_t delay = (band & 3) * 2;
		int32_t local = progress - delay;
		if (local <= 0) {
			continue;
		}
		int32_t wipe = local >= span ? w : (w * local) / span;
		uint32_t* row = canvas->pixels + (size_t) y * (size_t) w;
		if ((band & 1) == 0) {
			for (int32_t x = 0; x < wipe; ++x) {
				row[x] = BLACK;
			}
		} else {
			int32_t start = w - wipe;
			for (int32_t x = start; x < w; ++x) {
				row[x] = BLACK;
			}
		}
	}
}

/* Trainer battle Phase 2 wipe: top/bottom black horizontal bars + expanding Poké Ball silhouette on the GBA grid. */
static void paintTrainerWipe(const struct Canvas* canvas, int32_t progress) {
	int32_t w = canvas->width;
	int32_t h = canvas->height;
	if (progress >= BattleTransition_OUT_FRAMES) {
		Canvas_drawColor(canvas, BLACK);
		return;
	}
	/* Gentle fade-to-black on the uncovered background during the final third so everything closes cleanly. */
	int32_t fadeStart = (BattleTransition_OUT_FRAMES * 2) / 3;
	if (progress > fadeStart) {
		int32_t denom = BattleTransition_OUT_FRAMES - fadeStart;
		int32_t level = (progress - fadeStart) * MenuFade_FULL / denom;
		if (level > MenuFade_FULL) {
			level = MenuFade_FULL;
		}
		struct MenuFade fade = { level, false };
		MenuFade_paint(&fade, canvas);
	}
	/* Top and bottom horizontal black bars closing inward (cinematic letterbox into full close). */
	int32_t barH;
	if (progress <= 16) {
		barH = (h / 6) * progress / 16;
	} else {
		int32_t base = h / 6;
		barH = base + ((h / 2 + 1 - base) * (progress - 16)) / (BattleTransition_OUT_FRAMES - 16);
	}
	if (barH > h / 2 + 1) {
		barH = h / 2 + 1;
	}

	/* Expanding Poké Ball silhouette centered on the canvas. */
	int32_t cx = w / 2;
	int32_t cy = h / 2;
	/* Corner radius ~ sqrt((w/2)^2 + (h/2)^2); for 213x160 that is ~133, so 148 covers the full canvas. */
	int32_t maxR = (w > h ? w : h) * 7 / 10;
	int32_t r = (maxR * progress) / (BattleTransition_OUT_FRAMES - 4);
	if (r > maxR) {
		r = maxR;
	}
	int32_t r2 = r * r;

	/* Poké Ball horizontal band and center button ring close smoothly to 0 in the last 8 frames. */
	int32_t closeStart = BattleTransition_OUT_FRAMES - 10;
	int32_t openness = progress <= closeStart ? 10 : (BattleTransition_OUT_FRAMES - progress);
	if (openness < 0) {
		openness = 0;
	}
	int32_t slotH = (r * openness) / 90;
	int32_t ringR = (r * 3 * openness) / 100;
	int32_t dotR = (r * 3) / 20;
	if (dotR > ringR) {
		dotR = ringR;
	}
	int32_t ringR2 = ringR * ringR;
	int32_t dotR2 = dotR * dotR;

	for (int32_t y = 0; y < h; ++y) {
		uint32_t* row = canvas->pixels + (size_t) y * (size_t) w;
		if (y < barH || y >= h - barH) {
			for (int32_t x = 0; x < w; ++x) {
				row[x] = BLACK;
			}
			continue;
		}
		int32_t dy = y - cy;
		int32_t absDy = dy < 0 ? -dy : dy;
		int32_t dy2 = dy * dy;
		if (dy2 > r2) {
			continue;
		}
		for (int32_t x = 0; x < w; ++x) {
			int32_t dx = x - cx;
			int32_t d2 = dx * dx + dy2;
			if (d2 > r2) {
				continue;
			}
			/* Inside Poké Ball: center dot is black; upper/lower hemispheres outside divider slot & ring are black. */
			if (d2 <= dotR2 || (absDy > slotH && d2 > ringR2)) {
				row[x] = BLACK;
			}
		}
	}
}

void BattleTransition_paint(const struct BattleTransition* t, const struct Canvas* canvas) {
	if (!t || !canvas || !canvas->pixels || canvas->width <= 0 || canvas->height <= 0) {
		return;
	}
	if (t->stage == BattleTransition_BLACK) {
		Canvas_drawColor(canvas, BLACK);
		return;
	}
	if (t->stage != BattleTransition_OUT) {
		return;
	}
	if (t->phase < 2) {
		/* Phase 1 (GBA screen flash/blink): subtle dark pulse synced to a 16-frame cycle (level 0..6). */
		int32_t cycle = t->frame & 15;
		int32_t tri = cycle < 8 ? cycle : 16 - cycle;
		int32_t level = (tri * 6) / 8;
		if (level > 0) {
			struct MenuFade fade = { level, false };
			MenuFade_paint(&fade, canvas);
		}
		return;
	}
	if (t->trainer) {
		paintTrainerWipe(canvas, t->phase2Frame);
	} else {
		paintWildWipe(canvas, t->phase2Frame);
	}
}

struct MenuFade BattleTransition_fadeIn(const struct BattleTransition* t) {
	if (!t || t->stage != BattleTransition_IN) {
		return MenuFade_CLEAR;
	}
	int32_t remaining = BattleTransition_IN_FRAMES - t->inFrame;
	if (remaining <= 0) {
		return MenuFade_CLEAR;
	}
	int32_t level = (remaining * MenuFade_FULL + BattleTransition_IN_FRAMES - 1) / BattleTransition_IN_FRAMES;
	if (level > MenuFade_FULL) {
		level = MenuFade_FULL;
	}
	return (struct MenuFade) { level, false };
}
