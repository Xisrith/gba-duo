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
	if (mem->band && offset >= Snapshot_OFF_BAND &&
	    offset - Snapshot_OFF_BAND < (int32_t) (GEN3_BAND_WIDTH * GEN3_BAND_MAX_ROWS * 4u)) {
		return mem->band[offset - Snapshot_OFF_BAND];
	}
	return 0;
}
