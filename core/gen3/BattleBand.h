/* BattleBand.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleBand.kt (BandState and
 * BattleBandBuilder). */
#ifndef GEN3_BATTLE_BAND_H
#define GEN3_BATTLE_BAND_H

#include "BattleButtons.h"
#include "Gen3Assets.h"
#include "Gen3Battle.h"
#include "kotlin.h"

#include <stdbool.h>
#include <stdint.h>

/* C: BandState's bounds. text: Gen3Battle's MESSAGE_MAX, the most bytes bandState reads; moves, pps and maxPps: the
 * move menu's 4; levelUpStats: the window's 6. */
#define BandState_TEXT_MAX 300
#define BandState_MOVES_MAX 4
#define BandState_STATS_MAX 6

/**
 * What the battle's windows show right now, read from the game's RAM: everything the bottom screen's picture depends
 * on and nothing else, so equal states draw identical pictures (and a picture is drawn only when the state changes).
 * Strings are the game's own encoded bytes.
 *
 * C: a value (copied whole, compared with BandState_equals); each List is its items and their count (<field>Size).
 */
struct BandState {
	enum BattleMode mode;
	/** Options > FRAME (0-based): the menu windows' frame art and colours. */
	int32_t frameType;
	/** MESSAGE: the whole message (gDisplayedStringBattle); ACTION: "What will X do?". */
	uint8_t text[BandState_TEXT_MAX]; /* default empty */
	int32_t textSize;
	/** How many bytes of [text] the game has printed so far (all of it on the command screen). */
	int32_t printed; /* default text.size */
	int32_t actionCursor; /* default 0 */
	/** MOVES: the four move ids (0 none), the cursor, and the chosen move's PP and type. */
	int32_t moves[BandState_MOVES_MAX]; /* default empty */
	int32_t movesSize;
	int32_t moveCursor; /* default 0 */
	int32_t pp;         /* default 0 */
	int32_t maxPp;      /* default 0 */
	int32_t moveType;   /* default 0 */
	/** MOVES: every move's PP left and maximum, as the game's move menu has them. */
	int32_t pps[BandState_MOVES_MAX]; /* default empty */
	int32_t ppsSize;
	int32_t maxPps[BandState_MOVES_MAX]; /* default empty */
	int32_t maxPpsSize;
	/**
	 * LEVEL_UP: the level-up window's page (1: what each stat gained, 2: the new stats) and its six numbers in the
	 * window's order (MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED).
	 */
	int32_t levelUpPage; /* default 0 */
	int32_t levelUpStats[BandState_STATS_MAX]; /* default empty */
	int32_t levelUpStatsSize;
	/** YES_NO: 0 YES (top), 1 NO (bottom). */
	int32_t yesNoCursor; /* default 0 */
};

/* BandState(mode, frameType) with every other field at its default (printed: 0, the empty text's size). A caller that
 * sets text and wants printed's default sets printed = textSize too. */
void BandState_init(struct BandState* state, enum BattleMode mode, int32_t frameType);

/* The data class's ==: every field, the Lists by their contents. */
bool BandState_equals(const struct BandState* a, const struct BandState* b);

/** Game pixels (ARGB) to be scaled up whole into a window's inside.
 * C: pixels are the caller's (the functions that give one fill the caller's width x height). */
struct BattleBandBuilder_TextBlock {
	int32_t width;
	int32_t height;
	uint32_t* pixels;
};

/** One glyph placed on a line: its index in the text, its code, x, and colour indices.
 * C: here because the builder keeps room for them (wrap's lines). */
struct BattleBandBuilder_Placed {
	int32_t index;
	int32_t glyph;
	int32_t x;
	int32_t fg;
	int32_t shadow;
};

/* ---- BattleBandBuilder's companion object (its constants first: the builder's storage is sized by them) ---- */

#define BattleBandBuilder_WIDTH 240
#define BattleBandBuilder_ROWS 48

/** The top box always holds two lines: all a battle message ever needs. */
#define BattleBandBuilder_TOP_LINES 2

/** B_WIN_LEVEL_UP_BOX: 10 x 11 tiles; a row every 15 pixels, the values from 56. */
#define BattleBandBuilder_LEVEL_UP_WIDTH 80
#define BattleBandBuilder_LEVEL_UP_HEIGHT 88

/* An entry of CONTROL_ARGS (a Map<Int, Int>, in its order). */
struct BattleBandBuilderControlArgs {
	int32_t key;
	int32_t value;
};

/** How many bytes follow each control code (FC n ...); 1 when not listed. */
extern const struct BattleBandBuilderControlArgs BattleBandBuilder_CONTROL_ARGS[];
extern const int32_t BattleBandBuilder_CONTROL_ARGSSize;

/* CONTROL_ARGS[code]: false when the map has no such key, else true and *value its value. */
bool BattleBandBuilder_CONTROL_ARGSGet(int32_t code, int32_t* value);

/** BGR555 to ARGB, as mGBA expands it. */
uint32_t BattleBandBuilder_rgb(int32_t c);

/** ConvertIntToDecimalStringN(.., STR_CONV_MODE_RIGHT_ALIGN, 2). C: the List's 2 bytes into out. */
void BattleBandBuilder_number2(int32_t n, uint8_t out[2]);

/** number2 padded with [pad] (Gen3Assets.numberPad: CHAR_SPACER, or Ruby / Sapphire's space) instead of CHAR_SPACER. */
void BattleBandBuilder_number2Pad(int32_t n, int32_t pad, uint8_t out[2]);

/** GetCurrentPpToMaxPpState: 3 normal ... 0 nearly out. */
int32_t BattleBandBuilder_ppState(int32_t cur, int32_t max);

/**
 * The message window's two lines for what has been printed: a new paragraph clears it, a scroll or newline
 * starts a line, and only the last two lines stay (the window is two lines tall). Control codes stay in place.
 * C: the List into out, which has printed.size bytes of room (the result is never longer); returns its size.
 */
int32_t BattleBandBuilder_visibleLines(struct ByteArray printed, uint8_t* out);

/* C: the room the builder keeps for a window's text made of parts (build's `+`): the type window's TYPE label, a
 * font change (3 bytes), the colour codes and a type name (7 bytes at most); each of Gen3Assets' strings is under 64
 * bytes (it reads them from 64, the end mark one of them). The move window's colour codes and a move name (13 bytes
 * at most) are shorter. */
#define BattleBandBuilder_JOINED_MAX (63 + 3 + 63 + 7)

/**
 * Builds the frame's bottom 48 rows as the game would draw them for a [BandState], from [Gen3Assets] only: the text
 * box's tiles and map, the player's window frame, the window layouts, fonts, colours and strings, exactly as the game's
 * own code places them (pret's battle_controller_player.c / battle_message.c). Checked against the game's own frames
 * in a headless mGBA: identical. [BattleScreen] then lays these windows out anew for the bottom screen.
 *
 * C: what the Kotlin allocates on a call (a palette, a frame's tiles, wrapped lines, joined strings) is kept here,
 * made once in BattleBandBuilder_init (the tiles' copy allocated there, freed by BattleBandBuilder_free).
 */
struct BattleBandBuilder {
	const struct Gen3Assets* assets;
	BattleMoveNames moveNames;
	BattleMoveType moveType; /* default { 0 } */
	const void* moves;       /* the context of moveNames and moveType */

	uint32_t pixels[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	int32_t tilesFrame;
	struct ByteArray tiles;

	/** The command and move buttons, from the same art. */
	struct BattleButtons buttons;

	/** The battle's backdrop behind the windows (the text box palette's darkest colour). */
	uint32_t backdrop;

	/* C: the storage, made once (see above). tilesCopy: assets.tiles.size bytes, the frame's tiles (useFrame's
	 * copyOf); palette: palette()'s 16 banks; joined: build's strings made of parts; visible: visibleLines' result
	 * (as long as a text); placed, lineEnds, word: wrap's lines, at most a glyph each byte of the text and one line
	 * more. */
	uint8_t* tilesCopy;
	int32_t palette[16 * 16];
	uint8_t joined[BattleBandBuilder_JOINED_MAX];
	uint8_t visible[BandState_TEXT_MAX];
	struct BattleBandBuilder_Placed placed[BandState_TEXT_MAX];
	int32_t lineEnds[BandState_TEXT_MAX + 1];
	struct BattleBandBuilder_Placed word[BandState_TEXT_MAX];
};

/* The constructor (moveType's default is { 0 }; the C caller gives one). assets and what moves stands for stay the
 * caller's while the builder is used. False when the tiles' copy cannot be allocated (nothing to free then). */
bool BattleBandBuilder_init(struct BattleBandBuilder* builder, const struct Gen3Assets* assets,
                            BattleMoveNames moveNames, BattleMoveType moveType, const void* moves);

/* Frees what BattleBandBuilder_init allocated, and the builder (allocated by Gen3Battle_newBandBuilder). NULL: nothing. */
void BattleBandBuilder_free(struct BattleBandBuilder* builder);

/** The strip for [state], ARGB, 240 x 48 (a shared buffer: valid until the next call). */
const uint32_t* BattleBandBuilder_build(struct BattleBandBuilder* builder, const struct BandState* state);

/** How many lines the top box's whole text takes at [width] game pixels. */
int32_t BattleBandBuilder_topLineCount(struct BattleBandBuilder* builder, const struct BandState* state, int32_t width);

/**
 * The top box's inside, [width] x [height] game pixels: two lines in the game's font, word-wrapped to the full width. A message is wrapped whole and revealed as far as the game has printed it (so a
 * word never jumps to the next line while it is typed), showing the two lines the game has reached; a new paragraph
 * starts over.
 * C: into pixels, the caller's width x height.
 */
struct BattleBandBuilder_TextBlock BattleBandBuilder_topText(struct BattleBandBuilder* builder,
                                                             const struct BandState* state, int32_t width,
                                                             int32_t height, uint32_t* pixels);

/**
 * The level-up window as the game draws it (DrawLevelUpWindowPg1 / Pg2 into B_WIN_LEVEL_UP_BOX, 80 x 88): each
 * stat's name at the left, 15 pixels a row; page 1 the sign at 56 and the gain after it, page 2 the stat ending at
 * the same place.
 * C: into pixels, the caller's LEVEL_UP_WIDTH x LEVEL_UP_HEIGHT.
 */
struct BattleBandBuilder_TextBlock BattleBandBuilder_levelUpWindow(const struct BattleBandBuilder* builder,
                                                                   const struct BandState* state, uint32_t* pixels);

/**
 * The level-up panel's natural size in game pixels: the names, a gap, and a value column as wide as the widest
 * value either page can show, so turning the page never changes the scale.
 * C: the Pair into width and height.
 */
void BattleBandBuilder_levelUpSize(const struct BattleBandBuilder* builder, int32_t* width, int32_t* height);

/**
 * The level-up window laid out for the bottom screen, [width] x [height] game pixels, in the game's font and its
 * colours on the command box's own fill: the six names down the left, and in a column beside them page 1's signs
 * and gains or page 2's stats, numbers ending at the column's right edge as the game aligns them.
 * C: into pixels, the caller's width x height.
 */
struct BattleBandBuilder_TextBlock BattleBandBuilder_levelUpPanel(struct BattleBandBuilder* builder,
                                                                  const struct BandState* state, int32_t width,
                                                                  int32_t height, uint32_t* pixels);

#endif
