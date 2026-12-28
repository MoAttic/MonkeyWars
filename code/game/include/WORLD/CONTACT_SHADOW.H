/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef WORLD_CONTACT_SHADOW_H
#define WORLD_CONTACT_SHADOW_H
/**
 * @module The soft shadow that stands every fighter, fallen body, part of a split fighter and pickup
 * on the surface below it under Dynamic level lighting. Original lighting draws nothing of it.
 *
 * A body is added as its drawer finds it, and the view draws all of them once its level is drawn,
 * so no floor drawn later covers a shadow.
 */
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"

/** Units over its surface at which a body casts no contact shadow. */
static constexpr f32 CONTACT_SHADOW_REACH = 400.0f;

/**
 * Keeps the shadow of one body for this view. The shadow shrinks and fades with the height of the
 * body over the surface and is gone CONTACT_SHADOW_REACH units up. Under Original lighting nothing
 * is kept. The shadow glides with its body by the step of Geometry_StepSet.
 * @param base The lowest point of the body.
 * @param floor Floor polygon of the level under the body, or null when it has none.
 * @param resting True when the body rests on something. Above the floor polygon, that is a platform
 * or a prop at base.
 * @param radius Radius of the shadow of a body on its surface.
 */
void ContactShadow_Add(CVector3 base, void *floor, bool resting, f32 radius);

/** Draws the shadows kept for this view and forgets them. */
void ContactShadow_Flush(void);

#endif
