#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/CHANNEL.H"
#include "TYPES.H"

extern void R_CaptureViewProjection(const void *record);

void Gsky_LoadProjectionMatrix(u32 cameraAddress) {
    u32 offset = (g_lightingBufferIndex << 6) + 1096;
    R_CaptureViewProjection(GUEST_PTR(cameraAddress + offset, const void *));
}
