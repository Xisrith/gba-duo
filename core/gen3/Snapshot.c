/* Snapshot.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Snapshot.kt (the comments are in Snapshot.h). */
#include "Snapshot.h"

int32_t Snapshot_ramOffset(int64_t address) {
	if (address >= 0x03000000LL && address < 0x03000000LL + Snapshot_IWRAM_SIZE) {
		return Snapshot_OFF_IWRAM + (int32_t) (address - 0x03000000LL);
	}
	if (address >= 0x02000000LL && address < 0x02000000LL + Snapshot_EWRAM_SIZE) {
		return Snapshot_OFF_EWRAM + (int32_t) (address - 0x02000000LL);
	}
	return -1;
}

int32_t Snapshot_get(const struct Gen3Mem* mem, int32_t offset) {
	if (offset >= Snapshot_OFF_IWRAM && offset < Snapshot_OFF_EWRAM) {
		return mem->iwram[offset - Snapshot_OFF_IWRAM];
	}
	if (offset >= Snapshot_OFF_EWRAM && offset < Snapshot_OFF_BAND) {
		return mem->ewram[offset - Snapshot_OFF_EWRAM];
	}
	if (offset >= Snapshot_OFF_BAND && offset < Snapshot_OFF_VRAM) {
		return mem->band ? mem->band[offset - Snapshot_OFF_BAND] : 0;
	}
	if (offset >= Snapshot_OFF_VRAM && offset < Snapshot_OFF_PALETTE) {
		return mem->vram ? mem->vram[offset - Snapshot_OFF_VRAM] : 0;
	}
	if (offset >= Snapshot_OFF_PALETTE && offset < Snapshot_OFF_OAM) {
		return mem->palette ? mem->palette[offset - Snapshot_OFF_PALETTE] : 0;
	}
	if (offset >= Snapshot_OFF_OAM && offset < Snapshot_BYTES) {
		return mem->oam ? mem->oam[offset - Snapshot_OFF_OAM] : 0;
	}
	return 0;
}
