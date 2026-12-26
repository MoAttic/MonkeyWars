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
 * Draws the round shadow of an item on the ground. It shrinks with the height of the item and is gone when the item floats
 * five radii up.
 * @param record Receives the packed matrix of the shadow, 64 bytes, which the frame keeps.
 * @param slope Turn of the ground it falls on.
 * @param ground Point of the ground under the item.
 * @param radius Radius of the item.
 * @param height Units from the ground to the item.
 */
void Item_DrawShadow(void *record, CQuatern slope, CVector3 ground, f32 radius, f32 height);

#endif
