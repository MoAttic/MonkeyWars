#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "TYPES.H"
#include "COMMON/SHARED_MENUREPLY.H"

#if defined(VERSION_US) || defined(VERSION_US_REV1)
/* Builds screen state g_playerCountScreen: allocates 0x24 bytes, sets up the handle for resources
   0x398/0x399, loads resource 0x39C, wires up windows 0x39A and 0x39D, the 0x39B button and
   the delay, and formats s_playerCountFormat into the state's text buffer through XStdio_FormatBuffer. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerCountScreen;
#else
#line 13
extern GUEST_PTR_FIELD(void *) g_playerCountScreen;
#define g_playerCountScreen STORAGE_VIEW(g_playerCountScreen, struct PlayerCountScreenState *)
#endif

extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpSlider_EnableTransition(void *);
extern int XStdio_FormatBuffer(void *, const char *, ...);

s32 Frontend_CreatePlayerCountScreen(s32 screenData) {
    struct PlayerCountScreenState *state;
    s32 handle;
    struct MenuWidget *node;
    void *text;

    /* the hub's allocation helper returns its SelectionScreenState view; this unit keeps its own state type */
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerCountScreen, (struct PlayerCountScreenState *) Cache_AllocateMemory(36));
#else
#line 26
    g_playerCountScreen = (struct PlayerCountScreenState *) Cache_AllocateMemory(36);
#endif
    Tsmos_ActivateControllerState();
    handle = GUEST_WORD(int, SmpFade_CreateFadeWidget(920, 921));
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerCountScreen, struct PlayerCountScreenState *);
#else
#line 29
    state = g_playerCountScreen;
#endif
    state->menu = handle;
    SmpSlider_EnableTransition(GUEST_PTR(handle, void *));
    SmpButton_WrapButtonWidget(924);
    /* the MenuWidget view names the alpha byte at +0x10 and the text pointer at +0x34 that the hub's Item omits */
#if __SIZEOF_POINTER__ > 4
    node = (struct MenuWidget *) Node_FindWidgetByResourceId(GUEST_PTR(screenData, void *), 922);
#else
#line 34
    node = (struct MenuWidget *) Node_FindWidgetByResourceId((void *) screenData, 922);
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerCountScreen, struct PlayerCountScreenState *);
#else
#line 35
    state = g_playerCountScreen;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->window, node);
#else
#line 36
    state->window = node;
#endif
#line 37
    node->alpha = 15;
#if __SIZEOF_POINTER__ > 4
    handle = GUEST_WORD(s32, SmpFlicker_CreateFlickerWidget(923, 110));
#else
#line 38
    handle = GUEST_WORD(int, SmpFlicker_CreateFlickerWidget(923, 110));
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerCountScreen, struct PlayerCountScreenState *);
#else
#line 39
    state = g_playerCountScreen;
#endif
    state->button = handle;
    state->delay = 3;
#if __SIZEOF_POINTER__ > 4
    node = (struct MenuWidget *) Node_FindWidgetByResourceId(GUEST_PTR(screenData, void *), 925);
#else
#line 42
    node = (struct MenuWidget *) Node_FindWidgetByResourceId((void *) screenData, 925);
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerCountScreen, struct PlayerCountScreenState *);
#else
#line 43
    state = g_playerCountScreen;
#endif
    text = &state->text;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(node->text, text);
#else
#line 45
    node->text = text;
#endif
#line 46
    state->value = 1;
    XStdio_FormatBuffer(text, s_playerCountFormat, 1);
    return 0;
}
#endif
