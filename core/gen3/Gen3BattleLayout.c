/* Gen3BattleLayout.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3BattleLayout.kt; step A's part
 * (Gen3BattleLayout.h): BattleWindows' companion. Its private functions are macros here, so the three values are
 * constants built the same way. */
#include "Gen3BattleLayout.h"

/* BandWindow(left, right, borderX, borderTop, borderBottom), interiorRight and mirrorRight at their defaults. */
#define BandWindow(left, right, borderX, borderTop, borderBottom) \
	{ (left), (right), (borderX), (borderTop), (borderBottom), (right) - (borderX), false }

/* menus(split, movesSplit): Triple(actions, moves, info), here the three fields. */
#define menus(split, movesSplit) \
	.actions = BandWindow((split), 240, 6, 6, 6), \
	.moves = BandWindow(0, (movesSplit), 6, 6, 6), \
	.moveInfo = BandWindow((movesSplit), 240, 6, 6, 6)

#define of(messageBorderY, split, movesSplit) \
	{ \
		.messageBeside = { 0, 240, 8, (messageBorderY), (messageBorderY), (split), true }, \
		.messageAlone = BandWindow(0, 240, 8, (messageBorderY), (messageBorderY)), \
		menus((split), (movesSplit)), \
	}

const struct BattleWindows BattleWindows_FRLG = of(7, 120, 160);
const struct BattleWindows BattleWindows_EMERALD = of(5, 120, 160);
const struct BattleWindows BattleWindows_RS = of(5, 136, 176);
