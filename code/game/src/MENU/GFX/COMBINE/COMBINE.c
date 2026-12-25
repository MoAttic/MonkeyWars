#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "MENU/GFX/RECT.H"

extern s32 g_combineRenderStateEnabled;
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) {
    const u32 bits = (u32)flags;

    g_combineRenderSwitches[0] = (bits & 0x5u) == 0x5u;
    g_combineRenderSwitches[1] = (bits & 0x30u) == 0x30u;
    g_combineRenderSwitches[2] = (bits & 0x300u) == 0x300u;
    g_combineRenderSwitches[3] = (bits & 0x3000u) == 0x3000u;
    g_combineRenderSwitches[4] = (bits & 0x30000u) == 0x30000u;
    Rect_ResetRenderState();
    g_combineRenderStateEnabled = 1;
}
