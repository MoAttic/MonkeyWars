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

extern void *g_playerCountScreen;

extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpSlider_EnableTransition(void *);
extern int XStdio_FormatBuffer(void *, const char *, ...);

s32 Frontend_CreatePlayerCountScreen(void *screenData) {
    struct PlayerCountScreenState *state;
    void *handle;
    struct MenuWidget *node;
    void *text;

    /* the hub's allocation helper returns its SelectionScreenState view; this unit keeps its own state type */
    ((g_playerCountScreen) = ((struct PlayerCountScreenState *) Cache_AllocateMemory(sizeof(struct PlayerCountScreenState))));
    Tsmos_ActivateControllerState();
    handle = ((void *)(SmpFade_CreateFadeWidget(920, 921)));
    state = ((struct PlayerCountScreenState *)(g_playerCountScreen));
    state->menu = handle;
    SmpSlider_EnableTransition(((void *)(handle)));
    SmpButton_WrapButtonWidget(924);
    /* the MenuWidget view names the alpha byte at +0x10 and the text pointer at +0x34 that the hub's Item omits */
    node = (struct MenuWidget *) Node_FindWidgetByResourceId(screenData, 922);
#line 35
    state = ((struct PlayerCountScreenState *)(g_playerCountScreen));
    ((state->window) = (node));
#line 37
    node->alpha = 15;
    handle = ((void *)(SmpFlicker_CreateFlickerWidget(923, 110)));
#line 39
    state = ((struct PlayerCountScreenState *)(g_playerCountScreen));
    state->button = handle;
    state->delay = 3;
    node = (struct MenuWidget *) Node_FindWidgetByResourceId(screenData, 925);
#line 43
    state = ((struct PlayerCountScreenState *)(g_playerCountScreen));
    text = &state->text;
    ((node->text) = (text));
#line 46
    state->value = 1;
    XStdio_FormatBuffer(text, s_playerCountFormat, 1);
    return 0;
}
#endif
