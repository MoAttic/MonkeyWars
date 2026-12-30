#ifndef CAMERA_GSKY_SKY_POSTSCALEDSCREENMESSAGE_H
#define CAMERA_GSKY_SKY_POSTSCALEDSCREENMESSAGE_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

struct ScreenMessageOwner;

void *Gsky_FindNearestCamera(struct ScreenMessageOwner *owner, CVector3 *zero);
f32 Gsky_GetMeanViewDistance(struct ScreenMessageOwner *viewOwner, void *targetPosition);
void *Gsky_PostFlaggedScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text);
void Gsky_StartEmitter(char *obj, f32 a, f32 b, f32 c, f32 scale, s32 value, CVector3 pos);
#endif
