#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

extern s32 Visdata_ContainsPoint(f32 (*planes)[4], f32 *point);

#if __SIZEOF_POINTER__ > 4
s32 Gsky_ContainsVisiblePoint(void *cameraAddress, CVector3 testPoint) {
    return Visdata_ContainsPoint((f32 (*)[4])&((GameplayCamera *)cameraAddress)->clipPlanes, &testPoint.x);
}
#else
s32 Gsky_ContainsVisiblePoint(s32 cameraAddress, Triple testPoint) {
    return Visdata_ContainsPoint((char *)&((GameplayCamera *)cameraAddress)->clipPlanes, &testPoint);
}
#endif
