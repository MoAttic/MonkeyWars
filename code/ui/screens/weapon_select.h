/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Weapon select (UI_SELECT_OWNER_EQUIPMENT): the rack of weapons of each corner, the wire from the icon under the cursor to its
 * turning 3D model, the DEFAULT straps and the boxes the game draws the fighters and the models in.
 *
 * The page stands in the steel of select_rack.h and shows the loadouts of UI_SelectState. A wire is a lead of wire_line.h between
 * two points, so an icon anywhere on a rack of any number of slots leads to its dot.
 */
#ifndef UI_SCREENS_WEAPON_SELECT_H
#define UI_SCREENS_WEAPON_SELECT_H

#include <stdbool.h>

#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/wire_line.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Registers weapon select. */
void WeaponSelect_Register(void);

/**
 * Finds the view of a 3D box of weapon select as the bays stand now.
 * @param node_id UI_SELECT_ID_EQUIP_VIEW or UI_SELECT_ID_EQUIP_ITEM_VIEW plus a corner.
 * @param out Receives the view.
 * @return False for an id that is no 3D box of this page.
 */
bool WeaponSelect_View(int node_id, BayView *out);

/**
 * Builds the wire from an icon of a rack to the dot of the 3D model of its corner.
 * @param corner The corner.
 * @param icon The box of the icon, anywhere on the rack.
 * @param gives The share of the cells of a wide window the bays take.
 * @param out Receives the nodes.
 * @return How many there are.
 */
int WeaponSelect_Wire(int corner, MwuiCells icon, float gives, MwuiNode out[WIRE_LEAD_NODES]);

#ifdef __cplusplus
}
#endif

#endif
