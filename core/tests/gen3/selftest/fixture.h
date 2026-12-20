/* fixture.h: the runner's self-test (tests/README.md): what fixture.c writes and SelfTest.c expects to read back.
 * Nothing here comes from a game. */
#ifndef GEN3_SELFTEST_FIXTURE_H
#define GEN3_SELFTEST_FIXTURE_H

#include <stddef.h>
#include <stdint.h>

#define FIXTURE_W 7u
#define FIXTURE_H 5u

/* The picture "SelfTest/gradient": every pixel another colour, one of them (1, 1) half transparent, so that a
 * comparison of 24 bits would not do. */
static inline uint32_t fixture_pixel(unsigned x, unsigned y) {
	uint32_t alpha = x == 1 && y == 1 ? 0x80u : 0xFFu;
	return (alpha << 24) | ((x * 30u) << 16) | ((y * 50u) << 8) | (x + y);
}

/* The text "SelfTest/words". */
#define FIXTURE_WORDS "one 1\ntwo 2\nthree 3\n"

/* The bytes of the fixture's capture and ROM files: byte i of a file with this seed. */
static inline uint8_t fixture_byte(size_t i, unsigned seed) {
	return (uint8_t) ((i * 7u + (i >> 8) * 13u + seed) & 0xFF);
}

#define FIXTURE_SNAP_SEED 3u
#define FIXTURE_RAM_SEED 5u
#define FIXTURE_ROM_SEED 9u
#define FIXTURE_ROM_BYTES 1024u
#define FIXTURE_SNAP_FRAME 0x0102030405060708ull
#define FIXTURE_SNAP_BAND_ROWS 48u
#define FIXTURE_SNAP_FLAGS 3u

#endif
