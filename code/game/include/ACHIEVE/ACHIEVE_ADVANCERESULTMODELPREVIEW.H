#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ACHIEVE_ACHIEVE_ADVANCERESULTMODELPREVIEW_H
#define ACHIEVE_ACHIEVE_ADVANCERESULTMODELPREVIEW_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
struct SelectionMessageScreen {
    MenuRules rules;
    char pad20[0x24 - 0x20];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 11
    void *item;
#endif
#line 12
    char pad28[0x90 - 0x28];
    s32 started;
    char pad94[0x9C - 0x94];
    s32 first;
    char padA0[0xB0 - 0xA0];
    s32 second;
    char padB4[0x188 - 0xB4];
    s32 third;
    char pad18C[0x1C0 - 0x18C];
    s32 busy;
};
extern void Achieve_AdvanceResultModelPreview(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_ACHIEVE_ADVANCERESULTMODELPREVIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ACHIEVE_ACHIEVE_ADVANCERESULTMODELPREVIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
