/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel parts the select pages share: a plate, a tile with a shape cut into it inside the border of the 3D view and a
 * selector that turns through a few choices. Each part is built into nodes the page places, so a weapon, a skin and the level of a bot are picked on one kind of steel.
 */
#ifndef UI_SCREENS_STEEL_TILE_H
#define UI_SCREENS_STEEL_TILE_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most nodes of each part, and the most numbered tiles a selector shows. */
enum { STEEL_PLATE_NODES = 3, STEEL_FRAME_NODES = 4, STEEL_SELECTOR_TILES = 3 };
/* the border of a tile: a lip, a foot, two sides and four corners. Its plate, its light and its shape lie under them */
enum { STEEL_BORDER_NODES = 8, STEEL_TILE_NODES = STEEL_PLATE_NODES + 2 + STEEL_BORDER_NODES };
/* its plate, a plate and a number for each tile, the frame of the picked one and two arrows */
enum { STEEL_SELECTOR_NODES = 1 + STEEL_SELECTOR_TILES * (STEEL_PLATE_NODES + 1) + STEEL_FRAME_NODES + 2 };

/** The amber of the arrows of a selector and of the light under a melee weapon, as 0xRRGGBB. */
enum { STEEL_AMBER = 0xE09A1C };

/** The faces a plate has. */
typedef enum SteelFace { STEEL_FACE_IDLE, STEEL_FACE_LIT } SteelFace;

/** A plate in colours of its own. */
typedef struct SteelPaint {
    uint32_t face, light; /* the face and the light along its top edge, as 0xRRGGBB */
} SteelPaint;

/** A tile: a shape cut into steel over a light along its foot, in the border of the 3D view. */
typedef struct SteelTile {
    MwuiCells cells;       /* its box */
    const char *shape;     /* the shape, an "ink/" or "etch/" key, or nullptr for a tile with none */
    MwuiCells shape_cells; /* the box it stands in the middle of, as large as it fits */
    uint32_t glow;         /* the colour of its light as 0xRRGGBB, 0 for a tile with no light */
    bool lit;              /* it is the one that is picked */
} SteelTile;

/**
 * A selector: what is chosen on a plate of black glass, between two arrows when they turn it. The choice is a word in white, or
 * one small steel tile with its number for each of a few choices, the picked one lit in a frame.
 */
typedef struct SteelSelector {
    MwuiCells cells;
    const char *word; /* the text key of the choice, nullptr for one of numbered tiles or one the page draws as a picture */
    int row;          /* the id of the choice its arrows turn, 0 for a plate with no arrows */
    int count;        /* the numbered tiles, 1 to STEEL_SELECTOR_TILES, 0 for none */
    int picked;       /* the tile that is picked, from 0 */
    uint32_t mark;    /* the colour of the frame of the picked tile as 0xRRGGBB */
} SteelSelector;

/**
 * Gives the paint of a steel face.
 * @param face The face.
 * @return Its colours.
 */
SteelPaint SteelTile_Paint(SteelFace face);

/**
 * Builds a plate: a dark rim, its face and the light along its top edge.
 * @param cells Its box.
 * @param paint Its colours.
 * @param out Receives the nodes.
 * @return How many there are, 0 for a box with no room inside its rim.
 */
int SteelTile_BuildPlate(MwuiCells cells, SteelPaint paint, MwuiNode out[STEEL_PLATE_NODES]);

/**
 * Builds a tile. The border lies over everything else in it.
 * @param tile The tile.
 * @param out Receives the nodes.
 * @return How many there are, 0 for a box with no room inside its border.
 */
int SteelTile_Build(const SteelTile *tile, MwuiNode out[STEEL_TILE_NODES]);

/**
 * Builds the frame around the tile that is picked. It lies on the edge of the tile.
 * @param cells The box of the tile.
 * @param rgb The colour as 0xRRGGBB.
 * @param out Receives the nodes.
 */
void SteelTile_BuildFrame(MwuiCells cells, uint32_t rgb, MwuiNode out[STEEL_FRAME_NODES]);

/**
 * Builds a selector.
 * @param selector The selector.
 * @param out Receives the nodes.
 * @return How many there are, 0 for a count of tiles or a picked tile out of range or a word beside tiles.
 */
int SteelTile_BuildSelector(const SteelSelector *selector, MwuiNode out[STEEL_SELECTOR_NODES]);

/**
 * Finds the middle of a selector, between the ends where the pointer turns it.
 * @param cells The box of the selector.
 * @return The box.
 */
MwuiCells SteelTile_SelectorMiddle(MwuiCells cells);

#ifdef __cplusplus
}
#endif

#endif
