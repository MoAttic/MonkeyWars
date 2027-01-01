/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel parts the select pages share: a plate, a tile with a shape cut into it inside the border of the 3D view and
 * the black glass the name of a fighter stands on. Each part is built into nodes the page places.
 */
#ifndef UI_SCREENS_STEEL_TILE_H
#define UI_SCREENS_STEEL_TILE_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most nodes of each part. */
enum { STEEL_PLATE_NODES = 3, STEEL_NAME_NODES = 2 };
/* the border of a tile: a lip, a foot, two sides and four corners. Its plate, its light and its shape lie under them */
enum { STEEL_BORDER_NODES = 8, STEEL_TILE_NODES = STEEL_PLATE_NODES + 2 + STEEL_BORDER_NODES };

/** The amber of the light under a melee weapon, as 0xRRGGBB. */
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
 * Starts the tile of a weapon on a rack, the same on weapon select and beside a fighter: its icon stands in the middle of it.
 * @param cells Its box.
 * @return The tile with no shape, no light and not picked.
 */
static inline SteelTile SteelTile_OfWeapon(MwuiCells cells) {
    static constexpr float ICON_WIDE = 22.4f, ICON_HIGH = 8.6f;
    return (SteelTile){.cells = cells,
                       .shape_cells = {cells.x + 0.5f * (cells.w - ICON_WIDE), cells.y + 0.5f * (cells.h - ICON_HIGH), ICON_WIDE, ICON_HIGH}};
}

/** A weapon tile is narrower than its slot and stands at the inner edge of the rack. */
static constexpr float STEEL_WEAPON_WIDE = 30.0f;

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
 * Builds the plate at the foot of a fighter: black glass the portrait shows through, with a word in white.
 * @param cells Its box.
 * @param word The text key of the word, nullptr for a plate the page draws a picture on.
 * @param out Receives the nodes.
 * @return How many there are.
 */
int SteelTile_BuildName(MwuiCells cells, const char *word, MwuiNode out[STEEL_NAME_NODES]);

#ifdef __cplusplus
}
#endif

#endif
