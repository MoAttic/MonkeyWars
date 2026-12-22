#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "MENU/GFX/RECT.H"

extern s32 g_combineRenderStateEnabled;
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    g_combineRenderSwitches[0] = (flags & 0x5) == 0x5;
    g_combineRenderSwitches[1] = (flags & 0x30) == 0x30;
    g_combineRenderSwitches[2] = (flags & 0x300) == 0x300;
    g_combineRenderSwitches[3] = (flags & 0x3000) == 0x3000;
    g_combineRenderSwitches[4] = (flags & 0x30000) == 0x30000;
    Rect_ResetRenderState();
    g_combineRenderStateEnabled = 1;
}
