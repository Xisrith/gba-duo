/* Reflow.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/Reflow.kt (the comments on the object are
 * in Reflow.h). */
#include "popup/Reflow.h"

#include <stdlib.h>

#define GAP Reflow_GAP

bool Reflow_init(struct Reflow* reflow) {
	reflow->wordPixels = malloc(GameWindows_MAX_PIXELS * sizeof(uint32_t));
	reflow->wordPixelsUsed = 0;
	return reflow->wordPixels != NULL;
}

void Reflow_free(struct Reflow* reflow) {
	free(reflow->wordPixels);
	reflow->wordPixels = NULL;
}

/* Word(pixels, before) */
static struct Reflow_Word word(struct Pixels pixels, int32_t before) {
	struct Reflow_Word w = { pixels, before };
	return w;
}

void Reflow_lines(struct Reflow* reflow, const struct Pixels* px, uint32_t fill, int32_t pitch, struct Reflow_Lines* out) {
	reflow->wordPixelsUsed = 0;
	out->size = 0;
	out->starts[0] = 0;
	int32_t count = 0; /* C: the words of out so far */
	int32_t top = 0;
	bool printed[GameWindows_MAX_TILES * 8];
	while (top + pitch <= px->height) {
		for (int32_t x = 0; x < px->width; ++x) {
			printed[x] = false;
			for (int32_t y = top; y < top + pitch; ++y) {
				uint32_t it = Pixels_get(px, x, y);
				if (it != fill && it != 0) {
					printed[x] = true;
					break;
				}
			}
		}
		int32_t words = 0; /* C: the words of this line, out->words[count ..] */
		int32_t x = 0;
		int32_t lastEnd = 0;
		while (x < px->width) {
			while (x < px->width && !printed[x]) {
				x++;
			}
			if (x >= px->width) {
				break;
			}
			int32_t start = x;
			int32_t end = x;
			int32_t run = 0;
			while (x < px->width) {
				if (printed[x]) {
					run = 0;
					end = x + 1;
				} else if (++run >= GAP) {
					break;
				}
				x++;
			}
			int32_t n = (end - start) * pitch;
			if (count + words >= Reflow_MAX_WORDS || reflow->wordPixelsUsed + n > GameWindows_MAX_PIXELS) {
				lastEnd = end; /* C: no room (Reflow.h): the word is left out */
				continue;
			}
			struct Pixels w;
			Pixels_init(&w, end - start, pitch, reflow->wordPixels + reflow->wordPixelsUsed);
			reflow->wordPixelsUsed += n;
			for (int32_t y = 0; y < pitch; ++y) {
				for (int32_t c = start; c < end; ++c) {
					uint32_t v = Pixels_get(px, c, top + y);
					w.argb[y * w.width + c - start] = v == fill ? 0 : v;
				}
			}
			out->words[count + words++] = word(w, start - lastEnd);
			lastEnd = end;
		}
		if (words > 0) {
			count += words;
			out->starts[++out->size] = count;
		}
		top += pitch;
	}
}

/* lines.flatMap { l -> l.drop(1).map { it.before } }.filter { it >= GAP }.minOrNull() ?: GAP + 1 */
static int32_t spaceOf(const struct Reflow_Lines* lines) {
	int32_t space = -1;
	for (int32_t l = 0; l < lines->size; ++l) {
		for (int32_t i = lines->starts[l] + 1; i < lines->starts[l + 1]; ++i) {
			int32_t before = lines->words[i].before;
			if (before >= GAP && (space < 0 || before < space)) {
				space = before;
			}
		}
	}
	return space < 0 ? GAP + 1 : space;
}

/* out.add(list): the line of the size pairs at pairs */
static void addLine(struct Reflow_Wrapped* out, const struct Reflow_Pair* pairs, int32_t size) {
	int32_t at = out->starts[out->size];
	for (int32_t i = 0; i < size; ++i) {
		out->pairs[at + i] = pairs[i];
	}
	out->starts[++out->size] = at + size;
}

void Reflow_wrap(struct Reflow* reflow, const struct Reflow_Lines* lines, int32_t width, int32_t margin,
                 struct Reflow_Wrapped* out) {
	int32_t space = spaceOf(lines);
	out->size = 0;
	out->starts[0] = 0;
	struct Reflow_Word* carried = reflow->carried; /* var carried = emptyList<Word>() */
	int32_t carriedSize = 0;
	for (int32_t l = 0; l < lines->size; ++l) {
		const struct Reflow_Word* line = &lines->words[lines->starts[l]];
		int32_t lineSize = lines->starts[l + 1] - lines->starts[l];
		struct Reflow_Word* words = reflow->words;
		int32_t wordsSize = 0;
		for (int32_t i = 0; i < carriedSize; ++i) {
			words[wordsSize++] = word(carried[i].pixels, space);
		}
		for (int32_t i = 0; i < lineSize; ++i) {
			const struct Reflow_Word* w = &line[i];
			words[wordsSize++] = i == 0 && carriedSize > 0 ? word(w->pixels, space) : *w;
		}
		carriedSize = 0;
		struct Reflow_Pair* current = reflow->current;
		int32_t currentSize = 0;
		int32_t x = margin;
		bool broke = false;
		for (int32_t i = 0; i < wordsSize; ++i) {
			const struct Reflow_Word* w = &words[i];
			int32_t at = currentSize == 0 ? margin : x + w->before;
			if (currentSize > 0 && at + w->pixels.width > width) {
				addLine(out, current, currentSize);
				currentSize = 0; /* current = arrayListOf(margin to w) */
				current[currentSize++] = (struct Reflow_Pair) { margin, *w };
				x = margin + w->pixels.width;
				broke = true;
			} else {
				current[currentSize++] = (struct Reflow_Pair) { at, *w };
				x = at + w->pixels.width;
			}
		}
		if (broke && currentSize > 0) {
			for (int32_t i = 0; i < currentSize; ++i) {
				carried[i] = current[i].second;
			}
			carriedSize = currentSize;
		} else if (currentSize > 0) {
			addLine(out, current, currentSize);
		}
	}
	if (carriedSize > 0) {
		struct Reflow_Pair* current = reflow->current;
		int32_t x = margin;
		for (int32_t i = 0; i < carriedSize; ++i) {
			const struct Reflow_Word* w = &carried[i];
			int32_t it = i == 0 ? margin : x + space;
			x = it + w->pixels.width;
			current[i] = (struct Reflow_Pair) { it, *w };
		}
		addLine(out, current, carriedSize);
	}
}

struct Pixels Reflow_render(struct Reflow* reflow, const struct Pixels* px, uint32_t fill, int32_t width, int32_t maxLines,
                            int32_t pitch, uint32_t* argb) {
	struct Reflow_Lines* printed = &reflow->printed;
	Reflow_lines(reflow, px, fill, pitch, printed);
	int32_t margin = printed->size > 0 ? printed->words[0].before : 0;
	// More lines than the box has: the game's line breaks give way, the words fill the lines.
	const struct Reflow_Lines* lines = printed;
	if (printed->size > maxLines) {
		int32_t space = spaceOf(printed);
		struct Reflow_Lines* flat = &reflow->flat;
		int32_t n = printed->starts[printed->size];
		for (int32_t i = 0; i < n; ++i) {
			flat->words[i] = i == 0 ? printed->words[i] : word(printed->words[i].pixels, space);
		}
		flat->size = 1;
		flat->starts[0] = 0;
		flat->starts[1] = n;
		lines = flat;
	}
	struct Reflow_Wrapped* wrapped = &reflow->wrapped;
	Reflow_wrap(reflow, lines, width, margin, wrapped);
	int32_t first = wrapped->size > maxLines ? wrapped->size - maxLines : 0; /* takeLast(maxLines) */
	struct Pixels out;
	Pixels_init(&out, width, maxLines * pitch, argb);
	for (int32_t row = 0; row < wrapped->size - first; ++row) {
		int32_t line = first + row;
		for (int32_t k = wrapped->starts[line]; k < wrapped->starts[line + 1]; ++k) {
			int32_t x0 = wrapped->pairs[k].first;
			const struct Reflow_Word* w = &wrapped->pairs[k].second;
			for (int32_t y = 0; y < pitch; ++y) {
				for (int32_t x = 0; x < w->pixels.width; ++x) {
					uint32_t c = Pixels_get(&w->pixels, x, y);
					int32_t px0 = x0 + x;
					if (c != 0 && px0 >= 0 && px0 < width) {
						out.argb[(row * pitch + y) * width + px0] = c;
					}
				}
			}
		}
	}
	return out;
}
