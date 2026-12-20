/* GameWindows.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/GameWindows.kt (the comments on the
 * types and functions are in GameWindows.h). */
#include "popup/GameWindows.h"

#include "Snapshot.h"

#include <string.h>

const struct WindowRelease WindowRelease_FRLG = { .windows = 0x020204B4, .bgConfigs = 0x030008D0, .bgConfigs2 = 0x030008E8, .unfaded = 0x020371F8 };
const struct WindowRelease WindowRelease_EMERALD = { .windows = 0x02020004, .bgConfigs = 0x030008E0, .bgConfigs2 = 0x030008F8, .unfaded = 0x02037714 };

const struct WindowRelease* WindowRelease_of(const char* gameName) {
	if (strcmp(gameName, "FireRed 1.1") == 0 || strcmp(gameName, "LeafGreen 1.1") == 0) {
		return &WindowRelease_FRLG;
	}
	if (strcmp(gameName, "Emerald") == 0) {
		return &WindowRelease_EMERALD;
	}
	return NULL;
}

bool GameWindow_equals(const struct GameWindow* a, const struct GameWindow* b) {
	return a->id == b->id && a->bg == b->bg && a->left == b->left && a->top == b->top && a->width == b->width &&
	       a->height == b->height && a->palette == b->palette && a->baseBlock == b->baseBlock && a->data == b->data;
}

void Pixels_init(struct Pixels* p, int32_t width, int32_t height, uint32_t* argb) {
	p->width = width;
	p->height = height;
	p->argb = argb;
	for (int32_t i = 0; i < width * height; ++i) {
		argb[i] = 0;
	}
}

/* ---- the companion's private constants (here before their use) ---- */

/** The game's screen in tiles across. */
#define SCREEN_TILES 30
#define WINDOW_SIZE 12
#define OBJ_TILES 0x10000

/** OAM sizes by shape * 4 + size: width shl 8 or height. */
static const int32_t SIZES[] = {
	8 << 8 | 8, 16 << 8 | 16, 32 << 8 | 32, 64 << 8 | 64,
	16 << 8 | 8, 32 << 8 | 8, 32 << 8 | 16, 64 << 8 | 32,
	8 << 8 | 16, 8 << 8 | 32, 16 << 8 | 32, 32 << 8 | 64,
};

/* ---- GameWindows ---- */

/* C: the ByteBuffer's limit, the slot's size. */
#define LIMIT Snapshot_BYTES

static int32_t u8(const struct GameWindows* g, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 ? 0 : Snapshot_get(g->b, it) & 0xFF;
}

static int32_t u16(const struct GameWindows* g, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 || it + 1 >= LIMIT ? 0 : (Snapshot_get(g->b, it) | Snapshot_get(g->b, it + 1) << 8) & 0xFFFF;
}

static int64_t u32(const struct GameWindows* g, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	if (it < 0 || it + 3 >= LIMIT) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(g->b, it) | (uint32_t) Snapshot_get(g->b, it + 1) << 8 |
	                  (uint32_t) Snapshot_get(g->b, it + 2) << 16 | (uint32_t) Snapshot_get(g->b, it + 3) << 24);
}

/* b.get(at).toInt() and 0xFF, and b.getShort(at).toInt() and 0xFFFF, at a slot offset. */
static int32_t get(const struct GameWindows* g, int32_t at) {
	return Snapshot_get(g->b, at) & 0xFF;
}

static int32_t getShort(const struct GameWindows* g, int32_t at) {
	return (Snapshot_get(g->b, at) | Snapshot_get(g->b, at + 1) << 8) & 0xFFFF;
}

static int32_t baseTile(const struct GameWindows* g, int32_t bg);
static int64_t tilemap(const struct GameWindows* g, int32_t bg);

void GameWindows_init(struct GameWindows* g, const struct WindowRelease* release, const struct Gen3Mem* snapshot) {
	g->release = release;
	g->b = snapshot;
	// all
	g->allSize = 0;
	for (int32_t i = 0; i < GameWindows_MAX_WINDOWS; ++i) {
		int64_t a = release->windows + i * WINDOW_SIZE;
		int32_t bg = u8(g, a);
		int32_t w = u8(g, a + 3);
		int32_t h = u8(g, a + 4);
		if (bg > 3 || w == 0 || h == 0) {
			continue;
		}
		if (w > GameWindows_MAX_TILES || h > GameWindows_MAX_TILES) {
			continue; /* C: left out (GameWindows.h) */
		}
		struct GameWindow* out = &g->all[g->allSize++];
		out->id = i;
		out->bg = bg;
		out->left = u8(g, a + 1);
		out->top = u8(g, a + 2);
		out->width = w;
		out->height = h;
		out->palette = u8(g, a + 5);
		out->baseBlock = u16(g, a + 6);
		out->data = u32(g, a + 8);
	}
	// shown
	g->shownSize = 0;
	for (int32_t i = 0; i < g->allSize; ++i) {
		const struct GameWindow* w = &g->all[i];
		int64_t map = tilemap(g, w->bg);
		if (map != 0 && (u16(g, map + ((w->top * 32 + w->left) * 2)) & 0x3FF) == ((w->baseBlock + baseTile(g, w->bg)) & 0x3FF)) {
			g->shown[g->shownSize++] = *w;
		}
	}
}

int32_t GameWindows_priority(const struct GameWindows* g, int32_t bg) {
	return (u16(g, g->release->bgConfigs + bg * 4) >> 4) & 3;
}

static int32_t charBase(const struct GameWindows* g, int32_t bg) {
	return (u16(g, g->release->bgConfigs + bg * 4) >> 8) & 3;
}

static int32_t baseTile(const struct GameWindows* g, int32_t bg) {
	return (int32_t) (u32(g, g->release->bgConfigs2 + bg * 16) & 0x3FF);
}

static int64_t tilemap(const struct GameWindows* g, int32_t bg) {
	return u32(g, g->release->bgConfigs2 + bg * 16 + 4);
}

uint32_t GameWindows_color(const struct GameWindows* g, int32_t index) {
	return GameWindows_rgb(u16(g, g->release->unfaded + index * 2));
}

int32_t GameWindows_index(const struct GameWindows* g, const struct GameWindow* w, int32_t x, int32_t y) {
	int32_t tile = (y / 8) * w->width + x / 8;
	int32_t v = u8(g, w->data + tile * 32 + (y % 8) * 4 + (x % 8) / 2);
	return x % 2 == 0 ? v & 0xF : v >> 4;
}

struct Pixels GameWindows_pixels(const struct GameWindows* g, const struct GameWindow* w, uint32_t* argb) {
	struct Pixels out;
	Pixels_init(&out, w->width * 8, w->height * 8, argb);
	uint32_t pal[16];
	for (int32_t it = 0; it < 16; ++it) {
		pal[it] = it == 0 ? 0 : GameWindows_color(g, w->palette * 16 + it);
	}
	for (int32_t y = 0; y < out.height; ++y) {
		for (int32_t x = 0; x < out.width; ++x) {
			out.argb[y * out.width + x] = pal[GameWindows_index(g, w, x, y)];
		}
	}
	return out;
}

int32_t GameWindows_fill(const struct GameWindows* g, const struct GameWindow* w) {
	int32_t count[16] = { 0 };
	for (int32_t y = 0; y < w->height * 8; ++y) {
		for (int32_t x = 0; x < w->width * 8; ++x) {
			count[GameWindows_index(g, w, x, y)]++;
		}
	}
	/* count.indices.maxByOrNull { count[it] } ?: 0: the first of the largest */
	int32_t best = 0;
	for (int32_t it = 1; it < 16; ++it) {
		if (count[it] > count[best]) {
			best = it;
		}
	}
	return best;
}

int32_t GameWindows_printed(const struct GameWindows* g, const struct GameWindow* w) {
	int32_t fill = GameWindows_fill(g, w);
	int32_t n = 0;
	for (int32_t y = 0; y < w->height * 8; ++y) {
		for (int32_t x = 0; x < w->width * 8; ++x) {
			int32_t i = GameWindows_index(g, w, x, y);
			if (i != fill && i != 0) {
				n++;
			}
		}
	}
	return n;
}

int32_t GameWindows_usedWidth(const struct GameWindows* g, const struct GameWindow* w) {
	int32_t fill = GameWindows_fill(g, w);
	int32_t first = -1;
	int32_t last = -1;
	for (int32_t x = 0; x < w->width * 8; ++x) {
		bool any = false;
		for (int32_t y = 0; y < w->height * 8; ++y) {
			if (GameWindows_index(g, w, x, y) != fill) {
				any = true;
				break;
			}
		}
		if (any) {
			if (first < 0) {
				first = x;
			}
			last = x;
		}
	}
	if (last < 0) {
		return w->width * 8;
	}
	int32_t used = last + 1 + first;
	return w->width * 8 < used ? w->width * 8 : used; /* minOf */
}

/* frame's local function entry(tx, ty) */
static int32_t entry(const struct GameWindows* g, int64_t map, int32_t tx, int32_t ty) {
	return tx < 0 || tx >= 32 || ty < 0 || ty >= 32 ? 0 : u16(g, map + (ty * 32 + tx) * 2);
}

/* t.argb.all { it == 0 } */
static bool empty(const uint32_t* argb) {
	for (int32_t i = 0; i < 64; ++i) {
		if (argb[i] != 0) {
			return false;
		}
	}
	return true;
}

bool GameWindows_frame(const struct GameWindows* g, const struct GameWindow* w, struct Frame* out) {
	int64_t map = tilemap(g, w->bg);
	if (map == 0 || w->left == 0 || w->top == 0) {
		return false;
	}
	int32_t l = w->left - 1;
	int32_t t = w->top - 1;
	int32_t r = w->left + w->width;
	int32_t bt = w->top + w->height;
	int32_t entries[8] = {
		entry(g, map, l, t), entry(g, map, w->left, t), entry(g, map, r, t),
		entry(g, map, l, w->top), entry(g, map, r, w->top),
		entry(g, map, l, bt), entry(g, map, w->left, bt), entry(g, map, r, bt),
	};
	for (int32_t k = 0; k < 8; ++k) {
		GameWindows_tile(g, w->bg, entries[k], out->tiles[k]);
	}
	if (empty(out->tiles[0]) && empty(out->tiles[2]) && empty(out->tiles[5]) && empty(out->tiles[7])) {
		return false;
	}
	return true;
}

static void turned(const uint32_t* t, uint32_t* out);

/* strip's local function tileAt(tx, ty) */
static void tileAt(const struct GameWindows* g, const struct GameWindow* w, int64_t map, int32_t tx, int32_t ty,
                   uint32_t* out) {
	GameWindows_tile(g, w->bg, tx < 0 || tx >= 32 || ty < 0 || ty >= 32 ? 0 : u16(g, map + (ty * 32 + tx) * 2), out);
}

bool GameWindows_strip(const struct GameWindows* g, const struct GameWindow* w, int32_t side, struct Strip* out) {
	int64_t map = tilemap(g, w->bg);
	if (map == 0) {
		return false;
	}
	if (side > Strip_MAX_SIDE) {
		return false; /* C: no room (GameWindows.h) */
	}
	out->rowsSize = 0;
	for (int32_t ty = w->top - 1; ty <= w->top + w->height; ++ty) {
		struct Strip_Row* row = &out->rows[out->rowsSize++];
		row->leftSize = 0;
		for (int32_t k = 0; k < side; ++k) {
			tileAt(g, w, map, w->left - side + k, ty, row->left[row->leftSize++]);
		}
		row->hasEdge = ty == w->top - 1 || ty == w->top + w->height;
		if (row->hasEdge) {
			tileAt(g, w, map, w->left, ty, row->edge);
		}
		row->rightSize = 0;
		for (int32_t k = 0; k < side; ++k) {
			if (w->left + w->width + side > SCREEN_TILES) {
				uint32_t t[64];
				tileAt(g, w, map, w->left - 1 - k, ty, t);
				turned(t, row->right[row->rightSize++]);
			} else {
				tileAt(g, w, map, w->left + w->width + k, ty, row->right[row->rightSize++]);
			}
		}
	}
	const struct Strip_Row* top = &out->rows[0];
	bool none = true; /* (top.left + top.right + listOfNotNull(top.edge)).all { t -> t.argb.all { it == 0 } } */
	for (int32_t k = 0; k < top->leftSize; ++k) {
		none = none && empty(top->left[k]);
	}
	for (int32_t k = 0; k < top->rightSize; ++k) {
		none = none && empty(top->right[k]);
	}
	if (top->hasEdge) {
		none = none && empty(top->edge);
	}
	if (none) {
		return false;
	}
	out->side = side;
	return true;
}

static void turned(const uint32_t* t, uint32_t* out) {
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			out[y * 8 + x] = t[y * 8 + (8 - 1 - x)];
		}
	}
}

struct Pixels GameWindows_tile(const struct GameWindows* g, int32_t bg, int32_t entry, uint32_t* argb) {
	struct Pixels out;
	Pixels_init(&out, 8, 8, argb);
	int32_t tile = entry & 0x3FF;
	bool hf = (entry & 0x400) != 0;
	bool vf = (entry & 0x800) != 0;
	int32_t pal = (entry >> 12) & 0xF;
	int32_t base = Snapshot_OFF_VRAM + charBase(g, bg) * 0x4000 + tile * 32;
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			int32_t at = base + y * 4 + x / 2;
			if (at >= Snapshot_OFF_PALETTE) {
				continue;
			}
			int32_t v = get(g, at);
			int32_t c = x % 2 == 0 ? v & 0xF : v >> 4;
			if (c != 0) {
				out.argb[(vf ? 7 - y : y) * 8 + (hf ? 7 - x : x)] = GameWindows_color(g, pal * 16 + c);
			}
		}
	}
	return out;
}

int32_t GameWindows_sprites(const struct GameWindows* g, struct Sprite* out, uint32_t* storage) {
	int32_t size = 0;
	for (int32_t i = 0; i < 128; ++i) {
		int32_t at = Snapshot_OFF_OAM + i * 8;
		int32_t a0 = getShort(g, at);
		int32_t a1 = getShort(g, at + 2);
		int32_t a2 = getShort(g, at + 4);
		bool affine = (a0 >> 8 & 1) != 0;
		if (!affine && (a0 >> 9 & 1) != 0) {
			continue; // hidden
		}
		if ((a0 >> 13 & 1) != 0) {
			continue; // 8bpp: not used by these screens
		}
		int32_t shape = a0 >> 14;
		int32_t sz = a1 >> 14;
		if (shape == 3) {
			continue;
		}
		int32_t w = SIZES[shape * 4 + sz] >> 8;
		int32_t h = SIZES[shape * 4 + sz] & 0xFF;
		int32_t x = a1 & 0x1FF;
		int32_t y = a0 & 0xFF;
		if (x >= 240) {
			x -= 512;
		}
		if (y >= 160) {
			y -= 256;
		}
		if (x + w <= 0 || y + h <= 0) {
			continue;
		}
		bool hf = !affine && (a1 >> 12 & 1) != 0;
		bool vf = !affine && (a1 >> 13 & 1) != 0;
		int32_t tile = a2 & 0x3FF;
		int32_t pal = (a2 >> 12) & 0xF;
		struct Sprite* s = &out[size];
		Pixels_init(&s->pixels, w, h, storage + (size_t) size * GameWindows_SPRITE_PIXELS);
		for (int32_t py = 0; py < h; ++py) {
			for (int32_t px = 0; px < w; ++px) {
				int32_t t = tile + (py / 8) * (w / 8) + px / 8;
				int32_t a = Snapshot_OFF_VRAM + OBJ_TILES + t * 32 + (py % 8) * 4 + (px % 8) / 2;
				if (a >= Snapshot_OFF_PALETTE) {
					continue;
				}
				int32_t v = get(g, a);
				int32_t c = px % 2 == 0 ? v & 0xF : v >> 4;
				if (c != 0) {
					s->pixels.argb[(vf ? h - 1 - py : py) * w + (hf ? w - 1 - px : px)] = GameWindows_color(g, 256 + pal * 16 + c);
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

/* ---- companion object ---- */

/* rgb's local function e(v) */
static uint32_t e(int32_t v) {
	return (uint32_t) (v << 3 | v >> 2);
}

uint32_t GameWindows_rgb(int32_t c) {
	return 0xFFu << 24 | e(c & 31) << 16 | e((c >> 5) & 31) << 8 | e((c >> 10) & 31);
}
