#ifndef CAMERA_GSKY_GSKY_SETPLAYERVIEWINPUTS_H
#define CAMERA_GSKY_GSKY_SETPLAYERVIEWINPUTS_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"

void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bobSuppression, f32 lensFlareInputOne, f32 lensFlareInputTwo, f32 lensFlareInputThree, f32 lensFlareInputFour, f32 floorSampleX, f32 floorSampleY, f32 floorSampleZ, f32 floorHeightOffset, Shared_Quad floorSampleData, void *floorPolygon, f32 requestedZoomBlend, f32 requestedZoomFov);
#endif
