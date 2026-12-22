/* PartyState.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyState.kt (the comments on the
 * types and public functions are in PartyState.h). */
#include "party/PartyState.h"

#include "MenuFade.h"
#include "Snapshot.h"
#include "party/PartyScreenBuilder.h"

#include <string.h>

/* ---- SpriteView, SlotView, PartyView ---- */

bool SpriteView_equals(const struct SpriteView* a, const struct SpriteView* b) {
	return a->x == b->x && a->y == b->y && a->frame == b->frame && a->visible == b->visible;
}

void SlotView_init(struct SlotView* v, bool empty) {
	memset(v, 0, sizeof(*v));
	v->empty = empty;
	v->gender = 255;
}

/* SpriteView? == SpriteView? */
static bool spriteEquals(bool hasA, const struct SpriteView* a, bool hasB, const struct SpriteView* b) {
	if (!hasA || !hasB) {
		return hasA == hasB;
	}
	return SpriteView_equals(a, b);
}

/* List<Int> == List<Int> */
static bool bytesEqual(const uint8_t* a, int32_t aSize, const uint8_t* b, int32_t bSize) {
	return aSize == bSize && (aSize == 0 || memcmp(a, b, (size_t) aSize) == 0);
}

bool SlotView_equals(const struct SlotView* a, const struct SlotView* b) {
	return a->empty == b->empty && a->egg == b->egg && a->iconSpecies == b->iconSpecies &&
	       bytesEqual(a->nickname, a->nicknameSize, b->nickname, b->nicknameSize) && a->level == b->level &&
	       a->hp == b->hp && a->maxHp == b->maxHp && a->ailment == b->ailment && a->gender == b->gender &&
	       a->palFlags == b->palFlags && spriteEquals(a->hasIcon, &a->icon, b->hasIcon, &b->icon) &&
	       spriteEquals(a->hasBall, &a->ball, b->hasBall, &b->ball) &&
	       spriteEquals(a->hasItem, &a->item, b->hasItem, &b->item) &&
	       spriteEquals(a->hasStatus, &a->status, b->hasStatus, &b->status);
}

bool PartyView_equals(const struct PartyView* a, const struct PartyView* b) {
	for (int32_t i = 0; i < 6; ++i) {
		if (!SlotView_equals(&a->slots[i], &b->slots[i])) {
			return false;
		}
	}
	return a->cursor == b->cursor && bytesEqual(a->prompt, a->promptSize, b->prompt, b->promptSize) &&
	       SpriteView_equals(&a->cancelBall, &b->cancelBall) && a->frameType == b->frameType && a->idle == b->idle &&
	       a->promptBox == b->promptBox;
}

const char* PartyMode_name(enum PartyMode mode) {
	switch (mode) {
	case PartyMode_NONE:
		return "NONE";
	case PartyMode_SHOW:
		return "SHOW";
	case PartyMode_POPUP:
		return "POPUP";
	case PartyMode_KEEP:
		return "KEEP";
	}
	return "?";
}

/* ---- PartyReader ---- */

/* ---- the companion's private constants (here before their use) ---- */

static const char* const ORDERS[24] = { "GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA", "AGEM", "AGME", "AEGM", "AEMG",
	"AMGE", "AMEG", "EGAM", "EGMA", "EAGM", "EAMG", "EMGA", "EMAG", "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG" };
#define MON_SIZE 100
#define BOX_SIZE 16
#define SPRITE_SIZE 0x44
#define MAX_SPRITES 64
#define TASKS 16
#define TASK_SIZE 0x28
#define WINDOW_NONE 0xFF
#define PROMPT_MAX 200
#define OPTIONS 0x14

#define MSG_CHOOSE_MON 0
#define MSG_CHOOSE_MON_OR_CANCEL 1
/** The messages the menu chooses with (PARTY_MSG_CHOOSE_MON, _OR_CANCEL, MOVE_TO_WHERE .. GIVE_TO_WHICH_MON, CHOOSE_MON_2). */
static const int32_t CHOOSE_MESSAGES[] = { 0, 1, 3, 4, 5, 6, 15 };
#define CHOOSE_MESSAGES_SIZE 7

#define NIDORAN_F 29
#define NIDORAN_M 32
#define UNOWN 201
#define UNOWN_B 413
#define SPECIES_EGG 412
/* MAIL = 121..132 */
#define MAIL_FIRST 121
#define MAIL_LAST 132

/* private class Ram(buffer): little-endian reads of game addresses. C: the snapshot is the struct Gen3Mem
 * (Snapshot_get); b.limit() is the slot's size (a read past it throws in the Kotlin; no RAM address gets there). */
#define LIMIT Snapshot_BYTES

static int32_t u8(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 ? 0 : Snapshot_get(b, it) & 0xFF;
}

static int32_t s8(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 ? 0 : (int8_t) (uint8_t) Snapshot_get(b, it);
}

static int32_t u16(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 || it + 1 >= LIMIT ? 0 : (Snapshot_get(b, it) | Snapshot_get(b, it + 1) << 8) & 0xFFFF;
}

static int32_t s16(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 || it + 1 >= LIMIT ? 0 : (int16_t) (uint16_t) (Snapshot_get(b, it) | Snapshot_get(b, it + 1) << 8);
}

static int64_t u32(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	if (it < 0 || it + 3 >= LIMIT) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(b, it) | (uint32_t) Snapshot_get(b, it + 1) << 8 |
	                  (uint32_t) Snapshot_get(b, it + 2) << 16 | (uint32_t) Snapshot_get(b, it + 3) << 24);
}

/* fun frame(): Long = b.getLong(Snapshot.OFF_FRAME): C: mem's frame (the slot's header). */
static int64_t ramFrame(const struct Gen3Mem* b) {
	return (int64_t) b->frame;
}

void PartyReader_init(struct PartyReader* r, const struct PartyRelease* release, const struct PartyArt* art,
                      const struct Gen3Game* game, int64_t saveBlock2Ptr) {
	r->release = release;
	r->art = art;
	r->game = game;
	r->saveBlock2Ptr = saveBlock2Ptr;
	r->saveBlock2Fixed = game->ui && game->ui->saveBlock2Fixed;
	r->gMain = game->gMain;
}

/* SaveBlock2: where gSaveBlock2Ptr points, or Ruby / Sapphire's own at its fixed place. */
static int64_t saveBlock2(const struct PartyReader* r, const struct Gen3Mem* s) {
	return r->saveBlock2Fixed ? r->saveBlock2Ptr : u32(s, r->saveBlock2Ptr);
}

int64_t PartyReader_frame(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	(void) r;
	return ramFrame(snapshot);
}

/* cb2 == game.menus?.overworldCb2: false when menus is null. */
static bool isOverworld(const struct PartyReader* r, int64_t cb2) {
	return r->game->menus && cb2 == r->game->menus->overworldCb2;
}

struct PartyScene PartyReader_scene(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	int64_t cb2 = u32(snapshot, r->gMain + 4);
	return (struct PartyScene) {
		.inMenu = cb2 == r->release->initCb2 || cb2 == r->release->updateCb2,
		.home = cb2 == r->game->battleMainCb2 || isOverworld(r, cb2),
	};
}

bool PartyReader_inMenu(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	int64_t it = u32(snapshot, r->gMain + 4);
	return it == r->release->initCb2 || it == r->release->updateCb2;
}

enum PartyMode PartyReader_mode(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	const struct Gen3Mem* s = snapshot;
	int64_t cb2 = u32(s, r->gMain + 4);
	if (cb2 != r->release->initCb2 && cb2 != r->release->updateCb2) {
		return PartyMode_NONE;
	}
	int64_t internal = u32(s, r->release->partyMenuInternal);
	if (internal == 0) {
		return PartyMode_NONE;
	}
	int32_t typeLayout = u8(s, r->release->partyMenu + 8);
	if (((typeLayout >> 4) & 3) != PartyReader_LAYOUT_SINGLE) {
		return PartyMode_NONE;
	}
	if ((u32(s, internal + 8) & 1) != 0) {
		return PartyMode_NONE; // choosing several (battle facilities)
	}
	int64_t task = 0;
	for (int32_t t = 0; t < TASKS; ++t) {
		int64_t base = r->release->tasks + t * TASK_SIZE;
		if (u8(s, base + 4) == 0) {
			continue;
		}
		int64_t func = u32(s, base);
		if (func == r->release->closeTask) {
			return PartyMode_KEEP;
		}
		if (func == r->release->chooseMonTask) {
			task = func;
		}
	}
	if (task != 0) {
		return PartyMode_SHOW;
	}
	// The setup: drawn as it will come up, when it comes up choosing (back from the summary it comes up with the
	// action list: the mirror).
	if (cb2 == r->release->initCb2 &&
	    kt_contains_i32(CHOOSE_MESSAGES, CHOOSE_MESSAGES_SIZE, (int32_t) ((u32(s, internal + 8) >> 18) & 0x3FFF))) {
		return PartyMode_SHOW;
	}
	if (cb2 == r->release->updateCb2) {
		return PartyMode_POPUP;
	}
	return PartyMode_NONE;
}

static bool checksumOk(const struct Gen3Mem* s, int64_t mon);
static bool readMon(const struct PartyReader* r, const struct Gen3Mem* s, int64_t mon, struct SlotView* out);
static bool liveSprites(const struct PartyReader* r, const struct Gen3Mem* s, const struct PartyArt* art, int64_t box,
                        struct SpriteView* out);
static struct SpriteView defaultIcon(const struct PartyArt* art, int32_t slot, bool selected);
static int32_t idleIconFrame(const struct SlotView* m, int64_t frame);
static struct SpriteView defaultBall(const struct PartyArt* art, int32_t slot, bool selected);
static struct SpriteView defaultItem(const struct PartyArt* art, int32_t slot, const struct SlotView* m);
static struct SpriteView defaultStatus(const struct PartyArt* art, int32_t slot, const struct SlotView* m);
static int32_t string(const struct Gen3Mem* s, int64_t address, int32_t max, uint8_t* out);
static struct ByteArray defaultPrompt(const struct Gen3Mem* s, const struct PartyArt* art, int64_t internal,
                                      int32_t action, const struct SlotView* mons, const bool* monsNull);

/* SlotView(empty = true, palFlags = if (release.noMonPalette) PAL_NO_MON else 0) */
static void emptySlot(const struct PartyReader* r, struct SlotView* out) {
	SlotView_init(out, true);
	out->palFlags = r->release->noMonPalette ? PartyReader_PAL_NO_MON : 0;
}

bool PartyReader_read(const struct PartyReader* r, const struct Gen3Mem* snapshot, bool acceptTorn, bool popup,
                      struct PartyView* out) {
	const struct PartyArt* art = r->art;
	if (!art) {
		return false;
	}
	const struct Gen3Mem* s = snapshot;
	int64_t pm = r->release->partyMenu;
	int32_t action = u8(s, pm + 11);
	int32_t slotId = s8(s, pm + 9);
	int32_t slotId2 = s8(s, pm + 10);
	int32_t cursor = action == PartyReader_ACTION_SWITCH || action == PartyReader_ACTION_SOFTBOILED ? slotId2 : slotId;
	int64_t internal = u32(s, r->release->partyMenuInternal);
	int64_t boxes = u32(s, r->release->partyMenuBoxes);
	bool live = u32(s, r->gMain + 4) == r->release->updateCb2 && boxes != 0;
	/* val mons = (0 until 6).map { readMon(..) }: C: monsNull[i] for null */
	struct SlotView mons[6];
	bool monsNull[6];
	for (int32_t it = 0; it < 6; ++it) {
		monsNull[it] = !readMon(r, s, r->release->party + it * MON_SIZE, &mons[it]);
	}
	if (!acceptTorn) {
		for (int32_t it = 0; it < 6; ++it) {
			if (!checksumOk(s, r->release->party + it * MON_SIZE)) {
				return false;
			}
		}
	}
	for (int32_t i = 0; i < 6; ++i) { /* mons.mapIndexed { i, m -> .. } */
		struct SlotView* slot = &out->slots[i];
		if (monsNull[i]) {
			emptySlot(r, slot);
			continue;
		}
		const struct SlotView* m = &mons[i];
		int32_t flags = 0;
		if (i == cursor) {
			flags = flags | PartyReader_PAL_SELECTED;
		}
		if (m->hp == 0) {
			flags = flags | PartyReader_PAL_FAINTED;
		}
		if (action == PartyReader_ACTION_SWITCHING && (i == slotId || i == slotId2)) {
			flags = flags | PartyReader_PAL_SWITCHING;
		}
		if (action == PartyReader_ACTION_SWITCH && (i == slotId || i == slotId2)) {
			flags = flags | PartyReader_PAL_TO_SWITCH;
		}
		if (action == PartyReader_ACTION_SOFTBOILED && i == slotId) {
			flags = flags | PartyReader_PAL_TO_SOFTBOIL;
		}
		struct SpriteView sprites[4];
		bool hasSprites = live && liveSprites(r, s, art, boxes + i * BOX_SIZE, sprites);
		*slot = *m; /* m.copy(..) */
		slot->palFlags = flags;
		slot->icon = hasSprites ? sprites[0] : defaultIcon(art, i, i == cursor);
		slot->hasIcon = true;
		slot->ball = hasSprites ? sprites[2] : defaultBall(art, i, i == cursor);
		slot->hasBall = true;
		slot->item = hasSprites ? sprites[1] : defaultItem(art, i, m);
		slot->hasItem = true;
		slot->status = hasSprites ? sprites[3] : defaultStatus(art, i, m);
		slot->hasStatus = true;
	}
	int32_t window = u8(s, internal + 12 + 1);
	out->cursor = cursor;
	out->idle = false;
	// Under a popup the prompt is the game's own window (gen3/popup prints it into the box).
	if (popup) {
		int32_t frameType = (u16(s, saveBlock2(r, s) + OPTIONS) >> 3) & 0x1F;
		out->cancelBall = (struct SpriteView) { PartyReader_CANCEL_BALL_X - 16, PartyReader_CANCEL_BALL_Y - 16,
			                                    cursor == PartyReader_SLOT_CANCEL ? 1 : 0, true };
		out->promptSize = 0; /* emptyList() */
		out->frameType = frameType;
		out->promptBox = window != WINDOW_NONE;
		return true;
	}
	// The message window's text, once it is up, from gStringVar4 when that holds one of the messages the menu chooses
	// with (other code borrows the buffer for a frame now and then); else the message the menu was opened with.
	bool printed = false; /* printed?.takeIf { .. } != null */
	if (window != WINDOW_NONE) {
		out->promptSize = string(s, r->release->stringVar4, PROMPT_MAX, out->prompt);
		for (int32_t k = 0; k < CHOOSE_MESSAGES_SIZE && !printed; ++k) {
			int32_t it = CHOOSE_MESSAGES[k];
			/* art.actionStrings.getOrNull(it) == p */
			printed = it < PartyArt_ACTION_STRINGS &&
			          bytesEqual(art->actionStrings[it].data, art->actionStrings[it].size, out->prompt, out->promptSize);
		}
	}
	if (!printed) {
		struct ByteArray d = defaultPrompt(s, art, internal, action, mons, monsNull);
		memcpy(out->prompt, d.data, (size_t) d.size); /* at most 127 bytes (PartyView_PROMPT_BYTES) */
		out->promptSize = d.size;
	}
	out->cancelBall = (struct SpriteView) { PartyReader_CANCEL_BALL_X - 16, PartyReader_CANCEL_BALL_Y - 16,
		                                    cursor == PartyReader_SLOT_CANCEL ? 1 : 0, true };
	out->frameType = (u16(s, saveBlock2(r, s) + OPTIONS) >> 3) & 0x1F;
	out->promptBox = false;
	return true;
}

bool PartyReader_readIdle(const struct PartyReader* r, const struct Gen3Mem* snapshot, bool acceptTorn,
                          struct PartyView* out) {
	const struct PartyArt* art = r->art;
	if (!art) {
		return false;
	}
	if (!PartyReader_idle(r, snapshot)) {
		return false;
	}
	const struct Gen3Mem* s = snapshot;
	if (!acceptTorn) {
		for (int32_t it = 0; it < 6; ++it) {
			if (!checksumOk(s, r->release->party + it * MON_SIZE)) {
				return false;
			}
		}
	}
	int64_t frame = PartyReader_frame(r, snapshot);
	for (int32_t i = 0; i < 6; ++i) {
		struct SlotView* slot = &out->slots[i];
		struct SlotView m;
		if (!readMon(r, s, r->release->party + i * MON_SIZE, &m)) {
			emptySlot(r, slot);
			continue;
		}
		*slot = m; /* m.copy(..) */
		slot->palFlags = m.hp == 0 ? PartyReader_PAL_FAINTED : 0;
		slot->icon = defaultIcon(art, i, false);
		slot->icon.frame = idleIconFrame(&m, frame);
		slot->hasIcon = true;
		slot->ball = defaultBall(art, i, false);
		slot->hasBall = true;
		slot->item = defaultItem(art, i, &m);
		slot->hasItem = true;
		slot->status = defaultStatus(art, i, &m);
		slot->hasStatus = true;
	}
	int32_t frameType = (u16(s, saveBlock2(r, s) + OPTIONS) >> 3) & 0x1F;
	out->cursor = PartyReader_NO_CURSOR;
	out->promptSize = 0;
	out->cancelBall = (struct SpriteView) { 0, 0, 0, false };
	out->frameType = frameType;
	out->idle = true;
	out->promptBox = false;
	return true;
}

bool PartyReader_idle(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	int32_t n = u8(snapshot, r->release->partyCount);
	return n >= 1 && n <= 6;
}

enum GameStage PartyReader_stage(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	int64_t cb2 = u32(snapshot, r->gMain + 4);
	if (cb2 == 0 || kt_contains_i64(r->release->preGameCb2s, r->release->preGameCb2sSize, cb2)) {
		return GameStage_PRE_GAME;
	}
	if (isOverworld(r, cb2) || cb2 == r->game->battleMainCb2) {
		return GameStage_FIELD;
	}
	return GameStage_OTHER;
}

bool PartyReader_inBattle(const struct PartyReader* r, const struct Gen3Mem* snapshot) {
	return (u8(snapshot, r->gMain + r->game->inBattleOffset) & 0x02) != 0;
}

/* string(s, address, max): C: into out (max bytes of room), its size returned. */
static int32_t string(const struct Gen3Mem* s, int64_t address, int32_t max, uint8_t* out) {
	int32_t n = 0;
	for (int32_t i = 0; i < max; ++i) {
		int32_t b = u8(s, address + i);
		if (b == 0xFF) {
			break;
		}
		out[n++] = (uint8_t) b;
	}
	return n;
}

/** Before the message window is up (the setup): the message the menu was opened with, as it will print it.
 * C: mons[i] is null where monsNull[i]; the result is a view on the art's message. */
static struct ByteArray defaultPrompt(const struct Gen3Mem* s, const struct PartyArt* art, int64_t internal,
                                      int32_t action, const struct SlotView* mons, const bool* monsNull) {
	int32_t id = (int32_t) ((u32(s, internal + 8) >> 18) & 0x3FFF);
	if (id == MSG_CHOOSE_MON) {
		// ShouldUseChooseMonText: more than one Pokémon able to battle (or sending one out).
		int32_t able = 0;
		for (int32_t i = 0; i < 6; ++i) {
			if (!monsNull[i] && (mons[i].hp != 0 || mons[i].egg)) {
				able++;
			}
		}
		if (action != PartyReader_ACTION_SEND_OUT && able <= 1) {
			id = MSG_CHOOSE_MON_OR_CANCEL;
		}
	}
	/* art.actionStrings.getOrElse(id) { emptyList() } */
	return id >= 0 && id < PartyArt_ACTION_STRINGS ? art->actionStrings[id] : (struct ByteArray) { NULL, 0 };
}

/** The Pokémon's encrypted data adds up to its checksum (an empty slot, all zero, does too). */
static bool checksumOk(const struct Gen3Mem* s, int64_t mon) {
	int64_t key = u32(s, mon) ^ u32(s, mon + 4);
	int64_t sum = 0;
	for (int32_t i = 0; i < 12; ++i) {
		int64_t v = u32(s, mon + 0x20 + i * 4) ^ key;
		sum += (v & 0xFFFF) + (v >> 16);
	}
	return (int32_t) (sum & 0xFFFF) == u16(s, mon + 0x1C);
}

/** One party Pokémon (null: an empty slot): the plain fields, and species / item / egg from its encrypted data.
 * C: false for null, else true and the Pokémon in out. */
static bool readMon(const struct PartyReader* r, const struct Gen3Mem* s, int64_t mon, struct SlotView* out) {
	const struct PartyArt* art = r->art;
	if (!art) {
		return false;
	}
	int64_t personality = u32(s, mon);
	int64_t otId = u32(s, mon + 4);
	int64_t key = personality ^ otId;
	const char* order = ORDERS[(int32_t) (personality % 24)];
	/* fun sub(c: Char): Long = mon + 0x20 + order.indexOf(c) * 12 */
#define sub(c) (mon + 0x20 + (int64_t) (strchr(order, (c)) - order) * 12)
	/* fun dec32(a: Long): Long = s.u32(a) xor key */
#define dec32(a) (u32(s, (a)) ^ key)
	int64_t growth0 = dec32(sub('G'));
	int32_t species = (int32_t) (growth0 & 0xFFFF);
	if (species == 0) {
		return false;
	}
	int64_t ivs = dec32(sub('M') + 4);
	bool egg = ((ivs >> 30) & 1) != 0;
	int32_t flags = u8(s, mon + 0x13);
	bool badEgg = (flags & 1) != 0;
	SlotView_init(out, false);
	if (egg || badEgg) {
		memcpy(out->nickname, art->eggNickname.data, (size_t) art->eggNickname.size); /* at most 63 bytes */
		out->nicknameSize = art->eggNickname.size;
	} else { /* (0 until 10).map { s.u8(mon + 8 + it) }.takeWhile { it != 0xFF } */
		int32_t n = 0;
		while (n < 10 && u8(s, mon + 8 + n) != 0xFF) {
			out->nickname[n] = (uint8_t) u8(s, mon + 8 + n);
			n++;
		}
		out->nicknameSize = n;
	}
	int64_t status = u32(s, mon + 0x50);
	int32_t hp = u16(s, mon + 0x56);
	bool pokerus = (dec32(sub('M')) & 0xF) != 0;
#undef sub
#undef dec32
	int32_t ailment;
	if (hp == 0) {
		ailment = PartyReader_AILMENT_FNT;
	} else if ((status & 0x88) != 0) {
		ailment = 1;
	} else if ((status & 0x40) != 0) {
		ailment = 2;
	} else if ((status & 0x07) != 0) {
		ailment = 3;
	} else if ((status & 0x20) != 0) {
		ailment = 4;
	} else if ((status & 0x10) != 0) {
		ailment = 5;
	} else if (pokerus) {
		ailment = PartyReader_AILMENT_PKRS;
	} else {
		ailment = 0;
	}
	struct PartyArt_Species sp = PartyArt_species(art, species); /* val (name, ratio) */
	struct ByteArray name = sp.first;
	int32_t ratio = sp.second;
	int32_t gender;
	if (egg) {
		gender = 255;
	} else if ((species == NIDORAN_F || species == NIDORAN_M) &&
	           bytesEqual(out->nickname, out->nicknameSize, name.data, name.size)) {
		gender = 255;
	} else if (ratio == 255) {
		gender = 255;
	} else if (ratio == 254) {
		gender = 254;
	} else if (ratio == 0) {
		gender = 0;
	} else if (ratio > (int32_t) (personality & 0xFF)) {
		gender = 254;
	} else {
		gender = 0;
	}
	int32_t iconSpecies;
	if (egg) {
		iconSpecies = SPECIES_EGG;
	} else if (species == UNOWN) {
		int64_t p = personality;
		int64_t letter = (((p & 0x3000000) >> 18) | ((p & 0x30000) >> 12) | ((p & 0x300) >> 6) | (p & 3)) % 0x1C;
		iconSpecies = letter == 0 ? UNOWN : UNOWN_B - 1 + (int32_t) letter;
	} else {
		iconSpecies = species;
	}
	out->egg = egg;
	out->iconSpecies = iconSpecies;
	out->level = u8(s, mon + 0x54);
	out->hp = hp;
	out->maxHp = u16(s, mon + 0x58);
	out->ailment = ailment;
	out->gender = gender;
	int32_t held = (int32_t) (growth0 >> 16); /* growth0 is a u32: held is 0..0xFFFF */
	out->item = (struct SpriteView) { 0, 0, held >= MAIL_FIRST && held <= MAIL_LAST ? 1 : 0, (growth0 >> 16) != 0 };
	out->hasItem = true;
	return true;
}

/** The slot's four sprites from gSprites (icon, held item, ball, status): where the game has them now, their frame, whether they show.
 * C: false for null, else true and the four in out. */
static bool liveSprites(const struct PartyReader* r, const struct Gen3Mem* s, const struct PartyArt* art, int64_t box,
                        struct SpriteView* out) {
	int32_t ids[4];
	for (int32_t it = 0; it < 4; ++it) {
		ids[it] = u8(s, box + 9 + it);
	}
	for (int32_t it = 0; it < 4; ++it) {
		if (ids[it] >= MAX_SPRITES) {
			return false;
		}
	}
	for (int32_t k = 0; k < 4; ++k) {
		int32_t id = ids[k];
		int64_t sp = r->release->sprites + id * SPRITE_SIZE;
		int32_t x = s16(s, sp + 0x20) + s16(s, sp + 0x24) + s8(s, sp + 0x28);
		int32_t y = s16(s, sp + 0x22) + s16(s, sp + 0x26) + s8(s, sp + 0x29);
		int32_t animNum = u8(s, sp + 0x2A);
		int32_t cmd = u8(s, sp + 0x2B);
		bool visible = (u8(s, sp + 0x3E) & 0x05) == 0x01; // inUse, not invisible
		int32_t frame;
		if (k == 0) {
			// The icon's image: UpdateMonIconFrame copies frame cmd n and steps to n + 1 (a jump back sets 0).
			frame = PartyArt_animFrame(art, u32(s, sp + 8), animNum, cmd == 0 ? 1 : cmd - 1);
		} else {
			frame = animNum; // ball: 0 closed, 1 open; item: 0 item, 1 mail; status: its icon
		}
		out[k] = (struct SpriteView) { x, y, frame, visible };
	}
	return true;
}

/* coords(art, slot, k) = spriteCoords[slot][k * 2] to spriteCoords[slot][k * 2 + 1] */
static void coords(const struct PartyArt* art, int32_t slot, int32_t k, int32_t* x, int32_t* y) {
	*x = art->spriteCoords[slot][k * 2];
	*y = art->spriteCoords[slot][k * 2 + 1];
}

// While the menu sets up (no sprites yet): where AnimatePartySlot puts them.
static struct SpriteView defaultIcon(const struct PartyArt* art, int32_t slot, bool selected) {
	int32_t x, y;
	coords(art, slot, 0, &x, &y);
	int32_t dx = selected || x == 16 ? 0 : -4;
	int32_t dy = !selected && x == 16 ? -4 : 0;
	return (struct SpriteView) { x + dx - 16, y + dy - 16, 0, true };
}

/* Gen III party menu (sMonIconAnimCmds): 2-frame icon bounce at HP-based speeds, synced to the frame counter.
 * Green HP (> 50%, hpBarLevel 3..4): 8 frames per toggle; yellow (2): 16; red (1): 32; fainted (0) or egg: static. */
static int32_t idleIconFrame(const struct SlotView* m, int64_t frame) {
	if (m->egg || m->hp <= 0 || m->maxHp <= 0) {
		return 0;
	}
	int32_t shift;
	switch (PartyScreenBuilder_hpBarLevel(m->hp, m->maxHp)) {
	case 3:
	case 4:
		shift = 3; // 8 frames per toggle
		break;
	case 2:
		shift = 4; // 16 frames per toggle
		break;
	case 1:
		shift = 5; // 32 frames per toggle
		break;
	default:
		return 0;
	}
	return (int32_t) (((uint64_t) frame >> shift) & 1u);
}

static struct SpriteView defaultBall(const struct PartyArt* art, int32_t slot, bool selected) {
	int32_t x, y;
	coords(art, slot, 3, &x, &y);
	return (struct SpriteView) { x - 16, y - 16, selected ? 1 : 0, true };
}

static struct SpriteView defaultItem(const struct PartyArt* art, int32_t slot, const struct SlotView* m) {
	int32_t x, y;
	coords(art, slot, 1, &x, &y);
	if (!m->hasItem) { /* val held = m.item ?: return .. */
		return (struct SpriteView) { x - 4, y - 4, 0, false };
	}
	const struct SpriteView* held = &m->item;
	return (struct SpriteView) { x - 4, y - 4, held->frame, held->visible };
}

static struct SpriteView defaultStatus(const struct PartyArt* art, int32_t slot, const struct SlotView* m) {
	int32_t x, y;
	coords(art, slot, 2, &x, &y);
	bool shown = m->ailment != 0 && m->ailment != PartyReader_AILMENT_PKRS;
	return (struct SpriteView) { x - 16, y - 4, shown ? m->ailment - 1 : 0, shown };
}

/* ---- PartyAction, PartyScene, PartyPolicy ---- */

const char* PartyAction_name(enum PartyAction action) {
	switch (action) {
	case PartyAction_DRAW:
		return "DRAW";
	case PartyAction_FILL:
		return "FILL";
	case PartyAction_MIRROR:
		return "MIRROR";
	}
	return "?";
}

bool PartyScene_equals(const struct PartyScene* a, const struct PartyScene* b) {
	return a->inMenu == b->inMenu && a->home == b->home;
}

enum PartyAction PartyPolicy_decide(enum PartyMode mode, struct PartyScene scene, bool showing, bool involved,
                                    int32_t fade) {
	if (mode == PartyMode_SHOW || mode == PartyMode_POPUP) {
		return PartyAction_DRAW;
	}
	if (mode == PartyMode_KEEP && showing) {
		return PartyAction_DRAW;
	}
	if (involved && (fade >= MenuFade_FULL || (!scene.inMenu && scene.home))) {
		return PartyAction_FILL;
	}
	return PartyAction_MIRROR;
}

/* ---- GameLoaded ---- */

void GameLoaded_init(struct GameLoaded* g) {
	g->loaded = false;
}

void GameLoaded_step(struct GameLoaded* g, enum GameStage stage) {
	switch (stage) {
	case GameStage_PRE_GAME:
		g->loaded = false;
		break;
	case GameStage_FIELD:
		g->loaded = true;
		break;
	case GameStage_OTHER:
		break;
	}
}
