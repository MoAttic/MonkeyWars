#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "MATH/CORE_ENG.H"

#if defined(VERSION_US)
extern s32 Widget_ComputeWidgetBounds(QuadENGDrawNumericWidgetChildren *, QuadENGDrawNumericWidgetChildren *, void *, Args *);

extern void ENG_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);


extern void Widget_DrawVisibleSiblings(void *, Args);

s32 Event_IgnoreWidgetValueUs(s32 unusedValue) {
    unusedValue << 0;
    return 0;
}

void Event_DrawClippedWidgetChildren(void *widget, Args args) {
    NumericWidgetChildView *record = widget;
    QuadENGDrawNumericWidgetChildren first;
    QuadENGDrawNumericWidgetChildren basis;
    QuadENGDrawNumericWidgetChildren value;
    QuadENGDrawNumericWidgetChildren transformed;
    s32 changed;

    changed = 0;
    if (Widget_ComputeWidgetBounds(&first, &basis, widget, &args) != 0) {
        if ((record->flags & 0x200) != 0) {
            ENG_GetClipBounds(&value.x, &value.z, &value.y, &value.w);
            transformed = value;
            Node_ClampRectToClip(&transformed, &basis);
            ENG_SetClipBounds(transformed.x, transformed.z,
                          transformed.y, transformed.w);
            changed = 1;
        }
        Widget_DrawVisibleSiblings(record->firstChild, args);
        if (changed != 0) {
            ENG_SetClipBounds(value.x, value.z, value.y, value.w);
        }
    }
}
#endif

#if defined(VERSION_US)
unsigned int s_prefText[1] = {
    0x50726566,
};
#endif
