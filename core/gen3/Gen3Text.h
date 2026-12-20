/* Gen3Text.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Text.kt. */
#ifndef GEN3_TEXT_H
#define GEN3_TEXT_H

#include <stddef.h>
#include <stdint.h>

/** The Gen III (English) character encoding, for names and battle messages read from the game. */

/* The Kotlin's `byteAt: (Int) -> Int`: the byte at index i of the string, called with context. */
typedef int32_t (*Gen3Text_ByteAt)(const void* context, int32_t i);

/* The most bytes Gen3Text_decode writes for max bytes of the game's text, its 0 included: each byte gives at most one
 * character (3 bytes of UTF-8 at most: "…", "♂") or one line break. */
#define Gen3Text_DECODE_BYTES(max, lineBreakLength) \
	((size_t) (max) * ((lineBreakLength) > 3 ? (size_t) (lineBreakLength) : 3u) + 1u)

/**
 * Decodes up to [max] bytes from [byteAt] (an index into the string) until its end mark. Line and paragraph
 * breaks become [lineBreak]; control codes and placeholders are skipped; unknown characters are dropped.
 *
 * C: lineBreak is the Kotlin's default "\n" when NULL. The String goes into out as UTF-8, 0-terminated (outSize
 * bytes; Gen3Text_DECODE_BYTES is always enough; what does not fit is dropped); returns its length.
 */
size_t Gen3Text_decode(int32_t max, const char* lineBreak, Gen3Text_ByteAt byteAt, const void* context, char* out,
                       size_t outSize);

#endif
