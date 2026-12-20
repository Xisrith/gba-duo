/* gen3_mem.h: the game's memory as the Gen III frontend reads it (docs/rewrite-spec.md 6.4): pointers, never mGBA
 * directly, so the painters can read the running game on the emulation thread or a copy of it on another thread,
 * and the tests can read a capture file. Read-only: nothing in core/gen3 writes to game memory.
 *
 * The parts are the ones the old app's snapshot held (app/src/main/cpp/snapshot.h, gen3/Snapshot.kt), each at its
 * GBA address. Milestone 2a put this here for the test runner's capture loader (tests/gen3); the translation of
 * step A may change it. */
#ifndef GEN3_MEM_H
#define GEN3_MEM_H

#include <stddef.h>
#include <stdint.h>

#define GEN3_IWRAM_SIZE 0x8000u
#define GEN3_EWRAM_SIZE 0x40000u
#define GEN3_VRAM_SIZE 0x18000u
#define GEN3_PALETTE_SIZE 0x400u
#define GEN3_OAM_SIZE 0x400u
#define GEN3_BAND_WIDTH 240u
#define GEN3_BAND_MAX_ROWS 160u

struct Gen3Mem {
	const uint8_t* iwram;   /* 0x03000000, GEN3_IWRAM_SIZE bytes */
	const uint8_t* ewram;   /* 0x02000000, GEN3_EWRAM_SIZE bytes */
	const uint8_t* vram;    /* 0x06000000, GEN3_VRAM_SIZE bytes */
	const uint8_t* palette; /* 0x05000000, GEN3_PALETTE_SIZE bytes */
	const uint8_t* oam;     /* 0x07000000, GEN3_OAM_SIZE bytes */
	const uint8_t* rom;     /* 0x08000000, romSize bytes; NULL when no ROM goes with this memory */
	size_t romSize;
	/* The split band as the snapshot held it: bandRows rows of GEN3_BAND_WIDTH pixels, 4 bytes each, in mGBA's
	 * order (0x00BBGGRR as a little-endian value). Room for GEN3_BAND_MAX_ROWS rows. */
	const uint8_t* band;
	uint32_t bandRows;
	uint32_t flags; /* the snapshot's flags: 1 the band is the whole frame (a mirrored menu), 2 the top holds */
	uint64_t frame; /* the game's frame counter when this memory was read */
};

#endif
