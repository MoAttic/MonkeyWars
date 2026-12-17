#include "COMMON/NUMBERPADSCREEN.H"
#include "TYPES.H"
#include "COMMON/SCREEN.H"

#if !(defined(VERSION_DE) || defined(VERSION_EU_X))
s32 Menu_HandleExtraOptionsChoice(void) {
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->open == 0) {
#else
#line 8
    if (g_extraOptionsScreen->open == 0) {
#endif
        Menu_ShowExtraOptionsPanel();
    } else {
        switch (Menu_GetFocusedElementId()) {
        case 940:
#if __SIZEOF_POINTER__ > 4
            SmpSlider_SetTransitionMode(GUEST_PTR(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->dialog, struct SliderTransitionView *), 2);
#else
#line 13
            SmpSlider_SetTransitionMode(GUEST_PTR(g_extraOptionsScreen->dialog, void *), 2);
#endif
#line 14
            Menu_ApplyExtraOptionFlags();
            break;
        case 950:
            Menu_OpenOptionsKeypad();
            break;
        }
    }
    return 0;
}
#endif
