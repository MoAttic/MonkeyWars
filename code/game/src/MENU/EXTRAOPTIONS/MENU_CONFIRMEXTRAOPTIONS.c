#include "PORT/STORAGE_VIEW.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "MENU/STATE.H"
#include "TYPES.H"

#if !(defined(VERSION_DE))
/* Calls MarkMenuEventHandled, then Menu_ShowExtraOptionsPanel when the word at offset 0x34 of the object g_extraOptionsScreen
   points to is clear, or SmpSlider_SetTransitionMode on its first word with 2 and Menu_ApplyExtraOptionFlags otherwise.
   Returns zero. */
struct StateMenuConfirmGermanExtraOptions;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_extraOptionsScreen;
#else
#line 11
extern GUEST_PTR_FIELD(void *) g_extraOptionsScreen;
#define g_extraOptionsScreen STORAGE_VIEW(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *)
#endif
extern void MarkMenuEventHandled(void);

extern void SmpSlider_SetTransitionMode(void *, s32);


s32 Menu_ConfirmExtraOptions(void) {
    struct StateMenuConfirmGermanExtraOptions *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *);
#else
#line 21
    state = g_extraOptionsScreen;
#endif
    if (state->ready == 0) {
        Menu_ShowExtraOptionsPanel();
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_GET(state->first, void *), 2);
#else
#line 25
        SmpSlider_SetTransitionMode(state->first, 2);
#endif
#line 26
        Menu_ApplyExtraOptionFlags();
    }
    return 0;
}
#endif
