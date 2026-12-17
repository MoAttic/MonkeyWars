#include "PORT/VALUE_BITS.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "MATH/N64_ENG.H"
extern s32 Widget_ComputeWidgetBounds(Shared_Quad *, Shared_Quad *, MenuWidget *, sm_dldc *);
extern void N64Eng_GetClipBounds(s32 *, s32 *, s32 *, s32 *);
extern s32 Node_ClampRectToClip(Shared_Quad *, Shared_Quad *);
#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
s32 Frontend_ReturnZeroCallback(void) {
    return 0;
}

#if defined(VERSION_EU_X)
void Frontend_DrawEuropeanClippedChildren(MenuWidget *widget, sm_dldc args) {
    Shared_Quad area;
    Shared_Quad basis;
    Shared_Quad saved;
    Shared_Quad clip;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&area, &basis, widget, &args) != 0) {
        if (widget->flags & 0x200) {
            N64Eng_GetClipBounds(&saved.w[0], &saved.w[2], &saved.w[1], &saved.w[3]);
            clip = saved;
            Node_ClampRectToClip(&clip, &basis);
            N64Eng_SetClipBounds(clip.w[0], clip.w[2], clip.w[1], clip.w[3]);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(GUEST_GET(widget->child, MenuWidget *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 34
        Widget_DrawVisibleSiblings(widget->child, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 35
        if (changed != 0) {
            N64Eng_SetClipBounds(saved.w[0], saved.w[2], saved.w[1], saved.w[3]);
        }
    }
}
#endif
#if defined(VERSION_US_REV1)
void Frontend_DrawChildListWithClip(MenuWidget *widget, sm_dldc args) {
    Shared_Quad area;
    Shared_Quad basis;
    Shared_Quad saved;
    Shared_Quad clip;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&area, &basis, widget, &args) != 0) {
        if (widget->flags & 0x200) {
            N64Eng_GetClipBounds(&saved.w[0], &saved.w[2], &saved.w[1], &saved.w[3]);
            clip = saved;
            Node_ClampRectToClip(&clip, &basis);
            N64Eng_SetClipBounds(clip.w[0], clip.w[2], clip.w[1], clip.w[3]);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(GUEST_GET(widget->child, MenuWidget *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 58
        Widget_DrawVisibleSiblings(widget->child, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 59
        if (changed != 0) {
            N64Eng_SetClipBounds(saved.w[0], saved.w[2], saved.w[1], saved.w[3]);
        }
    }
}
#endif
#endif

#if defined(VERSION_EU_X)
unsigned int func_8040CB3C_eu_x_padding_FCB3C[1] = {
    0x4601A501,
};
#endif
