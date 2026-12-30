#ifndef GSKY_SKY_H
#define GSKY_SKY_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
extern void Sky_DrawClippedEffectFan(SkyLayerRuntimeView *object, GameplayCamera *view);
extern void *Sky_AllocateEffectNode(Scene *sceneOwner);
extern void Sky_ReleaseEffectNode(Scene *scene, void *effectNode);
extern void Sky_SwapEntries(void *leftRecord, void *rightRecord);
extern s32 Sky_CompareRotorSpeedsDescending(void *leftRecord, void *rightRecord);
extern int Sky_CompareRotorSpeeds(void *first, void *second);

void Sky_DrawDepthSortedSceneEffects(Scene *scene, GameplayCamera *view);
void Sky_UpdateSceneEffects(Scene *scene, GameplayCamera *host);
#endif
