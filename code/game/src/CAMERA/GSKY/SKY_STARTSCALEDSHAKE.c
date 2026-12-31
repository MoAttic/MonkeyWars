#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "TYPES.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"

/* Configures an emitter: stores a position vector, a shared value in three channels, a scale, and three rates converted by the constant in k_cameraInitialBobRateY. */



extern f32 k_cameraInitialBobRateY[2];




void Gsky_StartScaledShake(GameplayCamera *obj, f32 a, f32 b, f32 c, f32 scale, s32 value, CVector3 pos)
{
    if (obj != 0) {
        const f32 k = k_cameraInitialBobRateY[1];
        const CVector3 rates = {.x = a * k, .y = b * k, .z = c * k};
        obj->shake.position = pos;
        obj->shake.scale = scale;
        obj->shake.firstValue = value;
        obj->shake.firstRate = rates.x;
        obj->shake.secondValue = value;
        obj->shake.secondRate = rates.y;
        obj->shake.thirdValue = value;
        obj->shake.thirdRate = rates.z;
    }
}
