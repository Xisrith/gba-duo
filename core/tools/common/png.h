/* png.h: CRC32 and a PNG writer with no library, shared by duo-run and the Gen III test runner (tests/gen3). */
#ifndef DUO_TOOLS_PNG_H
#define DUO_TOOLS_PNG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The CRC32 of PNG and zip over size bytes, continuing from crc (0 to start). */
uint32_t duo_crc32(uint32_t crc, const void* data, size_t size);

/* Writes pixels (w to a row, 0x00RRGGBB in the low 24 bits; the top byte is not written) as an 8-bit RGB PNG whose
 * pixel data is stored, not compressed: no zlib needed. False when out of memory or when the file cannot be
 * written. */
bool duo_png_write(const char* path, const uint32_t* pixels, unsigned w, unsigned h);

#endif
