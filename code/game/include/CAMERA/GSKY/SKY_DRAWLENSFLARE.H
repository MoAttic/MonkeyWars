#ifndef CAMERA_GSKY_SKY_DRAWLENSFLARE_H
#define CAMERA_GSKY_SKY_DRAWLENSFLARE_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

void Gsky_DrawObjectFlares(GameplayCamera *view);
void Sky_DrawLensFlare(const GameplayCamera *camera, f32 x, f32 y, f32 intensity, s32 special, s32 unused);
void Sky_InitializeLensFlareState(GameplayCamera *camera);
#endif
