/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef WORLD_SPINNING_ITEM_H
#define WORLD_SPINNING_ITEM_H
/**
 * @module An item that turns on the spot: a pickup of a level or the Expansion Pak of the notice. Both are placed, drawn
 * and shadowed here, so both turn at the rate of the display.
 */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

/**
 * Builds the packed matrix of an item.
 * @param record Receives the packed matrix, 64 bytes.
 * @param position Where it stands. A position past the reach of the packed format is pulled back in place.
 * @param raised Units it floats above that position.
 * @param yaw Its turn in radians.
 * @param scale Its scale on every axis.
 */
void Item_Place(void *record, CVector3 *position, f32 raised, f32 yaw, f32 scale);

/**
 * Draws the soft round shadow of an item on level ground. It shrinks with the height of the item and is gone when the item
 * floats ten radii up.
 * @param ground Point of the ground the shadow is centred on.
 * @param radius Radius of the shadow of an item that touches the ground.
 * @param height Units from the ground to the item.
 */
void Item_DrawShadow(CVector3 ground, f32 radius, f32 height);

/**
 * Draws a soft pool of cool light on level ground, for an item in a room without one, so its shadow has a place to fall.
 * @param ground Centre of the pool.
 * @param radius Radius at which the light is gone.
 */
void Item_DrawFloorPool(CVector3 ground, f32 radius);

#endif
