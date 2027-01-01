/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PREVIEW_STAGE_H
#define PORT_PREVIEW_STAGE_H
/**
 * @module The light and the spin of every 3D model a menu or a notice shows: the preview light of MoTech and
 * ui/preview_spin.h in the records of this game. No model of a level reads the light.
 */
#include "COMMON/PARTICLE_LIGHTING.H"
#include "motech/light_style.h"
#include "ui/preview_spin.h"

/**
 * Gives the light record of every preview: a neutral steel key from the side of motech_preview_light, seen through the mirror of this
 * game, a dark cool fill and a cool edge from behind.
 *
 * A preview stands at a negative z before the camera of the menu, so +z points at the viewer. The game mirrors the picture
 * after the lens, so the right of the picture is -x here.
 * @return The record, which lives as long as the game. A draw only reads it.
 */
Shared_ParticleLighting *Preview_StageLight(void);

/**
 * Gives the light record of a fighter in a bay: the light of every preview with a stronger edge. It draws a thin bright line on his
 * hair and his shoulders and leaves his face as it is.
 * @return The record, which lives as long as the game.
 */
Shared_ParticleLighting *Preview_BayLight(void);

/**
 * Gives the light record of an attack of a body on Weapon Select: the light of every preview with a fill twice as strong and the
 * edge of a fighter. Its dark hide would sink into the page under the fill of the steel, and the key keeps its highlights.
 * @return The record, which lives as long as the game. A draw only reads it.
 */
Shared_ParticleLighting *Preview_AttackLight(void);

/**
 * Gives where a model stands in its spin.
 * @param rate Radians of the turn and of the wobble in one unit of time.
 * @param time Units of time since the spin started, 0 or more.
 * @return The turn in radians and the height of the wobble from -1 to 1. A spin that is not finite stops the game.
 */
PreviewSpinPose Preview_StageSpin(PreviewSpinRate rate, double time);

#endif
