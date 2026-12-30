/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel parts the select pages share: a plate, a tile with a shape cut into it and a selector that turns through a few
 * choices. Each part is built into nodes the page places, so a weapon, a skin and the level of a bot are picked on one kind of steel.
 */
#ifndef UI_SCREENS_STEEL_TILE_H
#define UI_SCREENS_STEEL_TILE_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most nodes of each part, and the most choices a selector counts. */
enum { STEEL_PLATE_NODES = 3, STEEL_FRAME_NODES = 4, STEEL_SELECTOR_MOST = 3 };
enum { STEEL_TILE_NODES = STEEL_PLATE_NODES + 4, STEEL_SELECTOR_NODES = STEEL_PLATE_NODES + 3 + STEEL_SELECTOR_MOST };

/** The faces a plate has. */
typedef enum SteelFace { STEEL_FACE_IDLE, STEEL_FACE_LIT } SteelFace;

/** A plate in colours of its own. */
typedef struct SteelPaint {
    uint32_t face, light; /* the face and the light along its top edge, as 0xRRGGBB */
} SteelPaint;

/** A tile: a shape cut into steel over a light along its foot. */
typedef struct SteelTile {
    MwuiCells cells;       /* its box */
    const char *shape;     /* the ink of the shape, an "ink/" key, or nullptr for a tile with none */
    MwuiCells shape_cells; /* where the shape stands */
    uint32_t glow;         /* the colour of its light as 0xRRGGBB, 0 for a tile with no light */
    bool lit;              /* it is the one that is picked */
} SteelTile;

/** A selector: one word between two arrows, over a light for each choice. */
typedef struct SteelSelector {
    MwuiCells cells;
    const char *word;  /* a text key */
    uint32_t rgb;      /* the colour of its arrows and its lights as 0xRRGGBB */
    int count, chosen; /* the choices, 1 to STEEL_SELECTOR_MOST, and the one in force from 0 */
    bool fills;        /* the lights up to the choice are lit, for choices that go up, in place of the one alone */
    bool turns;        /* it takes an arrow, so it shows them */
    bool before, after; /* there is a choice on that side */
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
 * Builds a tile.
 * @param tile The tile.
 * @param out Receives the nodes.
 * @return How many there are.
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
 * @return How many there are, 0 for a count out of range or a box with no room.
 */
int SteelTile_BuildSelector(const SteelSelector *selector, MwuiNode out[STEEL_SELECTOR_NODES]);

/**
 * Finds the side of a selector that turns it, which the pointer presses.
 * @param cells The box of the selector.
 * @param after The side of the next choice, or that of the one before.
 * @return The box.
 */
MwuiCells SteelTile_ArrowZone(MwuiCells cells, bool after);

#ifdef __cplusplus
}
#endif

#endif
