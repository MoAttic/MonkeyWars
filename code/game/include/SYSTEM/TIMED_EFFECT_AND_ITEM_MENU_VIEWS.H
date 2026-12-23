#include "PORT/PTR_OPS.H"
#line 1
#ifndef SYSTEM_TIMED_EFFECT_AND_ITEM_MENU_VIEWS_H
#define SYSTEM_TIMED_EFFECT_AND_ITEM_MENU_VIEWS_H
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/ITEMRECAT20V1.H"
struct EffectColorContribution {
    f32 auxiliaryAlpha;
    f32 alpha;
    f32 red;
    f32 green;
    f32 blue;
};

struct Sprite {
    s32 format;
    void *data;
#line 43
    s32 primaryData;
    s32 secondaryData;
    f32 width;
    f32 height;
    f32 extentX;
    f32 extentY;
    f32 step;
    s32 flags; /* 0x3C */
};
struct ToggleMenu {
    u8 state;
    u8 timer;
    MenuItem items[4];
    u16 selected;
    s16 blink;
    s32 frame;
};

extern void Fx_AccumulateEffectComponents(EffectColorContribution *contribution);
extern void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data, s32 remainingCalls, f32 interval);
extern void Fx_ClampScalarRange(f32 *scalarPointer);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
