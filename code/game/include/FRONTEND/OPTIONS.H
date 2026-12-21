#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_OPTIONS_H
#define FRONTEND_OPTIONS_H
#include "TYPES.H"




extern s32 CTrialCatalogue_DispatchOptionsEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra);

struct MatchOptionsScreen;
struct MatchOptionsScreen {
    s32 transition[7];
    void *selectWidget;
#line 14
    void *cursorWidget;
#line 15
    void *widget24;
#line 16
    void *widget28;
#line 17
    void *widget2C;
#line 18
    void *widget30;
#line 19
    void *widget34;
#line 20
    s32 countCap;
    s32 countDefault;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
