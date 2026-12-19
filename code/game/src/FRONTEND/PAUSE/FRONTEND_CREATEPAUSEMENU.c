#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_OPENGAMEPLAYFRONTEND.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "stddef.h"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "PORT/NATIVE_OPTIONS.H"

/* Calls InitFrontendMenus and then SmXlate_SwitchScreen with 1. */
#if defined(VERSION_EU)
extern void Tsmos_InitializeEuropeanFrontend(void);
#else
extern void InitFrontendMenus(void);
#endif
extern void SmXlate_SwitchScreen(int);

void Frontend_OpenGameplayFrontend(void) {

#if defined(VERSION_EU)
Tsmos_InitializeEuropeanFrontend
#else
InitFrontendMenus
#endif
();
    SmXlate_SwitchScreen(1);
}

/* Allocates menu state, selects the language-dependent title and enables the appropriate menu item. */
#if __SIZEOF_POINTER__ > 4
#include "PORT/GUEST_ADDRESS.H"
#include "SCENE/CACHE_FREEMEMORY.H"
extern u32 g_pauseMenuState;
#else
#line 31
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pauseMenuState;
#else
#line 37
extern s32 *g_pauseMenuState;
#endif
#endif
#line 32
extern void *Cache_AllocateMemory(s32 size);
extern void Tsmos_ActivateControllerState(void);
extern void Widget_SetWidgetFlag100(struct Widget *record, int enable);
extern s32 Frontend_GetScreenMode(void),ScenarioSetup_IsCupSelected(void);
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
enum { PAUSE_MENU_FLAGGED_WIDGET_ID = 62 };
#elif defined(VERSION_EU_X)
enum { PAUSE_MENU_FLAGGED_WIDGET_ID = 64 };
#endif
/* The pause screen's panel: the group of its rows, whose gradient is the dim backdrop that darkens the match. The port
 * draws that gradient across the whole target, so the screen tags it. The id is the panel's place in the archive page
 * (read from the US rev 1 page; the other editions' ids follow it as their flagged row's id does). */
#if defined(VERSION_EU_X)
enum { PAUSE_MENU_PANEL_ID = 61 };
#else
enum { PAUSE_MENU_PANEL_ID = 59 };
#endif
s32 Frontend_CreatePauseMenu(MenuWidget *root) {
    s32 *pauseMenuState;
    pauseMenuState = Cache_AllocateMemory(20);
#if __SIZEOF_POINTER__ > 4
    if (!n64c_host_to_guest(pauseMenuState, 20, &g_pauseMenuState)) {
        if (pauseMenuState) Cache_FreeMemory(pauseMenuState);
        return 0;
    }
#else
#line 44
    g_pauseMenuState = pauseMenuState;
#endif
#line 45
    *pauseMenuState = 0;
    SoundElement_StopAudioExceptKey(-1);
    Control_SaveControllerSetup();
    /* The pause panel is centred on the menu surface at every player count. The cartridge moved the root by a fixed
       offset for its split screen modes, which put the panel in a corner of the window. */
    if (!NativeOptions_CentrePauseRoot(root, PAUSE_MENU_PANEL_ID)) {
        if (Frontend_GetScreenMode() == 1) {
            root->x = 98;
            root->y = 69;
        } else if (Frontend_GetScreenMode() == 2) {
            root->x = 105;
        }
    }
    Tsmos_ActivateControllerState();
    NativeOptions_TagFullTargetBackdrop(root, PAUSE_MENU_PANEL_ID);
    /* Skip Map stays in every Arcade match, with or without a cup. A Quickmatch match keeps the row as Shuffle Match.
     * Arcade and Quickmatch both start in controller mode 0, so only the matches of the other modes (Trials) have the
     * row disabled and left out. */
    if ((g_gameSettings.controllerMode != 0) && (Menu_IsQuickmatchMatch() == 0)) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag100((struct Widget *)Node_FindWidgetByResourceId(root, PAUSE_MENU_FLAGGED_WIDGET_ID), 1);
#else
#line 56
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, PAUSE_MENU_FLAGGED_WIDGET_ID), 1);
#endif
#line 57
        NativeOptions_RemovePauseSkipMap(root);
    } else {
        NativeOptions_LabelPauseSkipMap(root, Menu_IsQuickmatchMatch());
    }
    g_gameSession.clockPaused = 1;
    return 0;
}
