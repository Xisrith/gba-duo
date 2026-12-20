/* SplitGate.h: translated from app/src/main/java/com/khumam/gbaduo/emu/SplitGate.kt. No mGBA here: the Gen III tests
 * link it without the emulator. */
#ifndef DUO_SPLIT_GATE_H
#define DUO_SPLIT_GATE_H

#include <stdint.h>

/**
 * Keeps the Gen III battle cut steady: a band is taken after [ON_FRAMES] loops in a row asking for the same one,
 * and dropped (or changed) after [OFF_FRAMES] loops in a row asking for something else, so a single odd frame (a fade,
 * a menu opening for a moment) never flips the screens back and forth. Emu thread only.
 *
 * A band is one Int: [pack]ed y and rows, [NONE] for no band.
 */
struct SplitGate {
	/** The band in effect: [NONE] or a [pack]ed one. Read-only outside SplitGate.c (private set). */
	int32_t band;

	int32_t candidate;
	int32_t streak;
};

/* The Kotlin constructor: the initial values. */
void SplitGate_init(struct SplitGate* gate);

/** One loop's answer: [asked] is [NONE] or a [pack]ed band. */
void SplitGate_step(struct SplitGate* gate, int32_t asked);

void SplitGate_reset(struct SplitGate* gate);

/* ---- companion object ---- */

#define SplitGate_NONE 0
#define SplitGate_ON_FRAMES 2
#define SplitGate_OFF_FRAMES 3

int32_t SplitGate_pack(int32_t y, int32_t rows);

int32_t SplitGate_y(int32_t band);

int32_t SplitGate_rows(int32_t band);

#endif
