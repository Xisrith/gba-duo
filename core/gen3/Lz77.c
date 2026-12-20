/* Lz77.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Lz77.kt (object Lz77; the comments are in
 * Lz77.h). */
#include "Lz77.h"

#include <stdlib.h>

uint8_t* Lz77_decompress(const uint8_t* data, int32_t dataSize, int32_t offset, int32_t* size) {
	if ((int64_t) offset + 4 > dataSize || (data[offset] & 0xFF) != 0x10) {
		return NULL;
	}
	int32_t length = (data[offset + 1] & 0xFF) | ((data[offset + 2] & 0xFF) << 8) | ((data[offset + 3] & 0xFF) << 16);
	uint8_t* out = malloc(length > 0 ? (size_t) length : 1u); /* ByteArray(0) is an array too */
	if (!out) {
		return NULL;
	}
	int32_t o = 0;
	int32_t p = offset + 4;
	while (o < length) {
		if (p >= dataSize) {
			free(out);
			return NULL;
		}
		int32_t flags = data[p++] & 0xFF;
		for (int32_t bit = 0; bit < 8; ++bit) {
			if (o >= length) {
				break;
			}
			if ((flags & (0x80 >> bit)) != 0) {
				if (p + 1 >= dataSize) {
					free(out);
					return NULL;
				}
				int32_t b0 = data[p] & 0xFF;
				int32_t b1 = data[p + 1] & 0xFF;
				p += 2;
				int32_t distance = (((b0 & 0xF) << 8) | b1) + 1;
				int32_t count = (b0 >> 4) + 3;
				if (distance > o) {
					free(out);
					return NULL;
				}
				for (int32_t k = 0; k < count; ++k) { /* repeat(count) */
					if (o < length) {
						out[o] = out[o - distance];
						o++;
					}
				}
			} else {
				if (p >= dataSize) {
					free(out);
					return NULL;
				}
				out[o++] = data[p++];
			}
		}
	}
	*size = length;
	return out;
}
