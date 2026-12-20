/* Lz77.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Lz77.kt. */
#ifndef GEN3_LZ77_H
#define GEN3_LZ77_H

#include <stdint.h>

/** The GBA BIOS's LZ77 (type 0x10), as the games compress their art. */

/**
 * Decompresses the stream at [offset] in [data]; null if it isn't one (or runs past the end).
 *
 * C: data is dataSize bytes (the Kotlin ByteArray, here usually a slice of the ROM); offset is the Kotlin's default 0
 * when the caller has none. The result is allocated (free it), *size its length; NULL for null. Called while a game
 * loads, never per frame.
 */
uint8_t* Lz77_decompress(const uint8_t* data, int32_t dataSize, int32_t offset, int32_t* size);

#endif
