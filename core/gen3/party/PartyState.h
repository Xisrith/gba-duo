/* PartyState.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyState.kt. */
#ifndef GEN3_PARTY_PARTY_STATE_H
#define GEN3_PARTY_PARTY_STATE_H

#include "Gen3Game.h"
#include "gen3_mem.h"
#include "kotlin.h"
#include "party/PartyArt.h"
#include "party/PartyRelease.h"

#include <stdbool.h>
#include <stdint.h>

/** One sprite as the game shows it: top-left corner (GBA screen pixels), the frame (image or tile offset), hidden. */
struct SpriteView {
	int32_t x;
	int32_t y;
	int32_t frame;
	bool visible;
};

/* The data class's ==. */
bool SpriteView_equals(const struct SpriteView* a, const struct SpriteView* b);

/* C: the bound of SlotView.nickname: the egg's name (PartyArt reads it within 64 bytes, so at most 63) or a nickname
 * (10 bytes in the Pokémon). */
#define SlotView_NICKNAME_BYTES 64

/** One party slot as the party menu draws it.
 * C: the SpriteView? fields have has* (false for null). */
struct SlotView {
	bool empty;
	bool egg; /* default false */
	/** Icon species (SPECIES_EGG for an egg, Unown's letter form). */
	int32_t iconSpecies; /* default 0 */
	uint8_t nickname[SlotView_NICKNAME_BYTES]; /* default emptyList() */
	int32_t nicknameSize;
	int32_t level; /* default 0 */
	int32_t hp;    /* default 0 */
	int32_t maxHp; /* default 0 */
	/** AILMENT_*: 0 none, 1 PSN, 2 PAR, 3 SLP, 4 FRZ, 5 BRN, 6 PKRS, 7 FNT. */
	int32_t ailment; /* default 0 */
	/** 0 male, 254 female, 255 none shown (genderless, or a Nidoran with its species name). */
	int32_t gender; /* default 255 */
	/** PARTY_PAL_* flags for the box's colours. */
	int32_t palFlags; /* default 0 */
	struct SpriteView icon; /* default null */
	bool hasIcon;
	struct SpriteView ball; /* default null */
	bool hasBall;
	struct SpriteView item; /* default null */
	bool hasItem;
	struct SpriteView status; /* default null */
	bool hasStatus;
};

/* The constructor SlotView(empty) with every other field its default. */
void SlotView_init(struct SlotView* v, bool empty);

/* The data class's ==: every field (the nickname's items; a null SpriteView equals only null). */
bool SlotView_equals(const struct SlotView* a, const struct SlotView* b);

/* C: the bound of PartyView.prompt: gStringVar4 is read up to PROMPT_MAX (200) bytes; a message of the menu's is at
 * most 127 (PartyArt reads it within 128). */
#define PartyView_PROMPT_BYTES 200

/** Everything the rebuilt party menu's picture depends on; equal values draw the same picture.
 * C: slots is always 6 (the Kotlin's lists are made of 6). */
struct PartyView {
	struct SlotView slots[6];
	/** The slot the game's cursor is on (0..5, 7 CANCEL). */
	int32_t cursor;
	/** The message box's text (the game's bytes); empty: no message box. */
	uint8_t prompt[PartyView_PROMPT_BYTES];
	int32_t promptSize;
	struct SpriteView cancelBall;
	/** The player's window frame (Options > FRAME), for Emerald's message box. */
	int32_t frameType;
	/** The idle party (the overworld's bottom screen): no cursor, no message box, no CANCEL. */
	bool idle; /* default false */
	/**
	 * Under a popup: the message box without text (the game's own prompt window prints into it: gen3/popup), when
	 * the game has its prompt up.
	 */
	bool promptBox; /* default false */
};

/* The data class's ==: every field (lists by their items). */
bool PartyView_equals(const struct PartyView* a, const struct PartyView* b);

/**
 * Reads the party menu from a snapshot (render thread). [PartyMode.SHOW]: the menu is choosing a Pokémon (or setting
 * up to), drawn rebuilt; [PartyMode.POPUP]: the menu's screen with something over it or under way (the action list,
 * its item list, YES / NO, a message, an HP bar counting, a switch's slide), drawn rebuilt with the game's popups over
 * it (gen3/popup); [PartyMode.KEEP]: it is closing, what shows stays; [PartyMode.NONE]: anything else (the summary,
 * the other layouts, choosing several): the mirror.
 */
enum PartyMode { PartyMode_NONE, PartyMode_SHOW, PartyMode_POPUP, PartyMode_KEEP };

const char* PartyMode_name(enum PartyMode mode);

/** The game's screen for [PartyPolicy]: where it is. (Declared here before PartyReader, which makes one.) */
struct PartyScene {
	/** On the party menu's screen (setting up or running). */
	bool inMenu;
	/** Back on the battle scene or the overworld. */
	bool home; /* default false */
};

/** See [PartyReader.stage]. (Declared here before PartyReader, which gives one.) */
enum GameStage { GameStage_PRE_GAME, GameStage_FIELD, GameStage_OTHER };

/* C: art NULL for null; release, art and game stay the caller's. */
struct PartyReader {
	const struct PartyRelease* release;
	const struct PartyArt* art;
	const struct Gen3Game* game;
	int64_t saveBlock2Ptr;
	/** [saveBlock2Ptr] is SaveBlock2 itself (Ruby / Sapphire's gSaveBlock2: Gen3UiAddresses.saveBlock2Fixed). */
	bool saveBlock2Fixed;
	int64_t gMain;
};

/* The constructor. */
void PartyReader_init(struct PartyReader* r, const struct PartyRelease* release, const struct PartyArt* art,
                      const struct Gen3Game* game, int64_t saveBlock2Ptr);

/* C: the snapshot's frame counter (the slot's header: mem's frame). */
int64_t PartyReader_frame(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/** The game's screen as [PartyPolicy] sees it. */
struct PartyScene PartyReader_scene(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/** The game is on the party menu's screen (setting up or running), whatever it is doing there. */
bool PartyReader_inMenu(const struct PartyReader* r, const struct Gen3Mem* snapshot);

enum PartyMode PartyReader_mode(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/**
 * The menu's picture from [snapshot] (call when [mode] is SHOW). Null where a Pokémon fails its checksum: the
 * snapshot caught the game copying the party (it reorders it for the battle as the menu opens), unless [acceptTorn]
 * (it keeps failing: a bad egg of the game's own).
 * C: acceptTorn and popup have no default (the Kotlin's: false); false for null, else true and the view in out.
 */
bool PartyReader_read(const struct PartyReader* r, const struct Gen3Mem* snapshot, bool acceptTorn, bool popup,
                      struct PartyView* out);

/**
 * The overworld's idle party (outside the battle scene, with at least one Pokémon): the six slots as the party menu
 * draws them, with no cursor (every ball closed, icons animated at HP-based speeds synced to the frame counter), no
 * message box and no CANCEL. Null when it doesn't apply, or where a Pokémon fails its checksum (see [read]).
 * C: acceptTorn has no default (the Kotlin's: false); false for null, else true and the view in out.
 */
bool PartyReader_readIdle(const struct PartyReader* r, const struct Gen3Mem* snapshot, bool acceptTorn,
                          struct PartyView* out);

/**
 * The player has 1..6 Pokémon (none: the intro, before the first one; the bottom screen is black then). The caller asks
 * only outside the battle scene (the battle UI has the bottom screen there).
 */
bool PartyReader_idle(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/**
 * How far the game is, for the idle party ([GameStage]): before the game proper (callback2 0 at a reset, or one of
 * [PartyRelease.preGameCb2s]), in the field (the overworld, or a battle's scene: only a loaded game gets there),
 * or elsewhere (on the way between, or a screen over the field).
 */
enum GameStage PartyReader_stage(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/** gMain.inBattle: a battle is on (setting up, running or ending). */
bool PartyReader_inBattle(const struct PartyReader* r, const struct Gen3Mem* snapshot);

/* ---- PartyReader's companion object (its public part) ---- */

#define PartyReader_LAYOUT_SINGLE 0
#define PartyReader_SLOT_CANCEL 7
#define PartyReader_NO_CURSOR (-1)
#define PartyReader_ACTION_SEND_OUT 1
#define PartyReader_ACTION_SWITCH 8
#define PartyReader_ACTION_SWITCHING 9
#define PartyReader_ACTION_SOFTBOILED 10

#define PartyReader_PAL_SELECTED 1
#define PartyReader_PAL_FAINTED 2
#define PartyReader_PAL_TO_SWITCH 4
#define PartyReader_PAL_MULTI_ALT 8
#define PartyReader_PAL_SWITCHING 16
#define PartyReader_PAL_TO_SOFTBOIL 32
#define PartyReader_PAL_NO_MON 64

#define PartyReader_AILMENT_PKRS 6
#define PartyReader_AILMENT_FNT 7

/** The CANCEL button's Poké Ball (CreatePokeballButtonSprite(198, 148)). */
#define PartyReader_CANCEL_BALL_X 198
#define PartyReader_CANCEL_BALL_Y 148

/** What the bottom screen does with one snapshot while the mirror is on: the rebuilt menu, the fade's colour, or the mirror. */
enum PartyAction { PartyAction_DRAW, PartyAction_FILL, PartyAction_MIRROR };

const char* PartyAction_name(enum PartyAction action);

/* data class PartyScene: declared above, before PartyReader. */

/* The data class's ==. */
bool PartyScene_equals(const struct PartyScene* a, const struct PartyScene* b);

/* ---- object PartyPolicy ---- */

/**
 * [mode] the menu's state, [scene] where the game is, [showing] the rebuilt menu is on screen, [involved] this mirror
 * session has been on the party menu, [fade] the game's fade (MenuFade level, 16 all black). The bottom follows the
 * game's fades frame by frame: the rebuilt menu is drawn faded as the game's screen is (from its black setup, through
 * its fade in, to its fade out when it closes), its popups over it; the summary and the rest are the game's own
 * frames (their fades included); the black between screens and the way home while the mirror is still on (home fading in
 * below the battle UI or the black screen, which take over with the same fade) are the fade's colour.
 */
enum PartyAction PartyPolicy_decide(enum PartyMode mode, struct PartyScene scene, bool showing, bool involved,
                                    int32_t fade);

/* enum class GameStage: declared above, before PartyReader. */

/**
 * Whether the game being played is loaded (render thread): set once the game reaches the field, cleared on the screens
 * before the game proper (boot, intro, title, CONTINUE / NEW GAME, and so after a soft reset). Between the two (a warp,
 * a screen over the field) it stays as it was. Pure logic.
 */
struct GameLoaded {
	bool loaded; /* private set */
};

/* The constructor: loaded false. */
void GameLoaded_init(struct GameLoaded* g);

void GameLoaded_step(struct GameLoaded* g, enum GameStage stage);

#endif
