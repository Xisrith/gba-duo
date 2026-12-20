/* kotlin.h: the few Kotlin behaviours the translated files need that C has no operator for (core/gen3/README.md).
 * Not a Kotlin source file: each helper says which Kotlin call it stands for, and does exactly what that call does
 * for every input the translated code can give it. */
#ifndef GEN3_KOTLIN_H
#define GEN3_KOTLIN_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/* A Kotlin ByteArray, and a List<Int> of bytes read from the game (each `it.toInt() and 0xFF`): size bytes at data.
 * Bytes read from the ROM and kept are not copied: data points into Gen3Mem.rom, valid while the ROM is loaded.
 * Where the Kotlin uses a byte without `and 0xFF`, the C reads it as (int8_t). */
struct ByteArray {
	const uint8_t* data;
	int32_t size;
};

/* Int + 1 with Kotlin's wrap-around (a streak counted up every loop; C leaves signed overflow undefined). */
static inline int32_t kt_inc(int32_t value) {
	return (int32_t) ((uint32_t) value + 1u);
}

/* Int shr bits: the arithmetic shift (toward minus infinity), bits taken mod 32 as the JVM does. C leaves a right
 * shift of a negative number implementation-defined; this one is defined for every value. */
static inline int32_t kt_shr(int32_t value, int32_t bits) {
	uint32_t n = (uint32_t) bits & 31u;
	return value >= 0 ? (int32_t) ((uint32_t) value >> n) : (int32_t) ~(~(uint32_t) value >> n);
}

/* Int.coerceIn(minimum, maximum). The Kotlin throws when minimum > maximum; every caller here rules that out. */
static inline int32_t kt_coerce_in(int32_t value, int32_t minimum, int32_t maximum) {
	return value < minimum ? minimum : value > maximum ? maximum : value;
}

/* minOf(Float, Float), which is Java's Math.min: NaN if either is NaN, -0.0 below 0.0. */
static inline float kt_min_float(float a, float b) {
	if (isnan(a)) {
		return a;
	}
	if (isnan(b)) {
		return b;
	}
	if (a == 0.0f && b == 0.0f) {
		return signbit(a) ? a : b;
	}
	return a <= b ? a : b;
}

/* Float.toInt(): toward zero, NaN 0, saturated at Int's ends. */
static inline int32_t kt_float_to_int(float value) {
	if (isnan(value)) {
		return 0;
	}
	if (value >= 2147483648.0f) {
		return INT32_MAX;
	}
	if (value <= -2147483648.0f) {
		return INT32_MIN;
	}
	return (int32_t) value;
}

/* Java's Math.round(float), which Kotlin's Float.roundToInt() calls: the nearest Int, halves up (floor(x + 1/2)
 * taken exactly), saturated at Int's ends. NaN gives 0 (roundToInt would throw; no caller here can pass one). */
static inline int32_t kt_round_float(float value) {
	if (isnan(value)) {
		return 0;
	}
	float down = floorf(value);
	/* value - floor(value) is exact for every float: 0 for |value| >= 2^23, where every float is whole. */
	float rounded = value - down >= 0.5f ? down + 1.0f : down;
	return kt_float_to_int(rounded);
}

/* `value in items` for a List or Set of Int / Long (insertion order kept; the first match counts). */
static inline bool kt_contains_i32(const int32_t* items, int32_t size, int32_t value) {
	for (int32_t i = 0; i < size; ++i) {
		if (items[i] == value) {
			return true;
		}
	}
	return false;
}

static inline bool kt_contains_i64(const int64_t* items, int32_t size, int64_t value) {
	for (int32_t i = 0; i < size; ++i) {
		if (items[i] == value) {
			return true;
		}
	}
	return false;
}

#endif
