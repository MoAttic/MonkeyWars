#include "PORT/STORAGE_VIEW.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "MENU/STATE.H"
#include "TYPES.H"

#if !(defined(VERSION_DE))
/* Calls MarkMenuEventHandled, then Menu_ShowExtraOptionsPanel when the word at offset 0x34 of the object g_extraOptionsScreen
   points to is clear, or SmpSlider_SetTransitionMode on its first word with 2 and Menu_ApplyExtraOptionFlags otherwise.
   Returns zero. */
struct StateMenuConfirmGermanExtraOptions;

extern void *g_extraOptionsScreen;
extern void MarkMenuEventHandled(void);

extern void SmpSlider_SetTransitionMode(void *, s32);


s32 Menu_ConfirmExtraOptions(void) {
    struct StateMenuConfirmGermanExtraOptions *state;

    MarkMenuEventHandled();
    state = ((struct StateMenuConfirmGermanExtraOptions *)(g_extraOptionsScreen));
    if (state->ready == 0) {
        Menu_ShowExtraOptionsPanel();
    } else {
        SmpSlider_SetTransitionMode(((void *)(state->first)), 2);
#line 26
        Menu_ApplyExtraOptionFlags();
    }
    return 0;
}
#endif
