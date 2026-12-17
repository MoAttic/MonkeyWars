#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_OPTIONS_H
#define FRONTEND_OPTIONS_H
#include "TYPES.H"




extern s32 CTrialCatalogue_DispatchOptionsEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra);

struct MatchOptionsScreen;
struct MatchOptionsScreen {
    s32 transition[7];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr selectWidget;
#else
#line 13
    void *selectWidget;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cursorWidget;
#else
#line 14
    void *cursorWidget;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget24;
#else
#line 15
    void *widget24;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget28;
#else
#line 16
    void *widget28;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget2C;
#else
#line 17
    void *widget2C;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget30;
#else
#line 18
    void *widget30;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget34;
#else
#line 19
    void *widget34;
#endif
#line 20
    s32 countCap;
    s32 countDefault;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_OPTIONS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_OPTIONS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
