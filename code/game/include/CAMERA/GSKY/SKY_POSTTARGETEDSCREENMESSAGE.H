#ifndef CAMERA_GSKY_SKY_POSTTARGETEDSCREENMESSAGE_H
#define CAMERA_GSKY_SKY_POSTTARGETEDSCREENMESSAGE_H
#include "TYPES.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

struct ScreenMessageOwner;

void Gsky_ActivateAllMessagePools(struct ScreenMessageOwner *owner);
void Gsky_InitializeMessageEntryPool(void *viewAddress);
CCameraText *Gsky_PostTargetedScreenMessage(void *owner, void *pool, u8 *text, intptr_t target, f32 size);
void *Gsky_RecycleFirstScreenMessage(void *screenMessageOwner, GameplayCamera *screenMessagePool);
#endif
