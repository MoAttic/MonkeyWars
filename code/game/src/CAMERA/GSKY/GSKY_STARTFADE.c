#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

/* The native ABI receives full words. Narrowing happens at the byte stores,
 * so callers may pass values such as 0x80 and 0xFF without sign extension. */
void Gsky_StartFade(GameplayCamera *camera, s32 requestedFadeMode, s32 startValue, s32 endValue, s32 stepAmount, s32 redChannel, s32 greenChannel, s32 blueChannel)
{
    if (camera != 0) {
        camera->fadeStep = (s8)stepAmount;
        camera->fadeMode = (s8)requestedFadeMode;
        camera->fadeStart = (s8)startValue;
        camera->fadeEnd = (s8)endValue;
        camera->fadeState = 0;
        camera->fadeRed = (s8)redChannel;
        camera->fadeGreen = (s8)greenChannel;
        camera->fadeBlue = (s8)blueChannel;
        camera->fadeCounter = 0;
        camera->fadeEnabled = 1;
    }
}
