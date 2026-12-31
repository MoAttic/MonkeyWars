#ifndef ENGINE_SCENE_LOADLEVELRESOURCES_H
#define ENGINE_SCENE_LOADLEVELRESOURCES_H
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL.H"
extern void Scene_UpdateActorVisibility(Shared_World *world);
extern void Scene_DispatchEnabledEntityTrigger(Shared_World *world, LevelItem *item);
struct SharedPlayer;
/**
 * Shows the gauge the control mode of a player asks for, under the name of its character.
 * @param player A player of the match. One with no control mode has no gauge.
 */
void Scene_StartStatusBar(struct SharedPlayer *player);
#endif
