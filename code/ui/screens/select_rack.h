/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel the select pages share: two consoles, the glass between them, and a bay and a rack of weapons for each corner.
 * Character select (select_screens.c), weapon select (weapon_select.c) and the items of a Trials run stand in it.
 *
 * Every box of a corner is a BayView, so what a page draws and what the game draws in it come from one place. The bays have a width
 * of their own on every menu and slide from one to the next. A RackFit names a width and what the bays of that width gain in a wide
 * window, and the steel, the racks and the glass follow it.
 */
#ifndef UI_SCREENS_SELECT_RACK_H
#define UI_SCREENS_SELECT_RACK_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/bay_extra.h"
#include "ui/bay_motion.h"
#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/select_corners.h"
#include "ui/ui_screen.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- a page that is filled one node at a time ------------------------------------------------------------------- */

/** The most nodes one sheet holds: the ring of a 32:9 window full of pack characters. */
enum { SHEET_NODES = 512 };

/** A page a build fills, its nodes kept as long as its scene. */
typedef struct Sheet {
    MwuiNode node[SHEET_NODES];
    int count;
} Sheet;

/** The alpha of a solid box, and the steps of a button the pointer alone presses. */
enum { SHEET_SOLID = 255 };
[[maybe_unused]] static const MwuiStep k_sheet_no_step = {0};

/**
 * Adds a node to a sheet. One past its room is counted, and Sheet_Close refuses the page.
 * @param sheet The sheet.
 * @param at The part of a corner the node moves with, or nullptr for a node that says itself where it stays.
 * @param node The node.
 */
void Sheet_Put(Sheet *sheet, const BayView *at, MwuiNode node);

/**
 * Adds a box of one colour to a sheet.
 * @param sheet The sheet.
 * @param at The part of a corner it moves with.
 * @param cells The box.
 * @param rgb The colour as 0xRRGGBB, 0 for black.
 */
void Sheet_Fill(Sheet *sheet, const BayView *at, MwuiCells cells, uint32_t rgb);

/**
 * Builds a stretched picture.
 * @param key The archive picture.
 * @param cells Its box.
 * @param alpha The draw alpha, 0 for a solid one.
 * @return The node.
 */
MwuiNode Sheet_Image(const char *key, MwuiCells cells, int alpha);

/**
 * Makes the number of a fighter. It is in the bold font: the thin one is seven texels high, and its 8 closes up to a crossed 0.
 * @param fighter The number, from 1.
 * @param cells The box it stands in the middle of.
 * @return The label.
 */
MwuiNode Sheet_Digits(int fighter, MwuiCells cells);

/**
 * Closes a page over the nodes of a sheet.
 * @param sheet The sheet.
 * @return The page, or a node the layout refuses when the sheet ran out of room.
 */
MwuiNode Sheet_Close(const Sheet *sheet);

/* ---- the corners ------------------------------------------------------------------------------------------------ */

/** The most columns of these pages and the cells their glass starts and ends at, a little behind the steel of each console. The
 * squares beside the grid of character select are cut where the glass ends: past it a bay stands open on what is behind the menu. */
enum { RACK_PAGE_MOST = 1666, RACK_GLASS_LEFT = 90, RACK_GLASS_RIGHT = 195 };
[[maybe_unused]] static const MwuiWiden k_rack_page = {.most = RACK_PAGE_MOST,
                                                       .left = RACK_GLASS_LEFT,
                                                       .right = MWUI_PAGE_COLUMNS - RACK_GLASS_RIGHT,
                                                       .consoles = 2,
                                                       .extra = BAY_EXTRA_MOST};
/** The rows that glass starts and ends at. */
enum { RACK_GLASS_TOP = 8, RACK_GLASS_FOOT = 212 };

/** The slots of a rack: the melee weapon, five guns and OK. The picture of the cartridge has six, so the slots share its height. */
enum { RACK_ROWS = 7 };

/** Where a seat stands. Seats that share a corner share all of it. */
typedef struct RackCorner {
    int index;       /* 0 to SELECT_CORNERS - 1 */
    bool right;      /* on the right console */
    bool lower;      /* in the lower bay of it */
    uint32_t colour; /* of its player, as 0xRRGGBB */
} RackCorner;

/** Finds the corner of a seat. */
RackCorner Rack_CornerOf(int seat);

/** How wide the bays are: their width in percent of the cartridge's, and the share of the cells of bay_extra.h they take. */
typedef struct RackFit {
    int percent;
    float gives;
} RackFit;

/** Bays as wide as those of the cartridge in every window. */
[[maybe_unused]] static const RackFit k_rack_still = {.percent = BAY_WIDTH_CLASSIC};

/**
 * Hands the bays to a menu, which sets their width. Every build of a menu with bays calls it. They slide there on a page that takes
 * the place of another one in the same steel, and stand there at once on a page its doors bring in.
 * @param owner The screen.
 * @param percent The width it wants.
 */
void Rack_Take(int owner, int percent);

/** Gives the width the bays have now. */
RackFit Rack_Fit(void);

/**
 * Moves the bays by a time once the doors of their menu have shut, and builds the menu again while they move.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
int Rack_Step(double seconds);

/**
 * Finds the whole bay of a seat. A wide one grows over the rack beside it and stays at its edge of the page.
 * @param seat The seat.
 * @param fit The width of the bays.
 * @return The bay.
 */
BayView Rack_Bay(int seat, RackFit fit);

/**
 * Finds what the parts at the inner edge of a bay move with: the rack, its slots and the steel past it.
 * @param seat The seat.
 * @param fit The width of the bays.
 * @return The view, with no box of its own.
 */
BayView Rack_Inner(int seat, RackFit fit);

/**
 * Finds the box of a rack slot.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 * @return The box of the plate that covers the slot.
 */
MwuiCells Rack_Slot(int seat, int slot);

/**
 * Finds the box of the icon in a rack slot, in the proportion of the pictures of the cartridge, clear of the light at the foot.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 * @return The box.
 */
MwuiCells Rack_Icon(int seat, int slot);

/**
 * Covers a rack slot with its steel plate.
 * @param sheet The sheet.
 * @param seat The seat.
 * @param slot The slot, 0 on top.
 * @param fit The width of the bays.
 */
void Rack_Cover(Sheet *sheet, int seat, int slot, RackFit fit);

/**
 * Adds the window the game draws a fighter into, black while the picture comes up.
 * @param sheet The sheet.
 * @param id The id of its 3D box.
 * @param bay The bay, or the part of it the fighter has.
 */
void Rack_Window(Sheet *sheet, int id, const BayView *bay);

/**
 * Adds the glass of a bay that shows nobody.
 * @param sheet The sheet.
 * @param bay The bay.
 */
void Rack_Dark(Sheet *sheet, const BayView *bay);

/**
 * Adds the glass and the dots of the bay of a free seat, which a seat shows too while its character is not there yet.
 * @param sheet The sheet.
 * @param seat The seat.
 * @param bay The bay, or the part of it the seat has.
 */
void Rack_Free(Sheet *sheet, int seat, const BayView *bay);

/** The colour of the plate of a badge and of the steel between two windows, as 0xRRGGBB. */
enum { RACK_PLATE_RGB = 0x23272E };

/**
 * Adds the badge of a player to the window of a fighter, in its top corner on the side of the grid: a dark metal plate in a rim, a thin
 * bar in the colour of the player on the edge of the window itself and the number of the fighter beside the bar. The numbers of the
 * archive's badges count costumes and end at 3, so the number comes from the font.
 * @param sheet The sheet.
 * @param seat The seat.
 * @param bay The part of the bay the window takes.
 * @param fighter The number of the fighter in the match, from 1.
 */
void Rack_Number(Sheet *sheet, int seat, const BayView *bay, int fighter);

/**
 * Builds the steel of both sides around the bays, with the part of the racks the bays leave free.
 * @param fit The width of the bays.
 * @param pages Receives the left side and the right side.
 */
void Rack_Consoles(RackFit fit, MwuiNode pages[2]);

/**
 * Builds the glass between the consoles, whose two edges give way to the bays.
 * @param fit The width of the bays.
 * @return The page.
 */
MwuiNode Rack_Glass(RackFit fit);

/** The nodes of the button on a strap: its words, the keycap of the input that presses it and the reach of the pointer. */
constexpr int RACK_STRAP_NODES = 3;

/** What the button on the straps of a select page says and answers. */
typedef struct RackStrap {
    const char *words; /* the text key */
    int id;            /* + side, 0 left and 1 right: what a press on that strap answers */
    int seat;          /* the one seat, from 1, whose button it is, 0 for every seat */
} RackStrap;

/**
 * Builds the button on the strap of a side, with its keycap in the round socket. No direction leads to it, and a press leaves every
 * cursor where it stands. The page answers PAGE_STRAP_CAP_KEY.
 * @param strap The button.
 * @param side 0 for the left console, 1 for the right one.
 * @param nodes Receives the nodes, which the page keeps as long as its scene.
 * @return The page.
 */
MwuiNode Rack_Strap(const RackStrap *strap, int side, MwuiNode nodes[RACK_STRAP_NODES]);

/**
 * Answers the words of a node this file adds.
 * @param key The text key.
 * @return The words, or nullptr for a key of the page around it.
 */
const char *Rack_Text(const char *key);

/**
 * Registers a select page and names a refusal.
 * @param def The page.
 * @return MOTECH_OK or the registry refusal.
 */
int Rack_Register(const UI_ScreenDef *def);

#ifdef __cplusplus
}
#endif

#endif
