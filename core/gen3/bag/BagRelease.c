/* BagRelease.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagRelease.kt (the comments on the fields
 * are in BagRelease.h). */
#include "bag/BagRelease.h"

#include <string.h>

/* setOf(a, b): the Set's items in their order, and their count (a constant table). */
#define SET(field, ...) \
	.field = (const int64_t[]) { __VA_ARGS__ }, \
	.field##Size = (int32_t) (sizeof((const int64_t[]) { __VA_ARGS__ }) / sizeof(int64_t))

/* private fun frlg(...): the Kotlin's parameters in its order; exits is the Set's items in parentheses. */
#define frlg(bagRun_, listTask_, switchTask_, exits, items_, icons, bgTiles_, bgMap_, bgPal, bgFemale, bagMale_, \
             bagFemale_, bagPal, windowPal, arrowTiles_, arrowPal, pocketNames_, cancel, closeBag, times_, selector_, \
             select) \
	{ \
		.kind = BagRelease_Kind_FRLG, .bagRun = (bagRun_), .tasks = 0x03005090, .state = 0x0203ACFC, \
		.pockets = 0x0203988C, \
		.saveBlock1Ptr = 0x03005008, .saveBlock2Ptr = 0x0300500C, .registeredOffset = 0x296, .keyOffset = 0xF20, \
		.listTask = (listTask_), .switchTask = (switchTask_), SET(exitTasks, frlg_items exits), .items = (items_), \
		.iconTable = (icons), .iconCount = 376, \
		.bgTiles = (bgTiles_), .bgMap = (bgMap_), .bgPalette = (bgPal), .bgPaletteFemale = (bgFemale), \
		.bagMale = (bagMale_), .bagFemale = (bagFemale_), .bagPalette = (bagPal), .windowPalette = (windowPal), \
		.arrowTiles = (arrowTiles_), .arrowPalette = (arrowPal), .pocketNames = (pocketNames_), .pocketCount = 3, \
		.cancelLabel = (cancel), .cancelDescription = (closeBag), .times = (times_), .selector = (selector_), \
		.selectIcon = (select), \
		.sprites = 0x0202063C, .bagSpriteId = 0x02039878, \
	}
/* (a, b) to a, b: the exits' parentheses taken off. */
#define frlg_items(...) __VA_ARGS__

const struct BagRelease BagRelease_FIRERED_11 = frlg(
	/* bagRun */ 0x08107F59, /* listTask */ 0x08108F85, /* switchTask */ 0x08109311, /* exits */ (0x08108BC9LL, 0x08108C05LL),
	/* items */ 0x083DB098, /* icons */ 0x083D4304, /* bgTiles */ 0x08E830CC, /* bgMap */ 0x08E832C0, /* bgPal */ 0x08E835B4,
	/* bgFemale */ 0x08E83604, /* bagMale */ 0x08E8362C, /* bagFemale */ 0x08E83DBC, /* bagPal */ 0x08E84560,
	/* windowPal */ 0x084530F8, /* arrowTiles */ 0x08463388, /* arrowPal */ 0x08463368, /* pocketNames */ 0x08452D5C,
	/* cancel */ 0x08416231, /* closeBag */ 0x08416365, /* times */ 0x08416329, /* selector */ 0x084162AB, /* select */ 0x08452FDC);

const struct BagRelease BagRelease_LEAFGREEN_11 = frlg(
	/* bagRun */ 0x08107F31, /* listTask */ 0x08108F5D, /* switchTask */ 0x081092E9, /* exits */ (0x08108BA1LL, 0x08108BDDLL),
	/* items */ 0x083DAED4, /* icons */ 0x083D4140, /* bgTiles */ 0x08E8314C, /* bgMap */ 0x08E83340, /* bgPal */ 0x08E83634,
	/* bgFemale */ 0x08E83684, /* bagMale */ 0x08E836AC, /* bagFemale */ 0x08E83E3C, /* bagPal */ 0x08E845E0,
	/* windowPal */ 0x08452B28, /* arrowTiles */ 0x08462DB8, /* arrowPal */ 0x08462D98, /* pocketNames */ 0x0845278C,
	/* cancel */ 0x0841606D, /* closeBag */ 0x084161A1, /* times */ 0x08416165, /* selector */ 0x084160E7, /* select */ 0x08452A0C);

const struct BagRelease BagRelease_EMERALD = {
	.kind = BagRelease_Kind_EMERALD, .bagRun = 0x081AAD5D, .tasks = 0x03005E00, .state = 0x0203CE58, .pockets = 0x02039DD8,
	.saveBlock1Ptr = 0x03005D8C, .saveBlock2Ptr = 0x03005D90, .registeredOffset = 0x496, .keyOffset = 0xAC,
	.listTask = 0x081ABD29, .switchTask = 0x081AC10D, SET(exitTasks, 0x081AB8F9LL, 0x081AB931LL),
	.items = 0x085839A0, .iconTable = 0x08614410, .iconCount = 378,
	.bgTiles = 0x08D9A620, .bgMap = 0x08D9A88C, .bgPalette = 0x08D9A588, .bgPaletteFemale = 0x08D9A5D4,
	.bagMale = 0x08D98E84, .bagFemale = 0x08D99A00, .bagPalette = 0x08D9A560, .windowPalette = 0,
	.arrowTiles = 0x086142C8, .arrowPalette = 0x086142A8, .pocketNames = 0x085E91FC, .pocketCount = 5,
	.cancelLabel = 0x085E8DB4, .cancelDescription = 0, .times = 0x085E8DA0, .selector = 0x085E8D60,
	.selectIcon = 0x086140A4, .sprites = 0x02020630, .bagMenuPtr = 0x0203CE54, .returnTo = 0x085E91C0, .returnToPlaces = 0x085E9180,
	.tmhmMoves = 0x08616040, .moveNames = 0x0831977C, .tmFormat = 0x085E9210, .hmFormat = 0x085E921A,
	.hmIcon = 0x08DC6378, .ballTiles = 0x0857F584, .ballPalette = 0x0857F564,
};

const struct BagRelease* BagRelease_of(const char* gameName) {
	if (strcmp(gameName, "FireRed 1.1") == 0) {
		return &BagRelease_FIRERED_11;
	}
	if (strcmp(gameName, "LeafGreen 1.1") == 0) {
		return &BagRelease_LEAFGREEN_11;
	}
	if (strcmp(gameName, "Emerald") == 0) {
		return &BagRelease_EMERALD;
	}
	return NULL;
}
