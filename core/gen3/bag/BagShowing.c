/* BagShowing.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagShowing.kt (the comments are in
 * BagShowing.h). */
#include "bag/BagShowing.h"

void BagShowing_init(struct BagShowing* s) {
	s->showing = false;
	s->leaving = false;
}

bool BagShowing_step(struct BagShowing* s, enum BagReader_Phase phase, bool onBagScreen, bool mirrored) {
	switch (phase) {
	case BagReader_Phase_LIST:
	case BagReader_Phase_POPUP: {
		bool back = !s->showing;
		s->showing = true;
		s->leaving = false;
		return back;
	}
	case BagReader_Phase_KEEP:
		s->leaving = true;
		break;
	case BagReader_Phase_OTHER:
		if (onBagScreen || mirrored || !s->leaving) {
			s->showing = false;
		}
		break;
	}
	return false;
}

void BagShowing_reset(struct BagShowing* s) {
	s->showing = false;
	s->leaving = false;
}
