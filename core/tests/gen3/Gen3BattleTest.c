/* Gen3BattleTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3BattleTest.kt translated.
 *
 * Ported in step A: textSkipsControlCodesAndBreaksLines alone (Gen3Text). The class's fields (game, encode, the fake
 * ROM, battle, the fake snapshot) and its other 7 tests need Gen3Battle: step B ports them, above this one, in the
 * Kotlin's order. */
#include "t.h"

#include "Gen3Text.h"

static int32_t ints_at(const void* context, int32_t i) {
	return ((const int32_t*) context)[i];
}

TEST(textSkipsControlCodesAndBreaksLines) {
	static const int32_t bytes[] = { 0xC1, 0xE3, 0xFE, 0xFC, 0x01, 0x02, 0xC1, 0xE3, 0xFF };
	int32_t size = (int32_t) (sizeof(bytes) / sizeof(bytes[0]));
	char text[Gen3Text_DECODE_BYTES(sizeof(bytes) / sizeof(bytes[0]), 1)];
	Gen3Text_decode(size, NULL, ints_at, bytes, text, sizeof(text));
	ASSERT_EQ_STR("Go\nGo", text);
}
