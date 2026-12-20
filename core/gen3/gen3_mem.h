/* gen3_mem.h: the game's memory as the Gen III frontend reads it (docs/rewrite-spec.md 6.4): pointers, never mGBA
 * directly, so the painters can read the running game on the emulation thread or a copy of it on another thread,
 * and the tests can read a capture file. Read-only: nothing in core/gen3 writes to game memory.
 *
 * The parts are the ones the old app's snapshot held (app/src/main/cpp/snapshot.h, gen3/Snapshot.kt), each at its
 * GBA address. Milestone 2a put this here for the test runner's capture loader (tests/gen3); step A added the ROM
 * reader the translated load functions use (gen3_rom_bytes). */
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

/* The ROM reader the Kotlin load functions take, `(Long, Int) -> ByteArray?` (on the device Gen3Native.romBytes,
 * app/src/main/cpp/snapshot.c): length bytes of the ROM from bus address, or NULL when any of them is outside it, the
 * length is negative or there is no ROM. Not a copy: the bytes stay where the ROM is. */
static inline const uint8_t* gen3_rom_bytes(const struct Gen3Mem* mem, int64_t address, int32_t length) {
	if (!mem->rom || length < 0 || address < 0x08000000) {
		return NULL;
	}
	uint64_t offset = (uint64_t) (address - 0x08000000);
	if (offset + (uint64_t) length > mem->romSize) {
		return NULL;
	}
	return mem->rom + offset;
}

/* The bus reads the Kotlin's emu-thread functions take, `read8: (Long) -> Int` and `read32: (Long) -> Long` (on the
 * device Gen3Native.read8 / read32, mGBA's bus; in the Kotlin tests a map or a snapshot, 0 where nothing is): the
 * byte at address in IWRAM, EWRAM or the ROM, 0 anywhere else. Step B added them for Gen3Battle (stepMenus,
 * isBattleScene, levelUpPopup, load). */
static inline int32_t gen3_read8(const struct Gen3Mem* mem, int64_t address) {
	if (address >= 0x03000000 && address < 0x03000000 + (int64_t) GEN3_IWRAM_SIZE) {
		return mem->iwram[address - 0x03000000];
	}
	if (address >= 0x02000000 && address < 0x02000000 + (int64_t) GEN3_EWRAM_SIZE) {
		return mem->ewram[address - 0x02000000];
	}
	const uint8_t* rom = gen3_rom_bytes(mem, address, 1);
	return rom ? rom[0] : 0;
}

/* Four bytes from address, little-endian, each as gen3_read8 reads it (every address the frontend reads this way is
 * a u32's own, 4-aligned, as mGBA's bus read32 wants). */
static inline int64_t gen3_read32(const struct Gen3Mem* mem, int64_t address) {
	return (int64_t) ((uint32_t) gen3_read8(mem, address) | ((uint32_t) gen3_read8(mem, address + 1) << 8) |
	                  ((uint32_t) gen3_read8(mem, address + 2) << 16) | ((uint32_t) gen3_read8(mem, address + 3) << 24));
}

#endif
