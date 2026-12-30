#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "CAMERA/GSKY/GSKY_CONTAINSVISIBLEPOINT.H"

extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);

s32 Gsky_ContainsVisiblePoint(void *cameraAddress, CVector3 testPoint) {
    return Visdata_ContainsPoint((f32 (*)[4])&((GameplayCamera *)cameraAddress)->clipPlanes, &testPoint.x);
}
