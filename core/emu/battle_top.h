// The Gen III battle on the top screen, widened to the screen's shape with the cartridge's own battle background: the
// game's frame rows 0-111 (the scene) in the middle of a 284x160 picture, and around it the background layer (BG3),
// the intro's grass (BG1) and the trainers' and Pokemon's sprites, drawn from VRAM, OAM and palette RAM the way the GBA
// would draw them if the screen were bigger. Display only: game memory is never written. No Android: compiled into the
// app and into the desktop harness.

#ifndef GBADUO_BATTLE_TOP_H
#define GBADUO_BATTLE_TOP_H

#include <stdbool.h>
#include <stdint.h>

#include <mgba/core/interface.h>

struct mCore;

/** Maximum extended picture: 284x192. On 160-tall 16:9 the scene's 240x112 sits [BATTLE_TOP_LEFT] columns and
 * [BATTLE_TOP_SKY] rows in; taller targets (180 on 4:3, 192 on 256x192) split extra height evenly above and below. */
#define BATTLE_TOP_W 284
#define BATTLE_TOP_H 192
#define BATTLE_TOP_LEFT 22
#define BATTLE_TOP_SKY 12
#define BATTLE_TOP_SCENE_H 112

/** BG3CNT in every Gen III battle: priority 3, tiles at 0x8000, 4 bpp, map at 0xD000, 64x32 tiles. */
#define BATTLE_TOP_BG3CNT 0x5A0B

/** What differs between the releases. */
struct BattleTopLook {
    /** The background's stripes repeat every [period] rows (4 on FireRed / LeafGreen, 8 on Emerald). */
    int period;
    /**
     * The player's platform is drawn whole from the foe's: its pixel at (x, y) is the foe's at (x + dx, y + dy)
     * (the game draws only the player's top half, and on FireRed / LeafGreen different art from the foe's).
     */
    int dx;
    int dy;
};

/**
 * Starts following [core]'s scanlines (a GBA core; others are ignored): each line's background registers are noted as
 * the line is drawn, so per-line effects (the intro's slide, windows, fades) carry on beside the frame. Stays on until
 * [battle_top_detach]; other wrappers of the renderer (the layer probe) may come and go on top of it.
 */
void battle_top_attach(struct mCore* core);
void battle_top_detach(void);

/** A new battle picture starts (the split comes on): the terrain is taken again from the next frame that shows it. */
void battle_top_restart(void);

/**
 * Enable or disable masking the in-battle Yes/No popup (B_WIN_YESNO on BG0, scanlines 64..111) while a Gen III
 * widened battle split is active. Display only: uses mGBA's renderer layer disable flag without writing game memory.
 */
void battle_top_set_mask_yesno(bool on);

/** The last frame can be widened: mode 0 and BG3CNT == [BATTLE_TOP_BG3CNT] on every scene row. */
bool battle_top_ready(void);

/**
 * The widened picture of the last frame into [out] (BATTLE_TOP_W x outH, outH in 160..BATTLE_TOP_H): [frame]
 * (240 wide, [stride] pixels a row) rows 0-111 in the middle, the background around it. When the last frame is not
 * [battle_top_ready], or the battle's terrain is not in BG3 (none yet since [battle_top_restart], or a move
 * animation's background in its place), the margins are black. [bgAlpha] goes into the top byte of the background's
 * pixels (the frame's own keep theirs).
 */
void battle_top_compose(const struct BattleTopLook* look, const color_t* frame, unsigned stride, color_t* out,
                        color_t bgAlpha, unsigned outH);

/** Widened title sequence / Main Menu mode (284 x outH: full 160-row frame centred with side and vertical margins). */
enum TitleTopMode {
    TITLE_TOP_NONE = 0,
    TITLE_TOP_FRLG = 1,
    TITLE_TOP_EMERALD = 2,
    TITLE_TOP_MAIN_MENU = 3,
    TITLE_TOP_EDGE_EXTEND = 4,
    /** A native menu whose side margins are its background layer, BG1 (Ruby / Sapphire's party menu: its first box
     * starts at the screen's edge, so repeating the edge column would spread the box into the margin). */
    TITLE_TOP_BG1 = 5,
};

/**
 * The widened title screen or Main Menu of the last frame into [out] (BATTLE_TOP_W x outH, outH in 160..BATTLE_TOP_H):
 * [frame] (240x160, [stride] pixels a row) in the middle, with left/right and top/bottom margins filled from the live
 * scanline registers, VRAM, OAM and palette RAM. Display only: game memory is never written.
 */
void title_top_compose(enum TitleTopMode mode, const color_t* frame, unsigned stride, color_t* out, color_t bgAlpha,
                       unsigned outH);

#endif
