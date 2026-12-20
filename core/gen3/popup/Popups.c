/* Popups.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/Popups.kt (the comments on the types and
 * functions are in Popups.h). */
#include "popup/Popups.h"

#include <stdlib.h>
#include <string.h>

#define FRAME PopupLayout_FRAME

bool WindowKey_matches(const struct WindowKey* key, const struct GameWindow* w) {
	return w->bg == key->bg && (key->left < 0 || w->left == key->left) && (key->top < 0 || w->top == key->top) &&
	       (key->width < 0 || w->width == key->width) && (key->height < 0 || w->height == key->height);
}

bool WindowKey_equals(const struct WindowKey* a, const struct WindowKey* b) {
	return a->bg == b->bg && a->left == b->left && a->top == b->top && a->width == b->width && a->height == b->height;
}

/* h * 31 + v with Int's wrap-around */
static uint32_t mix(uint32_t h, int32_t v) {
	return h * 31u + (uint32_t) v;
}

int32_t WindowKey_hashCode(const struct WindowKey* key) {
	uint32_t h = (uint32_t) key->bg;
	h = mix(h, key->left);
	h = mix(h, key->top);
	h = mix(h, key->width);
	h = mix(h, key->height);
	return (int32_t) h;
}

/* ---- Popups ---- */

/* ---- the companion (here before its use) ---- */

/** How far above or below a popup its sprites can be (the quantity's arrows sit on its frame). */
#define CARRY_ROWS 16

/* ---- Shown ---- */

bool Popups_Shown_init(struct Popups_Shown* shown) {
	memset(shown, 0, sizeof(*shown));
	shown->layers = malloc(Popups_MAX_LAYERS * sizeof(struct Popups_Layer));
	shown->pixels = malloc(Popups_SHOWN_PIXELS * sizeof(uint32_t));
	if (!shown->layers || !shown->pixels) {
		Popups_Shown_free(shown);
		return false;
	}
	/* hash: an empty key's hashCode (an empty list's: 1), no layers */
	shown->hash = 1;
	return true;
}

void Popups_Shown_free(struct Popups_Shown* shown) {
	free(shown->layers);
	free(shown->pixels);
	shown->layers = NULL;
	shown->pixels = NULL;
	shown->layersSize = 0;
	shown->keySize = 0;
}

bool Popups_Shown_isEmpty(const struct Popups_Shown* shown) {
	return shown->layersSize == 0;
}

/* key == other.key (List.equals) */
static bool keysEqual(const struct Popups_Shown* a, const struct Popups_Shown* b) {
	if (a->keySize != b->keySize) {
		return false;
	}
	for (int32_t i = 0; i < a->keySize; ++i) {
		if (!WindowKey_equals(&a->key[i], &b->key[i])) {
			return false;
		}
	}
	return true;
}

bool Popups_Shown_equals(const struct Popups_Shown* a, const struct Popups_Shown* b) {
	if (!keysEqual(b, a) || b->hash != a->hash || b->layersSize != a->layersSize) {
		return false;
	}
	for (int32_t i = 0; i < a->layersSize; ++i) {
		if (!Popups_Layer_equals(&b->layers[i], &a->layers[i])) {
			return false;
		}
	}
	return true;
}

int32_t Popups_Shown_hashCode(const struct Popups_Shown* shown) {
	return shown->hash;
}

bool Popups_Layer_equals(const struct Popups_Layer* a, const struct Popups_Layer* b) {
	return b->x == a->x && b->y == a->y && b->width == a->width && b->height == a->height &&
	       memcmp(b->pixels, a->pixels, (size_t) a->width * (size_t) a->height * sizeof(uint32_t)) == 0;
}

int32_t Popups_Layer_hashCode(const struct Popups_Layer* l) {
	uint32_t content = 1; /* pixels.contentHashCode() */
	for (int32_t i = 0; i < l->width * l->height; ++i) {
		content = content * 31u + l->pixels[i];
	}
	return (int32_t) (((uint32_t) l->x * 31u + (uint32_t) l->y) * 31u + content);
}

/* ---- the scratch ---- */

/* A (window, value) pair of read's lists. */
struct Slotted {
	const struct GameWindow* first;
	const struct Slot* second;
};

struct Boxed {
	const struct GameWindow* first;
	const struct MessageBox* second;
};

/* The bounds: every list read makes holds some of GameWindows' shown windows, at most GameWindows_MAX_WINDOWS. */
#define MAX GameWindows_MAX_WINDOWS

struct Popups_Scratch {
	struct GameWindows g;
	const struct GameWindow* windows[MAX];
	struct Slotted slotted[MAX];
	const struct GameWindow* panelled[MAX];
	struct Boxed boxed[MAX];
	const struct GameWindow* popups[MAX];
	struct Frame frames[MAX];
	bool hasFrame[MAX];
	struct PopupLayout_Box boxes[MAX];
	struct PopupLayout_Placed placed[MAX];
	int32_t order[MAX];
	/* the windows' pictures: px (a slot's, a message's, a popup's) and a panel's pics */
	uint32_t* px;
	uint32_t* pics[Panel_MAX_WINDOWS];
	/* a message box's re-wrapped text (Popups_MAX_WIDTH x a window's rows at most) */
	uint32_t* text;
	struct Strip strip;
	struct Sprite sprites[GameWindows_MAX_SPRITES];
	uint32_t* spritePixels;
	struct Reflow reflow;
};

bool Popups_init(struct Popups* popups, const struct WindowRelease* release) {
	popups->release = release;
	struct Popups_Scratch* s = calloc(1, sizeof(*s));
	popups->scratch = s;
	if (!s) {
		return false;
	}
	bool ok = Reflow_init(&s->reflow);
	s->px = malloc(GameWindows_MAX_PIXELS * sizeof(uint32_t));
	for (int32_t i = 0; i < Panel_MAX_WINDOWS; ++i) {
		s->pics[i] = malloc(GameWindows_MAX_PIXELS * sizeof(uint32_t));
		ok = ok && s->pics[i];
	}
	s->text = malloc(Popups_MAX_WIDTH * GameWindows_MAX_TILES * 8 * sizeof(uint32_t));
	s->spritePixels = malloc((size_t) GameWindows_MAX_SPRITES * GameWindows_SPRITE_PIXELS * sizeof(uint32_t));
	if (!ok || !s->px || !s->text || !s->spritePixels) {
		Popups_free(popups);
		return false;
	}
	return true;
}

void Popups_free(struct Popups* popups) {
	struct Popups_Scratch* s = popups->scratch;
	if (!s) {
		return;
	}
	Reflow_free(&s->reflow);
	free(s->px);
	for (int32_t i = 0; i < Panel_MAX_WINDOWS; ++i) {
		free(s->pics[i]);
	}
	free(s->text);
	free(s->spritePixels);
	free(s);
	popups->scratch = NULL;
}

/* IntArray(n) of the Shown's: NULL when it has no room left (Popups.h: the layer is left out). */
static uint32_t* intArray(struct Popups_Shown* out, int32_t n) {
	if (n < 0 || n > Popups_SHOWN_PIXELS - out->pixelsUsed) {
		return NULL;
	}
	uint32_t* a = out->pixels + out->pixelsUsed;
	out->pixelsUsed += n;
	memset(a, 0, (size_t) n * sizeof(uint32_t));
	return a;
}

/* layers.add(Layer(x, y, pixels, width, height)) */
static void addLayer(struct Popups_Shown* out, int32_t x, int32_t y, const uint32_t* pixels, int32_t width,
                     int32_t height) {
	if (out->layersSize >= Popups_MAX_LAYERS) {
		return; /* C: no room (Popups.h) */
	}
	out->layers[out->layersSize++] = (struct Popups_Layer) { x, y, pixels, width, height };
}

/* parent.own.none { it.matches(w) } and the like */
static bool anyMatches(const struct WindowKey* keys, int32_t size, const struct GameWindow* w) {
	for (int32_t i = 0; i < size; ++i) {
		if (WindowKey_matches(&keys[i], w)) {
			return true;
		}
	}
	return false;
}

/* `w in list` (GameWindow's ==) */
static bool contains(const struct GameWindow* const* list, int32_t size, const struct GameWindow* w) {
	for (int32_t i = 0; i < size; ++i) {
		if (GameWindow_equals(list[i], w)) {
			return true;
		}
	}
	return false;
}

/* WindowKey(it.bg, it.left, it.top, it.width, it.height) */
static struct WindowKey keyOf(const struct GameWindow* w) {
	struct WindowKey k = { w->bg, w->left, w->top, w->width, w->height };
	return k;
}

static void drawFrame(const struct Frame* f, uint32_t* out, int32_t w, int32_t h);
static void drawStrip(const struct Strip* f, uint32_t* out, int32_t w, int32_t h);

static int32_t min(int32_t a, int32_t b) {
	return a <= b ? a : b; /* minOf */
}

void Popups_read(struct Popups* popups, const struct Gen3Mem* snapshot, const struct PopupParent* parent, int32_t width,
                 struct Popups_Shown* out) {
	struct Popups_Scratch* s = popups->scratch;
	out->keySize = 0;
	out->layersSize = 0;
	out->pixelsUsed = 0;
	struct GameWindows* g = &s->g;
	GameWindows_init(g, popups->release, snapshot);
	const struct GameWindow** windows = s->windows;
	int32_t windowsSize = 0;
	for (int32_t i = 0; i < g->shownSize; ++i) {
		if (!anyMatches(parent->own, parent->ownSize, &g->shown[i])) {
			windows[windowsSize++] = &g->shown[i];
		}
	}
	struct Slotted* slotted = s->slotted;
	int32_t slottedSize = 0;
	for (int32_t i = 0; i < windowsSize; ++i) {
		for (int32_t e = 0; e < parent->slotsSize; ++e) { /* parent.slots.entries.firstOrNull { it.key.matches(w) } */
			if (WindowKey_matches(&parent->slots[e].key, windows[i])) {
				slotted[slottedSize++] = (struct Slotted) { windows[i], &parent->slots[e].value };
				break;
			}
		}
	}
	const struct GameWindow** panelled = s->panelled;
	int32_t panelledSize = 0;
	for (int32_t i = 0; i < windowsSize; ++i) {
		bool any = false; /* parent.panels.any { p -> p.windows.any { it.matches(w) } } */
		for (int32_t p = 0; p < parent->panelsSize && !any; ++p) {
			any = anyMatches(parent->panels[p].windows, parent->panels[p].windowsSize, windows[i]);
		}
		if (any) {
			panelled[panelledSize++] = windows[i];
		}
	}
	// (Emerald's Bag has two windows on the message box's template and tiles, its own and the item menu's: one box,
	// the one the game prints in)
	struct Boxed matched[MAX]; /* C: the pairs before groupBy */
	int32_t matchedSize = 0;
	for (int32_t i = 0; i < windowsSize; ++i) {
		for (int32_t e = 0; e < parent->messagesSize; ++e) {
			if (WindowKey_matches(&parent->messages[e].key, windows[i])) {
				matched[matchedSize++] = (struct Boxed) { windows[i], &parent->messages[e].value };
				break;
			}
		}
	}
	struct Boxed* boxed = s->boxed;
	int32_t boxedSize = 0;
	for (int32_t i = 0; i < matchedSize; ++i) {
		/* groupBy { listOf(w.bg, w.left, w.top, w.width, w.height) }: a group in the order its first window comes */
		struct WindowKey k = keyOf(matched[i].first);
		bool seen = false;
		for (int32_t j = 0; j < i && !seen; ++j) {
			struct WindowKey kj = keyOf(matched[j].first);
			seen = WindowKey_equals(&k, &kj);
		}
		if (seen) {
			continue;
		}
		/* same.maxByOrNull { (w, _) -> g.printed(w) }!!: the first of the most printed */
		int32_t best = i;
		int32_t bestPrinted = GameWindows_printed(g, matched[i].first);
		for (int32_t j = i + 1; j < matchedSize; ++j) {
			struct WindowKey kj = keyOf(matched[j].first);
			if (!WindowKey_equals(&k, &kj)) {
				continue;
			}
			int32_t p = GameWindows_printed(g, matched[j].first);
			if (p > bestPrinted) {
				best = j;
				bestPrinted = p;
			}
		}
		boxed[boxedSize++] = matched[best];
	}
	const struct GameWindow** pops = s->popups;
	int32_t popupsSize = 0;
	for (int32_t i = 0; i < windowsSize; ++i) {
		const struct GameWindow* w = windows[i];
		bool inSlotted = false; /* slotted.none { it.first === w } */
		for (int32_t k = 0; k < slottedSize; ++k) {
			inSlotted = inSlotted || slotted[k].first == w;
		}
		bool message = false; /* parent.messages.keys.none { it.matches(w) } */
		for (int32_t e = 0; e < parent->messagesSize; ++e) {
			message = message || WindowKey_matches(&parent->messages[e].key, w);
		}
		if (!inSlotted && !contains(panelled, panelledSize, w) && !message) {
			pops[popupsSize++] = w;
		}
	}
	// back to front: the BG behind first, then by id (the later window over the earlier one)
	for (int32_t i = 1; i < popupsSize; ++i) { /* sortedWith(compareBy(..)): stable */
		const struct GameWindow* w = pops[i];
		int32_t j = i;
		while (j > 0) {
			const struct GameWindow* v = pops[j - 1];
			int32_t pw = -GameWindows_priority(g, w->bg);
			int32_t pv = -GameWindows_priority(g, v->bg);
			if (pv < pw || (pv == pw && v->id <= w->id)) {
				break;
			}
			pops[j] = v;
			j--;
		}
		pops[j] = w;
	}
	struct Frame* frames = s->frames;
	bool* hasFrame = s->hasFrame;
	for (int32_t i = 0; i < popupsSize; ++i) {
		hasFrame[i] = GameWindows_frame(g, pops[i], &frames[i]);
	}
	struct PopupLayout_Box* boxes = s->boxes;
	for (int32_t i = 0; i < popupsSize; ++i) {
		const struct GameWindow* w = pops[i];
		boxes[i] = (struct PopupLayout_Box) { w->left * 8, w->top * 8, w->width * 8, w->height * 8,
			                                  GameWindows_usedWidth(g, w), hasFrame[i] };
	}
	struct PopupLayout_Placed* placed = s->placed;
	PopupLayout_place(boxes, popupsSize, width, placed);
	// A popup over a slot's text (the party's prompt beside its action list) is cut to what it prints, its right
	// edge staying, so the text shows whole where it can.
	for (int32_t k = 0; k < slottedSize; ++k) {
		const struct GameWindow* w = slotted[k].first;
		const struct Slot* slot = slotted[k].second;
		int32_t textEnd = slot->x + GameWindows_usedWidth(g, w);
		int32_t top = slot->y;
		int32_t bottom = slot->y + min(w->height * 8, slot->lines * slot->pitch);
		for (int32_t i = 0; i < popupsSize; ++i) {
			int32_t border = boxes[i].framed ? FRAME : 0;
			struct PopupLayout_Placed p = placed[i];
			bool rows = boxes[i].y - border < bottom && boxes[i].y + boxes[i].height + border > top;
			if (rows && p.x - border < textEnd && boxes[i].used < p.width) {
				placed[i] = (struct PopupLayout_Placed) { p.x + p.width - boxes[i].used, boxes[i].used, false };
			}
		}
	}
	int32_t spritesSize = 0;
	if (parent->carrySprites && popupsSize > 0) {
		spritesSize = GameWindows_sprites(g, s->sprites, s->spritePixels);
	}
	// Slot windows first (they are the parent's boxes' text), each cut where a popup covers its rows.
	for (int32_t k = 0; k < slottedSize; ++k) {
		const struct GameWindow* w = slotted[k].first;
		const struct Slot* slot = slotted[k].second;
		struct Pixels px = GameWindows_pixels(g, w, s->px);
		int32_t fillIndex = GameWindows_fill(g, w);
		uint32_t fill = fillIndex == 0 ? 0 : GameWindows_color(g, w->palette * 16 + fillIndex);
		int32_t rows = min(px.height, slot->lines * slot->pitch);
		int32_t bottom = slot->y + rows;
		int32_t room = slot->room;
		for (int32_t i = 0; i < popupsSize; ++i) {
			int32_t border = boxes[i].framed ? FRAME : 0;
			int32_t top = boxes[i].y - border;
			int32_t end = boxes[i].y + boxes[i].height + border;
			if (top < bottom && end > slot->y) {
				room = min(room, placed[i].x - border - slot->x);
			}
		}
		if (slot->reflow) {
			// Re-wrapped to the room it has (Emerald's Bag messages in the rebuilt description box).
			if (room <= 0) {
				continue;
			}
			uint32_t* argb = intArray(out, room * slot->lines * slot->pitch);
			if (!argb) {
				continue;
			}
			struct Pixels text = Reflow_render(&s->reflow, &px, fill, room, slot->lines, slot->pitch, argb);
			addLayer(out, slot->x, slot->y, text.argb, text.width, text.height);
			continue;
		}
		int32_t cols = room < 0 ? 0 : room > px.width ? px.width : room; /* room.coerceIn(0, px.width) */
		if (cols == 0 || rows == 0) {
			continue;
		}
		uint32_t* o = intArray(out, cols * rows);
		if (!o) {
			continue;
		}
		for (int32_t y = 0; y < rows; ++y) {
			for (int32_t x = 0; x < cols; ++x) {
				uint32_t c = Pixels_get(&px, x, y);
				o[y * cols + x] = c == fill ? 0 : c;
			}
		}
		addLayer(out, slot->x, slot->y, o, cols, rows);
	}
	// Panels (under the popups): their windows side by side on the fill of the popup up with them, in its frame.
	int32_t host = -1; /* popups.indices.firstOrNull { frames[it] != null } */
	for (int32_t i = 0; i < popupsSize && host < 0; ++i) {
		if (hasFrame[i]) {
			host = i;
		}
	}
	if (host >= 0) {
		for (int32_t pn = 0; pn < parent->panelsSize; ++pn) {
			const struct Panel* panel = &parent->panels[pn];
			const struct GameWindow* ws[Panel_MAX_WINDOWS];
			bool missing = false; /* ws.any { it == null } */
			for (int32_t k = 0; k < panel->windowsSize && k < Panel_MAX_WINDOWS; ++k) {
				ws[k] = NULL; /* panelled.firstOrNull { k.matches(it) } */
				for (int32_t i = 0; i < panelledSize && !ws[k]; ++i) {
					if (WindowKey_matches(&panel->windows[k], panelled[i])) {
						ws[k] = panelled[i];
					}
				}
				missing = missing || !ws[k];
			}
			if (missing || panel->windowsSize > Panel_MAX_WINDOWS) {
				continue;
			}
			struct Pixels pics[Panel_MAX_WINDOWS];
			for (int32_t k = 0; k < panel->windowsSize; ++k) {
				pics[k] = GameWindows_pixels(g, ws[k], s->pics[k]);
			}
			int32_t pw = 0;
			int32_t ph = 0; /* pics.maxOf { it.height }: a panel has windows */
			for (int32_t k = 0; k < panel->windowsSize; ++k) {
				pw += pics[k].width;
				ph = k == 0 || pics[k].height > ph ? pics[k].height : ph;
			}
			int32_t lw = pw + 2 * FRAME;
			int32_t lh = ph + 2 * FRAME;
			uint32_t* o = intArray(out, lw * lh);
			if (!o) {
				continue;
			}
			const struct GameWindow* hw = pops[host];
			uint32_t fill = GameWindows_color(g, hw->palette * 16 + GameWindows_fill(g, hw));
			for (int32_t y = FRAME; y < lh - FRAME; ++y) {
				for (int32_t x = FRAME; x < lw - FRAME; ++x) {
					o[y * lw + x] = fill;
				}
			}
			drawFrame(&frames[host], o, lw, lh);
			int32_t at = FRAME;
			for (int32_t k = 0; k < panel->windowsSize; ++k) {
				const struct Pixels* pic = &pics[k];
				for (int32_t y = 0; y < pic->height; ++y) {
					for (int32_t x = 0; x < pic->width; ++x) {
						uint32_t c = Pixels_get(pic, x, y);
						if (c != 0) {
							o[(y + FRAME) * lw + at + x] = c;
						}
					}
				}
				at += pic->width;
			}
			addLayer(out, panel->x - FRAME, panel->y - FRAME, o, lw, lh);
		}
	}
	// Message boxes (over the panels, under the popups): across the canvas, the message re-wrapped.
	for (int32_t k = 0; k < boxedSize; ++k) {
		const struct GameWindow* w = boxed[k].first;
		const struct MessageBox* box = boxed[k].second;
		struct Strip* strip = &s->strip;
		if (!GameWindows_strip(g, w, box->side, strip)) {
			continue;
		}
		int32_t border = box->side * 8;
		int32_t inner = width - 2 * border;
		int32_t lw = width;
		int32_t lh = w->height * 8 + 16;
		uint32_t* o = intArray(out, lw * lh);
		if (!o) {
			continue;
		}
		drawStrip(strip, o, lw, lh);
		int32_t fillIndex = GameWindows_fill(g, w);
		uint32_t fill = GameWindows_color(g, w->palette * 16 + fillIndex);
		for (int32_t y = 8; y < lh - 8; ++y) {
			for (int32_t x = border; x < lw - border; ++x) {
				o[y * lw + x] = fillIndex == 0 ? 0 : fill;
			}
		}
		struct Pixels px = GameWindows_pixels(g, w, s->px);
		struct Pixels text = Reflow_render(&s->reflow, &px, fillIndex == 0 ? 0 : fill, inner, w->height * 8 / 16, 16,
		                                   s->text);
		for (int32_t y = 0; y < text.height; ++y) {
			for (int32_t x = 0; x < text.width; ++x) {
				uint32_t c = Pixels_get(&text, x, y);
				if (c != 0) {
					o[(y + 8) * lw + border + x] = c;
				}
			}
		}
		addLayer(out, 0, w->top * 8 - 8, o, lw, lh);
	}
	// Boxes reaching under the popup to their right first, then the rest (the game's order).
	int32_t* order = s->order; /* popups.indices.sortedBy { if (placed[it].under) 0 else 1 }: stable */
	int32_t orderSize = 0;
	for (int32_t i = 0; i < popupsSize; ++i) {
		if (placed[i].under) {
			order[orderSize++] = i;
		}
	}
	for (int32_t i = 0; i < popupsSize; ++i) {
		if (!placed[i].under) {
			order[orderSize++] = i;
		}
	}
	for (int32_t n = 0; n < orderSize; ++n) {
		int32_t i = order[n];
		const struct GameWindow* w = pops[i];
		struct PopupLayout_Placed p = placed[i];
		struct Pixels px = GameWindows_pixels(g, w, s->px);
		const struct Frame* frame = hasFrame[i] ? &frames[i] : NULL;
		int32_t border = frame ? FRAME : 0;
		int32_t lw = p.width + 2 * border;
		int32_t lh = px.height + 2 * border;
		uint32_t* o = intArray(out, lw * lh);
		if (!o) {
			continue;
		}
		if (frame) {
			drawFrame(frame, o, lw, lh);
		}
		// The inside: the window's own pixels from its left; cut, it keeps its left part (where the text starts);
		// reaching under the next popup, its fill beyond its own width.
		int32_t fillIndex = GameWindows_fill(g, w);
		uint32_t fill = fillIndex == 0 ? 0 : GameWindows_color(g, w->palette * 16 + fillIndex);
		for (int32_t y = 0; y < px.height; ++y) {
			for (int32_t x = 0; x < p.width; ++x) {
				uint32_t c = x < px.width ? Pixels_get(&px, x, y) : fill;
				if (c != 0) {
					o[(y + border) * lw + x + border] = c;
				}
			}
		}
		addLayer(out, p.x - border, w->top * 8 - border, o, lw, lh);
		// The sprites the game shows around it (FR / LG's quantity arrows) move with it.
		int32_t dx = p.x + p.width - (w->left * 8 + w->width * 8);
		for (int32_t k = 0; k < spritesSize; ++k) {
			const struct Sprite* sp = &s->sprites[k];
			int32_t cx = sp->x + sp->pixels.width / 2;
			int32_t cy = sp->y + sp->pixels.height / 2;
			if (cx >= w->left * 8 - border && cx < (w->left + w->width) * 8 + border &&
			    cy >= w->top * 8 - border - CARRY_ROWS && cy < (w->top + w->height) * 8 + border + CARRY_ROWS) {
				/* C: the sprite's pixels copied into the Shown (Kotlin: the same array) */
				int32_t n = sp->pixels.width * sp->pixels.height;
				uint32_t* copy = intArray(out, n);
				if (!copy) {
					continue;
				}
				memcpy(copy, sp->pixels.argb, (size_t) n * sizeof(uint32_t));
				addLayer(out, sp->x + dx, sp->y, copy, sp->pixels.width, sp->pixels.height);
			}
		}
	}
	/* key = (slotted.map { it.first } + panelled + boxed.map { it.first } + popups).map { WindowKey(..) } */
	for (int32_t k = 0; k < slottedSize; ++k) {
		out->key[out->keySize++] = keyOf(slotted[k].first);
	}
	for (int32_t k = 0; k < panelledSize; ++k) {
		out->key[out->keySize++] = keyOf(panelled[k]);
	}
	for (int32_t k = 0; k < boxedSize; ++k) {
		out->key[out->keySize++] = keyOf(boxed[k].first);
	}
	for (int32_t k = 0; k < popupsSize; ++k) {
		out->key[out->keySize++] = keyOf(pops[k]);
	}
	/* hash = layers.fold(key.hashCode()) { h, l -> h * 31 + l.hashCode() } */
	uint32_t h = 1; /* key.hashCode(): List's */
	for (int32_t k = 0; k < out->keySize; ++k) {
		h = mix(h, WindowKey_hashCode(&out->key[k]));
	}
	for (int32_t k = 0; k < out->layersSize; ++k) {
		h = mix(h, Popups_Layer_hashCode(&out->layers[k]));
	}
	out->hash = (int32_t) h;
}

void Popups_draw(const struct Popups* popups, const struct Popups_Shown* shown, uint32_t* picture, int32_t width,
                 int32_t height) {
	(void) popups;
	for (int32_t k = 0; k < shown->layersSize; ++k) {
		const struct Popups_Layer* l = &shown->layers[k];
		for (int32_t y = 0; y < l->height; ++y) {
			int32_t py = l->y + y;
			if (py < 0 || py >= height) {
				continue;
			}
			for (int32_t x = 0; x < l->width; ++x) {
				int32_t px = l->x + x;
				uint32_t c = l->pixels[y * l->width + x];
				if (c != 0 && px >= 0 && px < width) {
					picture[py * width + px] = c;
				}
			}
		}
	}
}

/* drawFrame's local function tile(t, x0, y0, maxX, maxY) */
static void frameTile(uint32_t* out, int32_t w, const uint32_t* t, int32_t x0, int32_t y0, int32_t maxX, int32_t maxY) {
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			int32_t px = x0 + x;
			int32_t py = y0 + y;
			uint32_t c = t[y * 8 + x];
			if (c != 0 && px < maxX && py < maxY) {
				out[py * w + px] = c;
			}
		}
	}
}

/** The frame's 9 slices around a [w] x [h] picture: corners, edges tiled (the last tile cut), the inside left as is. */
static void drawFrame(const struct Frame* f, uint32_t* out, int32_t w, int32_t h) {
	const uint32_t(*t)[64] = f->tiles;
	int32_t x = 8;
	while (x < w - 8) {
		frameTile(out, w, t[Frame_T], x, 0, w - 8, h);
		frameTile(out, w, t[Frame_B], x, h - 8, w - 8, h);
		x += 8;
	}
	int32_t y = 8;
	while (y < h - 8) {
		frameTile(out, w, t[Frame_L], 0, y, w, h - 8);
		frameTile(out, w, t[Frame_R], w - 8, y, w, h - 8);
		y += 8;
	}
	frameTile(out, w, t[Frame_TL], 0, 0, w, h);
	frameTile(out, w, t[Frame_TR], w - 8, 0, w, h);
	frameTile(out, w, t[Frame_BL], 0, h - 8, w, h);
	frameTile(out, w, t[Frame_BR], w - 8, h - 8, w, h);
}

/* drawStrip's local function tile(t, x0, y0, maxX) */
static void stripTile(uint32_t* out, int32_t w, int32_t h, const uint32_t* t, int32_t x0, int32_t y0, int32_t maxX) {
	for (int32_t y = 0; y < 8; ++y) {
		for (int32_t x = 0; x < 8; ++x) {
			int32_t px = x0 + x;
			int32_t py = y0 + y;
			uint32_t c = t[y * 8 + x];
			if (c != 0 && px >= 0 && px < maxX && py >= 0 && py < h) {
				out[py * w + px] = c;
			}
		}
	}
}

/** A frame drawn row by row ([Strip]) around a [w] x [h] picture: its ends as the game has them, its edges tiled. */
static void drawStrip(const struct Strip* f, uint32_t* out, int32_t w, int32_t h) {
	int32_t side = f->side * 8;
	for (int32_t r = 0; r < f->rowsSize; ++r) {
		const struct Strip_Row* row = &f->rows[r];
		int32_t y = r * 8;
		if (row->hasEdge) {
			int32_t x = side;
			while (x < w - side) {
				stripTile(out, w, h, row->edge, x, y, w - side);
				x += 8;
			}
		}
		for (int32_t k = 0; k < row->leftSize; ++k) {
			stripTile(out, w, h, row->left[k], k * 8, y, w);
		}
		for (int32_t k = 0; k < row->rightSize; ++k) {
			stripTile(out, w, h, row->right[k], w - side + k * 8, y, w);
		}
	}
}

/* ---- Steady ---- */

void Steady_init(struct Steady* s, int32_t snapshots) {
	memset(s, 0, sizeof(*s));
	s->snapshots = snapshots;
}

/* key == value (value null: never) */
static bool same(const void* key, int32_t size, const uint8_t* value, int32_t valueSize, bool has) {
	return has && size == valueSize && memcmp(key, value, (size_t) size) == 0;
}

bool Steady_step(struct Steady* s, const void* key, int32_t size) {
	if (size > Steady_KEY_BYTES) {
		size = Steady_KEY_BYTES; /* C: Popups.h */
	}
	if (s->started && same(key, size, s->shown, s->shownSize, s->hasShown)) {
		s->hasCandidate = false;
		s->count = 0;
		return true;
	}
	if (same(key, size, s->candidate, s->candidateSize, s->hasCandidate)) {
		s->count++;
	} else {
		memcpy(s->candidate, key, (size_t) size);
		s->candidateSize = size;
		s->hasCandidate = true;
		s->count = 1;
	}
	if (s->count >= s->snapshots) {
		memcpy(s->shown, key, (size_t) size);
		s->shownSize = size;
		s->hasShown = true;
		s->started = true;
		s->hasCandidate = false;
		s->count = 0;
		return true;
	}
	return false;
}

void Steady_reset(struct Steady* s) {
	s->hasShown = false;
	s->started = false;
	s->hasCandidate = false;
	s->count = 0;
}
