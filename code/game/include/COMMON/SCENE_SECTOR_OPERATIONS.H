/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_SCENE_SECTOR_OPERATIONS_H
#define COMMON_SCENE_SECTOR_OPERATIONS_H
#include "COMMON/WORLDSORTENTRY.H"
s32 Scene_TestSectorSectionTwoEntries(struct Shared_World *world);
void *Scene_GetStridedActorRecord(struct Shared_World *world, int index);
void Scene_CollectSecondarySpecialActors(LevelActorArrayView *scene);
#endif
