#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"

/* The native ABI receives full words. Narrowing happens at the byte stores,
 * so callers may pass values such as 0x80 and 0xFF without sign extension. */
void Gsky_StartFade(GameplayCamera *camera, s32 requestedFadeMode, s32 startValue, s32 endValue, s32 stepAmount, s32 redChannel, s32 greenChannel, s32 blueChannel)
{
    /* The envelope and the tint travel as one record each, narrowed to the bytes the camera keeps. */
    const struct {
        s8 mode, start, end, step;
    } envelope = {(s8)requestedFadeMode, (s8)startValue, (s8)endValue, (s8)stepAmount};
    const struct {
        s8 red, green, blue;
    } tint = {(s8)redChannel, (s8)greenChannel, (s8)blueChannel};
    if (camera != 0) {
        camera->fadeStep = envelope.step;
        camera->fadeMode = envelope.mode;
        camera->fadeStart = envelope.start;
        camera->fadeEnd = envelope.end;
        camera->fadeState = 0;
        camera->fadeRed = tint.red;
        camera->fadeGreen = tint.green;
        camera->fadeBlue = tint.blue;
        camera->fadeCounter = 0;
        camera->fadeEnabled = 1;
    }
}
