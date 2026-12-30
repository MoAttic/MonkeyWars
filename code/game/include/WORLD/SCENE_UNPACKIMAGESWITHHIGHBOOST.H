#include "PORT/PTR_OPS.H"
#line 1
#ifndef WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#define WORLD_SCENE_UNPACKIMAGESWITHHIGHBOOST_H
#include "TYPES.H"
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR3.H"
s32 Scene_ClassifyNearbySpecialActor(SharedPlayer *player, CVector3 *rightVector);
void Scene_RemapFourBitImagePixels(void *unused0, void *table, u8 *remap);
void Scene_UnpackImagesWithHighBoost(void *unused0, void **resource);
void Scene_UnpackImagesWithLowBoost(void *unused0, void **resource);
#endif
