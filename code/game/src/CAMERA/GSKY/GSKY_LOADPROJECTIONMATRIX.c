#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/CHANNEL.H"
#include "TYPES.H"

extern void R_CaptureViewProjection(const void *record);

void Gsky_LoadProjectionMatrix(void *cameraAddress) {
    GameplayCamera *camera = cameraAddress;
    R_CaptureViewProjection(camera->hudProjection[g_lightingBufferIndex]);
}
