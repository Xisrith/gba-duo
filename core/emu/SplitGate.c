/* SplitGate.c: translated from app/src/main/java/com/khumam/gbaduo/emu/SplitGate.kt (the comments are in
 * SplitGate.h, as the Kotlin has them). */
#include "SplitGate.h"

void SplitGate_init(struct SplitGate* gate) {
	gate->band = SplitGate_NONE;
	gate->candidate = SplitGate_NONE;
	gate->streak = 0;
}

void SplitGate_step(struct SplitGate* gate, int32_t asked) {
	if (asked == gate->band) {
		gate->candidate = gate->band;
		gate->streak = 0;
		return;
	}
	if (asked != gate->candidate) {
		gate->candidate = asked;
		gate->streak = 0;
	}
	gate->streak++;
	int32_t needed = gate->band == SplitGate_NONE ? SplitGate_ON_FRAMES : SplitGate_OFF_FRAMES;
	if (gate->streak >= needed) {
		gate->band = gate->candidate;
		gate->streak = 0;
	}
}

void SplitGate_reset(struct SplitGate* gate) {
	gate->band = SplitGate_NONE;
	gate->candidate = SplitGate_NONE;
	gate->streak = 0;
}

/* (y shl 16) or (rows and 0xFFFF), with Int's wrap-around: shifted as unsigned, so no y is undefined. */
int32_t SplitGate_pack(int32_t y, int32_t rows) {
	return (int32_t) (((uint32_t) y << 16) | ((uint32_t) rows & 0xFFFFu));
}

/* band ushr 16 */
int32_t SplitGate_y(int32_t band) {
	return (int32_t) ((uint32_t) band >> 16);
}

int32_t SplitGate_rows(int32_t band) {
	return band & 0xFFFF;
}
