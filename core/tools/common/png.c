/* png.c: see png.h. */
#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t g_crcTable[256];

uint32_t duo_crc32(uint32_t crc, const void* data, size_t size) {
	if (!g_crcTable[1]) {
		for (uint32_t i = 0; i < 256; ++i) {
			uint32_t value = i;
			for (int bit = 0; bit < 8; ++bit) {
				value = (value >> 1) ^ (0xEDB88320u & (0u - (value & 1)));
			}
			g_crcTable[i] = value;
		}
	}
	const uint8_t* bytes = data;
	crc = ~crc;
	for (size_t i = 0; i < size; ++i) {
		crc = g_crcTable[(crc ^ bytes[i]) & 0xFF] ^ (crc >> 8);
	}
	return ~crc;
}

static void put32be(uint8_t* to, uint32_t value) {
	to[0] = (uint8_t) (value >> 24);
	to[1] = (uint8_t) (value >> 16);
	to[2] = (uint8_t) (value >> 8);
	to[3] = (uint8_t) value;
}

static uint8_t* png_chunk(uint8_t* to, const char* type, const uint8_t* data, size_t size) {
	put32be(to, (uint32_t) size);
	memcpy(to + 4, type, 4);
	if (size) {
		memcpy(to + 8, data, size);
	}
	put32be(to + 8 + size, duo_crc32(0, to + 4, size + 4));
	return to + 12 + size;
}

bool duo_png_write(const char* path, const uint32_t* pixels, unsigned w, unsigned h) {
	size_t rowBytes = 1 + (size_t) w * 3;
	size_t rawSize = rowBytes * h;
	size_t blocks = (rawSize + 65534) / 65535;
	size_t streamSize = 2 + blocks * 5 + rawSize + 4;
	uint8_t* raw = malloc(rawSize ? rawSize : 1);
	uint8_t* stream = malloc(streamSize);
	uint8_t* file = malloc(8 + (12 + 13) + (12 + streamSize) + 12);
	if (!raw || !stream || !file) {
		free(raw);
		free(stream);
		free(file);
		return false;
	}
	uint32_t adlerA = 1, adlerB = 0;
	for (unsigned y = 0; y < h; ++y) {
		uint8_t* row = raw + rowBytes * y;
		row[0] = 0;
		for (unsigned x = 0; x < w; ++x) {
			uint32_t pixel = pixels[(size_t) y * w + x];
			row[1 + x * 3] = (uint8_t) (pixel >> 16);
			row[2 + x * 3] = (uint8_t) (pixel >> 8);
			row[3 + x * 3] = (uint8_t) pixel;
		}
		for (size_t i = 0; i < rowBytes; ++i) {
			adlerA = (adlerA + row[i]) % 65521;
			adlerB = (adlerB + adlerA) % 65521;
		}
	}
	uint8_t* to = stream;
	*to++ = 0x78;
	*to++ = 0x01;
	for (size_t at = 0; at < rawSize; at += 65535) {
		size_t length = rawSize - at < 65535 ? rawSize - at : 65535;
		*to++ = at + length == rawSize;
		*to++ = (uint8_t) length;
		*to++ = (uint8_t) (length >> 8);
		*to++ = (uint8_t) ~length;
		*to++ = (uint8_t) (~length >> 8);
		memcpy(to, raw + at, length);
		to += length;
	}
	put32be(to, (adlerB << 16) | adlerA);

	uint8_t header[13] = { 0 };
	put32be(header, w);
	put32be(header + 4, h);
	header[8] = 8; /* bits a channel */
	header[9] = 2; /* RGB */
	memcpy(file, "\x89PNG\r\n\x1a\n", 8);
	uint8_t* end = png_chunk(file + 8, "IHDR", header, sizeof(header));
	end = png_chunk(end, "IDAT", stream, streamSize);
	end = png_chunk(end, "IEND", NULL, 0);
	FILE* out = fopen(path, "wb");
	size_t size = (size_t) (end - file);
	bool ok = out && fwrite(file, 1, size, out) == size;
	if (out && fclose(out) != 0) {
		ok = false;
	}
	free(raw);
	free(stream);
	free(file);
	return ok;
}
