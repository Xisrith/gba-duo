/* PopupLayout.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/PopupLayout.kt (the comments on the
 * object are in PopupLayout.h). */
#include "popup/PopupLayout.h"

#define FRAME PopupLayout_FRAME

bool PopupLayout_Placed_equals(const struct PopupLayout_Placed* a, const struct PopupLayout_Placed* b) {
	return a->x == b->x && a->width == b->width && a->under == b->under;
}

/** A box counts as against the right edge when it starts in the right half and its frame reaches past this. */
#define RIGHT_PART 200
#define RIGHT_HALF 120

static bool rows(const struct PopupLayout_Box* a, const struct PopupLayout_Box* b);
static bool overlap(const struct PopupLayout_Box* a, const struct PopupLayout_Placed* pa, const struct PopupLayout_Box* b,
                    const struct PopupLayout_Placed* pb);

void PopupLayout_place(const struct PopupLayout_Box* boxes, int32_t boxesSize, int32_t canvasWidth,
                       struct PopupLayout_Placed* out) {
	for (int32_t i = 0; i < boxesSize; ++i) {
		const struct PopupLayout_Box* b = &boxes[i];
		int32_t border = b->framed ? FRAME : 0;
		bool right = b->x >= RIGHT_HALF && b->x + b->width + border > RIGHT_PART;
		int32_t x = right ? b->x - PopupLayout_SHIFT : b->x;
		int32_t w = b->width;
		if (x + w + border > canvasWidth) {
			if (right) {
				x += w - b->used; // cut, its right edge staying
			}
			w = b->used;
		}
		if (x + w + border > canvasWidth) {
			x = canvasWidth - border - w;
		}
		if (x - border < 0) {
			x = border;
		}
		out[i] = (struct PopupLayout_Placed) { x, w, false };
	}
	for (int32_t i = 0; i < boxesSize; ++i) {
		for (int32_t j = 0; j < boxesSize; ++j) {
			if (i == j || !overlap(&boxes[i], &out[i], &boxes[j], &out[j])) {
				continue;
			}
			int32_t r = out[i].x <= out[j].x ? j : i; /* val (l, r) = if (out[i].x <= out[j].x) i to j else j to i */
			struct PopupLayout_Placed right = out[r];
			if (right.width > boxes[r].used) {
				out[r] = (struct PopupLayout_Placed) { right.x + right.width - boxes[r].used, boxes[r].used, false };
			}
		}
	}
	// A box with another to its right on the same rows reaches under it: its right frame under the other's inside.
	for (int32_t l = 0; l < boxesSize; ++l) {
		if (!boxes[l].framed) {
			continue;
		}
		/* boxes.indices.filter { .. }.minByOrNull { out[it].x } ?: continue: the first of the leftmost */
		int32_t r = -1;
		for (int32_t k = 0; k < boxesSize; ++k) {
			if (k != l && boxes[k].framed && out[k].x > out[l].x && rows(&boxes[l], &boxes[k])) {
				if (r < 0 || out[k].x < out[r].x) {
					r = k;
				}
			}
		}
		if (r < 0) {
			continue;
		}
		int32_t reach = out[r].x - out[l].x;
		out[l] = (struct PopupLayout_Placed) { out[l].x, boxes[l].used > reach ? boxes[l].used : reach, true };
	}
}

static bool rows(const struct PopupLayout_Box* a, const struct PopupLayout_Box* b) {
	return a->y < b->y + b->height && b->y < a->y + a->height;
}

static bool overlap(const struct PopupLayout_Box* a, const struct PopupLayout_Placed* pa, const struct PopupLayout_Box* b,
                    const struct PopupLayout_Placed* pb) {
	int32_t ba = a->framed ? FRAME : 0;
	int32_t bb = b->framed ? FRAME : 0;
	bool across = pa->x - ba < pb->x + pb->width + bb && pb->x - bb < pa->x + pa->width + ba;
	bool down = a->y - ba < b->y + b->height + bb && b->y - bb < a->y + a->height + ba;
	return across && down;
}
