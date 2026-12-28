/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FX_FX_LINE_H
#define FX_FX_LINE_H
/** @module Soft coloured lines in the world: trails, beams and tracers. */
#include "COMMON/VECTOR3.H"
#include "TYPES.H"

/**
 * Draws a line that faces the view in work and fades to its edges. Outside a camera draw it draws nothing.
 * @param from One end.
 * @param to The other end.
 * @param width Its width in world units.
 * @param color Red, green and blue from 0 to 1.
 * @param alpha Its strength from 0 to 1.
 */
void Fx_DrawLine(CVector3 from, CVector3 to, f32 width, const f32 color[3], f32 alpha);

#endif
