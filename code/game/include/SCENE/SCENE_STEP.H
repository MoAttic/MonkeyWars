/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SCENE_SCENE_STEP_H
#define SCENE_SCENE_STEP_H
/**
 * @module The parts of a world step that a draw used to do. Where a view looks changes nothing here: the range that steps
 * follows the fighters, and every pose, attachment effect and glint of a step is made before the first view is drawn. A host
 * without a view therefore steps the same world.
 */
#include <stdbool.h>

#include "COMMON/VIEWFLAGS.H"
#include "COMMON/WORLD.H"

/** What steps this tick: actors, particles and effects outside it sleep or end. Scene_StepVolumeUpdate sets it. */
extern Box g_stepVolumeBounds;

/**
 * Sets the step volume to the boxes around all active fighters. With no fighter, as in a menu, it is the volume of the
 * cameras, since nothing plays.
 */
void Scene_StepVolumeUpdate(void);

/**
 * Tells whether a place lies in the step volume.
 * @param place The place.
 * @return True inside.
 */
bool Scene_StepVolumeHolds(const CVector3 *place);

/**
 * Queues the event props of the loaded sections: each prop once, whatever the number of views. A prop that always runs is
 * queued anywhere in the volume, any other near a fighter that a person plays.
 * @param world The world.
 */
void Scene_QueueEventProps(Shared_World *world);

/**
 * Builds the pose of every registered actor, of every player and of the weapon of each player with a view, with their
 * attachment effects. The draw then finds each pose made.
 * @param world The world.
 */
void Scene_StepActorPoses(Shared_World *world);

/**
 * Spawns the glint of each marked model near a player whose view is monochrome, on a step that ends an authored frame.
 * @param world The world.
 */
void Scene_StepGlints(Shared_World *world);

#endif
