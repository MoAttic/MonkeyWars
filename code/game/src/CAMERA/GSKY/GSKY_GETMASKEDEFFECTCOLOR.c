#include "COMMON/VIEWFLAGS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "CAMERA/GSKY_GETMASKEDEFFECTCOLOR.H"

void Gsky_GetMaskedEffectColor(GameplayCamera *camera, s8 *red, s8 *green, s8 *blue) {
    if ((u32)g_gameSettings.flags & 0x4000u) {
        *red = 0;
        *green = 0;
        *blue = 0;
        return;
    }
    *red = (s8)((u32)camera->color[0] & 0xF8u);
    *green = (s8)((u32)camera->color[1] & 0xF8u);
    *blue = (s8)((u32)camera->color[2] & 0xF8u);
}
