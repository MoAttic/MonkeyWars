/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PREVIEW_STAGE_H
#define PORT_PREVIEW_STAGE_H
/**
 * @module The light and the spin of every 3D model a menu or a notice shows: ui/preview_light.h and ui/preview_spin.h in
 * the records of this game. No model of a level reads the light.
 */
#include "COMMON/PARTICLE_LIGHTING.H"
#include "ui/preview_light.h"
#include "ui/preview_spin.h"

/**
 * Gives the light record of a preview: the shared light from above, a little to the left and in front.
 *
 * The preset names the axes of the viewer. A preview stands at a negative z before the camera of the menu, so +z points at
 * the viewer here too. The game mirrors the picture after the lens, so the left of the picture is +x here.
 * @param kind What the preview is, which sets how strong the light is.
 * @return The record, which lives as long as the game. A draw only reads it.
 */
Shared_ParticleLighting *Preview_StageLight(PreviewLightKind kind);

/**
 * Gives where a model stands in its spin.
 * @param rate Radians of the turn and of the wobble in one unit of time.
 * @param time Units of time since the spin started, 0 or more.
 * @return The turn in radians and the height of the wobble from -1 to 1. A spin that is not finite stops the game.
 */
PreviewSpinPose Preview_StageSpin(PreviewSpinRate rate, double time);

#endif
