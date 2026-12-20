/* fixture.c: writes the folders the runner's self-test runs on (selftest.cmake), so the self-test needs no game
 * file and no Kotlin run:
 *
 *   <dir>/reference      a reference as the Kotlin tests write one (app/src/test/.../gen3/Reference.kt): two
 *                        pictures, a text, the manifest
 *   <dir>/reference-bad  one with a picture whose pixels are not the manifest's, and one whose file is missing
 *   <dir>/captures       a snapshot, a RAM dump, a snapshot cut short
 *   <dir>/roms           a file with Emerald's ROM name
 *
 * This is the only C code that writes reference files, and only these: the real reference comes from the Kotlin
 * tests alone. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "fixture.h"

#include "png.h"
#include "t.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_directory(path) _mkdir(path)
#else
#include <sys/stat.h>
#define make_directory(path) mkdir(path, 0777)
#endif

static const char* g_dir;

static FILE* open_file(const char* name) {
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s", g_dir, name);
	for (char* at = path + strlen(g_dir) + 1; *at; ++at) {
		if (*at == '/') {
			*at = 0;
			make_directory(path);
			*at = '/';
		}
	}
	FILE* file = fopen(path, "wb");
	if (!file) {
		fprintf(stderr, "fixture: cannot write %s\n", path);
		exit(1);
	}
	return file;
}

static void put32le(uint8_t* to, uint32_t value) {
	to[0] = (uint8_t) value;
	to[1] = (uint8_t) (value >> 8);
	to[2] = (uint8_t) (value >> 16);
	to[3] = (uint8_t) (value >> 24);
}

/* Writes <reference>/<key>.pix and returns the CRC32 of its pixel bytes. */
static uint32_t picture_write(const char* reference, const char* key, const uint32_t* pixels, unsigned w, unsigned h) {
	char name[512];
	snprintf(name, sizeof(name), "%s/%s.pix", reference, key);
	size_t size = 16 + (size_t) w * h * 4;
	uint8_t* bytes = malloc(size);
	if (!bytes) {
		exit(1);
	}
	memcpy(bytes, "DPIX", 4);
	put32le(bytes + 4, 1);
	put32le(bytes + 8, w);
	put32le(bytes + 12, h);
	for (size_t i = 0; i < (size_t) w * h; ++i) {
		put32le(bytes + 16 + i * 4, pixels[i]);
	}
	FILE* file = open_file(name);
	fwrite(bytes, 1, size, file);
	fclose(file);
	uint32_t crc = duo_crc32(0, bytes + 16, size - 16);
	free(bytes);
	return crc;
}

static void bytes_write(const char* name, size_t size, unsigned seed, const uint8_t* header, size_t headerSize) {
	uint8_t* bytes = malloc(size);
	if (!bytes) {
		exit(1);
	}
	for (size_t i = 0; i < size; ++i) {
		bytes[i] = fixture_byte(i, seed);
	}
	if (headerSize) {
		memcpy(bytes, header, headerSize);
	}
	FILE* file = open_file(name);
	fwrite(bytes, 1, size, file);
	fclose(file);
	free(bytes);
}

int main(int argc, char** argv) {
	if (argc != 2) {
		fprintf(stderr, "gen3-selftest-fixture DIR\n");
		return 2;
	}
	g_dir = argv[1];
	make_directory(g_dir);

	uint32_t gradient[FIXTURE_W * FIXTURE_H];
	for (unsigned y = 0; y < FIXTURE_H; ++y) {
		for (unsigned x = 0; x < FIXTURE_W; ++x) {
			gradient[y * FIXTURE_W + x] = fixture_pixel(x, y);
		}
	}
	const uint32_t square[4] = { 0xFF000000u, 0xFFFFFFFFu, 0x00000000u, 0x12345678u };
	const char* words = FIXTURE_WORDS;
	uint32_t wordsCrc = duo_crc32(0, words, strlen(words));

	/* the manifest: sorted by name */
	uint32_t gradientCrc = picture_write("reference", "SelfTest/gradient", gradient, FIXTURE_W, FIXTURE_H);
	uint32_t squareCrc = picture_write("reference", "SelfTest/never_compared", square, 2, 2);
	FILE* file = open_file("reference/SelfTest/words.txt");
	fputs(words, file);
	fclose(file);
	file = open_file("reference/manifest.txt");
	fprintf(file, "SelfTest/gradient.pix %u %u %08X\n", FIXTURE_W, FIXTURE_H, (unsigned) gradientCrc);
	fprintf(file, "SelfTest/never_compared.pix 2 2 %08X\n", (unsigned) squareCrc);
	fprintf(file, "SelfTest/words.txt %u %08X\n", (unsigned) strlen(words), (unsigned) wordsCrc);
	fclose(file);

	picture_write("reference-bad", "SelfTest/damaged", square, 2, 2);
	picture_write("reference-bad", "SelfTest/gradient", gradient, FIXTURE_W, FIXTURE_H);
	file = open_file("reference-bad/manifest.txt");
	fprintf(file, "SelfTest/damaged.pix 2 2 %08X\n", (unsigned) (squareCrc ^ 1u));
	fprintf(file, "SelfTest/gradient.pix %u %u %08X\n", FIXTURE_W, FIXTURE_H, (unsigned) gradientCrc);
	fprintf(file, "SelfTest/no_file.pix 2 2 %08X\n", (unsigned) squareCrc);
	fclose(file);

	uint8_t header[16];
	put32le(header, (uint32_t) FIXTURE_SNAP_FRAME);
	put32le(header + 4, (uint32_t) (FIXTURE_SNAP_FRAME >> 32));
	put32le(header + 8, FIXTURE_SNAP_BAND_ROWS);
	put32le(header + 12, FIXTURE_SNAP_FLAGS);
	bytes_write("captures/folder/made_up.snap", T_SNAPSHOT_BYTES, FIXTURE_SNAP_SEED, header, sizeof(header));
	bytes_write("captures/made_up.ram", GEN3_IWRAM_SIZE + GEN3_EWRAM_SIZE, FIXTURE_RAM_SEED, NULL, 0);
	bytes_write("captures/cut_short.snap", 100, FIXTURE_SNAP_SEED, NULL, 0);
	bytes_write("roms/Pokemon - Emerald Version (USA, Europe).gba", FIXTURE_ROM_BYTES, FIXTURE_ROM_SEED, NULL, 0);
	return 0;
}
