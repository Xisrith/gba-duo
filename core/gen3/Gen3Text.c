/* Gen3Text.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Text.kt (object Gen3Text). A Kotlin Char
 * here is its UTF-8 bytes; the game's own bytes stay int32_t. */
#include "Gen3Text.h"

#include <stdbool.h>
#include <string.h>

#define END 0xFF
#define NEWLINE 0xFE
#define PLACEHOLDER 0xFD
#define CONTROL 0xFC
#define PARAGRAPH 0xFB
#define SCROLL 0xFA

/** Bytes after a 0xFC control code, by code (pret's text control codes); codes not listed take one. */
static const struct {
	int32_t code;
	int32_t args;
} CONTROL_ARGS[] = {
	{ 0x04, 3 }, { 0x07, 0 }, { 0x09, 0 }, { 0x0A, 0 }, { 0x0F, 0 }, { 0x15, 0 }, { 0x16, 0 }, { 0x17, 0 }, { 0x18, 0 },
};

/* The map's buildMap, entry by entry in its order (each loop written out); NULL: not in the map. */
static const char* const CHARS[256] = {
	[0x00] = " ",
	[0x1B] = "\xC3\xA9", /* é */
	/* for (i in 0..9) put(0xA1 + i, '0' + i) */
	[0xA1] = "0", [0xA2] = "1", [0xA3] = "2", [0xA4] = "3", [0xA5] = "4",
	[0xA6] = "5", [0xA7] = "6", [0xA8] = "7", [0xA9] = "8", [0xAA] = "9",
	[0xAB] = "!", [0xAC] = "?", [0xAD] = ".", [0xAE] = "-", [0xB0] = "\xE2\x80\xA6", /* … */
	[0xB1] = "\xE2\x80\x9C", /* “ */
	[0xB2] = "\xE2\x80\x9D", /* ” */
	[0xB3] = "\xE2\x80\x98", /* ‘ */
	[0xB4] = "\xE2\x80\x99", /* ’ */
	[0xB5] = "\xE2\x99\x82", /* ♂ */
	[0xB6] = "\xE2\x99\x80", /* ♀ */
	[0xB8] = ",", [0xBA] = "/", [0xF0] = ":",
	/* for (i in 0 until 26) { put(0xBB + i, 'A' + i); put(0xD5 + i, 'a' + i) } */
	[0xBB] = "A", [0xD5] = "a", [0xBC] = "B", [0xD6] = "b", [0xBD] = "C", [0xD7] = "c", [0xBE] = "D", [0xD8] = "d",
	[0xBF] = "E", [0xD9] = "e", [0xC0] = "F", [0xDA] = "f", [0xC1] = "G", [0xDB] = "g", [0xC2] = "H", [0xDC] = "h",
	[0xC3] = "I", [0xDD] = "i", [0xC4] = "J", [0xDE] = "j", [0xC5] = "K", [0xDF] = "k", [0xC6] = "L", [0xE0] = "l",
	[0xC7] = "M", [0xE1] = "m", [0xC8] = "N", [0xE2] = "n", [0xC9] = "O", [0xE3] = "o", [0xCA] = "P", [0xE4] = "p",
	[0xCB] = "Q", [0xE5] = "q", [0xCC] = "R", [0xE6] = "r", [0xCD] = "S", [0xE7] = "s", [0xCE] = "T", [0xE8] = "t",
	[0xCF] = "U", [0xE9] = "u", [0xD0] = "V", [0xEA] = "v", [0xD1] = "W", [0xEB] = "w", [0xD2] = "X", [0xEC] = "x",
	[0xD3] = "Y", [0xED] = "y", [0xD4] = "Z", [0xEE] = "z",
};

/* CONTROL_ARGS[code] ?: 1 */
static int32_t control_args(int32_t code) {
	for (size_t i = 0; i < sizeof(CONTROL_ARGS) / sizeof(CONTROL_ARGS[0]); ++i) {
		if (CONTROL_ARGS[i].code == code) {
			return CONTROL_ARGS[i].args;
		}
	}
	return 1;
}

/* The StringBuilder: out, outSize bytes, the 0 after its length. */
struct Builder {
	char* out;
	size_t size;
	size_t length;
};

static void append(struct Builder* b, const char* text) {
	size_t n = strlen(text);
	if (b->length + n + 1 > b->size) {
		return; /* does not fit: dropped */
	}
	memcpy(b->out + b->length, text, n + 1);
	b->length += n;
}

static bool ends_with(const struct Builder* b, const char* text) {
	size_t n = strlen(text);
	return n <= b->length && memcmp(b->out + b->length - n, text, n) == 0;
}

/* Char.isWhitespace for the characters this can hold: ASCII's (no character of CHARS is one; a line break may be). */
static bool is_whitespace(char c) {
	return c == ' ' || (c >= 0x09 && c <= 0x0D) || (c >= 0x1C && c <= 0x1F);
}

size_t Gen3Text_decode(int32_t max, const char* lineBreak, Gen3Text_ByteAt byteAt, const void* context, char* out,
                       size_t outSize) {
	if (outSize == 0) {
		return 0;
	}
	if (lineBreak == NULL) {
		lineBreak = "\n";
	}
	struct Builder b = { out, outSize, 0 };
	out[0] = 0;
	int32_t i = 0;
	while (i < max) {
		int32_t c = byteAt(context, i) & 0xFF;
		i++;
		bool end = false;
		switch (c) {
		case END:
			end = true;
			break;
		case NEWLINE:
		case PARAGRAPH:
		case SCROLL:
			if (b.length > 0 && !ends_with(&b, lineBreak)) {
				append(&b, lineBreak);
			}
			break;
		case PLACEHOLDER:
			i++;
			break;
		case CONTROL: {
			int32_t code = byteAt(context, i) & 0xFF;
			i += 1 + control_args(code);
			break;
		}
		default:
			if (CHARS[c]) {
				append(&b, CHARS[c]);
			}
			break;
		}
		if (end) {
			break;
		}
	}
	/* .trim() */
	size_t start = 0;
	while (start < b.length && is_whitespace(out[start])) {
		++start;
	}
	size_t stop = b.length;
	while (stop > start && is_whitespace(out[stop - 1])) {
		--stop;
	}
	memmove(out, out + start, stop - start);
	out[stop - start] = 0;
	return stop - start;
}
