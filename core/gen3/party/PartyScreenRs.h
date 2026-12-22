/* PartyScreenRs.h: the idle party and the placeholder for Ruby / Sapphire, from their own party menu's art.
 *
 * Not a translation (the old app had no Ruby / Sapphire party menu). Ruby and Sapphire's party menu is the older Hoenn
 * design (pokeruby party_menu.c; gba-duo-research pret/rs-party-menus.md D), drawn here layer by layer as the game
 * draws it: BG1 the striped background (gPartyMenuMisc_Tilemap), BG3 the slot boxes (tile maps, one palette bank a
 * box: 3, 5 fainted), BG0 "Lv", the gender signs, the status icons and the HP bars, then the sprites: the icons, the
 * held items, and the names, levels and HP in the small font (font 4). The idle party has no cursor, no CANCEL and no
 * message box.
 *
 * The game's screen is 240 wide; 213 fit. What gives: the right column's boxes lose 27 columns of their plain middle
 * (game columns 205..231, under the HP bar's end), the bar is drawn 21 pixels long instead of 48 and the HP numbers
 * 27 pixels to the left. On 240x180 the picture is the game's with 10 more rows of the stripes above and below.
 * Whole GBA pixels; nothing is scaled. */
#ifndef GEN3_PARTY_PARTY_SCREEN_RS_H
#define GEN3_PARTY_PARTY_SCREEN_RS_H

#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"

#include <stdint.h>

/** The idle party's picture ([b]'s size), into b->pixels (valid until the next call). [b]'s art is Ruby / Sapphire's
 * (PartyArt.rs). */
const uint32_t* PartyScreenRs_build(struct PartyScreenBuilder* b, const struct PartyView* view);

/** Before the game proper or the first Pokémon: the party menu's background alone. */
const uint32_t* PartyScreenRs_placeholder(struct PartyScreenBuilder* b);

#endif
