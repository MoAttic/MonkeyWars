#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_MENUREPLY.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

/* Runs the screen g_playModeMenuState each frame: past stage 1 of g_selectionMessageStage it only calls Tsmos_DeactivateControllerState;
   otherwise it calls Tsmos_ActivateControllerState and, while the opening delay at 0xC runs, counts it down and
   calls SmpSlider_EnableTransition on its menu when it expires; after that, while the menu reports 3, it counts
   the scroll delay at 0x14 down and on expiry scrolls the list at 0x8 back one row, wrapping to
   the menu's own row count, and restarts the delay at 3, and when the menu reports 4 it calls
   MarkMenuEventHandled and leaves through SmXlate_SwitchScreen with the target at 0x18. Returns zero. Adapted
   from Frontend_UpdatePlayerCountScreen with the opening delay added, the scroll delay and target moved and the -1
   target test removed. */







#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playModeMenuState;
#else
#line 22
extern GUEST_PTR_FIELD(void *) g_playModeMenuState;
#define g_playModeMenuState STORAGE_VIEW(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)
#endif
extern void Tsmos_DeactivateControllerState(void);
extern s32 SmpSlider_GetTransitionMode(struct MenuFrontendUpdatePlayModeMenu *);
extern void SmpSlider_EnableTransition(struct MenuFrontendUpdatePlayModeMenu *);

s32 Frontend_UpdatePlayModeMenu(void) {
    s32 result;

    if (g_selectionMessageStage >= 2) {
        Tsmos_DeactivateControllerState();
        return 0;
    }
#if RAGE_NATIVE_SETTINGS
    if (Frontend_UpdateMainMenuWhoosh()) {
        return 0;
    }
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->opening > 0) {
#else
#line 35
    if (g_playModeMenuState->opening > 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->opening == 0) {
#else
#line 36
        if (--g_playModeMenuState->opening == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmpSlider_EnableTransition(GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->menu, struct MenuFrontendUpdatePlayModeMenu *));
#else
#line 37
            SmpSlider_EnableTransition(g_playModeMenuState->menu);
#endif
#line 38
            return 0;
        }
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    switch (result = SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->menu, struct MenuFrontendUpdatePlayModeMenu *))) {
#else
#line 42
    switch (result = SmpSlider_GetTransitionMode(g_playModeMenuState->menu)) {
#endif
#line 43
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->delay <= 0) {
#else
#line 44
        if (--g_playModeMenuState->delay <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionTimer--;
#else
#line 45
            g_playModeMenuState->list->transitionTimer--;
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionTimer + GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionDuration < 0) {
#else
#line 46
            if (g_playModeMenuState->list->transitionTimer + g_playModeMenuState->list->transitionDuration < 0) {
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionTimer = GUEST_GET(GUEST_GET(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->menu, struct MenuFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionDuration;
#else
#line 47
                g_playModeMenuState->list->transitionTimer = g_playModeMenuState->menu->list->transitionDuration;
#endif
#line 48
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->delay = result;
#else
#line 49
            g_playModeMenuState->delay = result;
#endif
        }
        break;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        SmXlate_SwitchScreen(GUEST_GET(g_playModeMenuState, struct StateFrontendUpdatePlayModeMenu *)->target);
#else
#line 54
        SmXlate_SwitchScreen(g_playModeMenuState->target);
#endif
        break;
    default:
        return 0;
    }
    return 0;
}
