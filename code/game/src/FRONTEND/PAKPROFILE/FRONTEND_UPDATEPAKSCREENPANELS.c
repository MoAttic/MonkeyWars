#include "COMMON/SCREEN.H"
#include "include_asm.h"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/PAKINTERFACE_UPDATEPLAYERPANELANIMATIONS.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Animates the two menu panels through open, close and countdown states and updates the active team menu. */

extern void SmXlate_SwitchScreen(s32);
extern void Tsmos_ActivateControllerState(void);
extern void SmpFlicker_RestoreFlickerValue(void *);
extern void SmpFlicker_StartFlicker(void *, s32);

extern s32 SmpFlicker_IsFlickerIdle(void *);
#if RAGE_NATIVE_SETTINGS
extern void PAKInterface_TypeNameKeys(void);
extern void PAKInterface_ClearNameEntry(void);
#endif
s32 Frontend_UpdatePakScreenPanels(s32 unused0, s32 unused1, s32 event) {
    s32 readyState;
    s32 openFramesLeft;
    s32 closeFramesLeft;
    s32 unusedPanelState;
    s32 unusedPanelTimer;
    s32 unusedPanelResult;
    MenuWidget *closeTop;
    MenuWidget *closeBottom;
    MenuWidget *openTop;
    MenuWidget *openBottom;

    if (g_selectionMessageStage < 2) {
#if __SIZEOF_POINTER__ > 4
        readyState = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready;
#else
#line 33
        readyState = g_pakProfileScreenState->ready;
#endif
        switch (readyState) {
        case 1:
#if __SIZEOF_POINTER__ > 4
            openTop = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->top, MenuWidget *);
#else
#line 36
            openTop = g_pakProfileScreenState->top;
#endif
#if __SIZEOF_POINTER__ > 4
            openTop->x = (u16) (openTop->x + (u16) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->topStep);
#else
#line 37
            openTop->x = (u16) (openTop->x + (u16) g_pakProfileScreenState->topStep);
#endif
#if __SIZEOF_POINTER__ > 4
            openBottom = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->bottom, MenuWidget *);
#else
#line 38
            openBottom = g_pakProfileScreenState->bottom;
#endif
#if __SIZEOF_POINTER__ > 4
            openBottom->x = (u16) (openBottom->x - (u16) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->bottomStep);
#else
#line 39
            openBottom->x = (u16) (openBottom->x - (u16) g_pakProfileScreenState->bottomStep);
#endif
#if __SIZEOF_POINTER__ > 4
            openFramesLeft = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer - 1;
#else
#line 40
            openFramesLeft = g_pakProfileScreenState->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = openFramesLeft;
#else
#line 41
            g_pakProfileScreenState->timer = openFramesLeft;
#endif
            if (openFramesLeft <= 0) {
                SoundElement_PlayFlatSound(3705);
                /* title is the panel's item handle, kept untyped in the animation state */
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((SlotSelectionWidget *) GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->title, MenuWidget *), 1);
#else
#line 45
                Widget_SetWidgetFlag08((SlotSelectionWidget *) g_pakProfileScreenState->title, 1);
#endif
#if __SIZEOF_POINTER__ > 4
                SmpFlicker_StartFlicker(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->music, void *), 4);
#else
#line 46
                SmpFlicker_StartFlicker(g_pakProfileScreenState->music, 4);
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready = 4;
#else
#line 47
                g_pakProfileScreenState->ready = 4;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = 4;
#else
#line 48
                g_pakProfileScreenState->timer = 4;
#endif
            }
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            closeTop = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->top, MenuWidget *);
#else
#line 52
            closeTop = g_pakProfileScreenState->top;
#endif
#if __SIZEOF_POINTER__ > 4
            closeTop->x = (u16) (closeTop->x - (u16) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->topStep);
#else
#line 53
            closeTop->x = (u16) (closeTop->x - (u16) g_pakProfileScreenState->topStep);
#endif
#if __SIZEOF_POINTER__ > 4
            closeBottom = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->bottom, MenuWidget *);
#else
#line 54
            closeBottom = g_pakProfileScreenState->bottom;
#endif
#if __SIZEOF_POINTER__ > 4
            closeBottom->x = (u16) (closeBottom->x + (u16) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->bottomStep);
#else
#line 55
            closeBottom->x = (u16) (closeBottom->x + (u16) g_pakProfileScreenState->bottomStep);
#endif
#if __SIZEOF_POINTER__ > 4
            closeFramesLeft = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer - 1;
#else
#line 56
            closeFramesLeft = g_pakProfileScreenState->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = closeFramesLeft;
#else
#line 57
            g_pakProfileScreenState->timer = closeFramesLeft;
#endif
            if (closeFramesLeft <= 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready = 3;
#else
#line 59
                g_pakProfileScreenState->ready = 3;
#endif
                MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                SmXlate_SwitchScreen(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->focus);
#else
#line 61
                SmXlate_SwitchScreen(g_pakProfileScreenState->focus);
#endif
                return 0;
            }
            break;
        case 3:
            Tsmos_ActivateControllerState();
            break;
        case 4:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = RW_CLAMP(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer - 1, 0, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer);
#else
#line 69
            g_pakProfileScreenState->timer = RW_CLAMP(g_pakProfileScreenState->timer - 1, 0, g_pakProfileScreenState->timer);
#endif
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer <= 0) && (SmpFlicker_IsFlickerIdle(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->music, void *)) != 0)) {
#else
#line 70
            if ((g_pakProfileScreenState->timer <= 0) && (SmpFlicker_IsFlickerIdle(g_pakProfileScreenState->music) != 0)) {
#endif
#if __SIZEOF_POINTER__ > 4
                SmpFlicker_RestoreFlickerValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->music, void *));
#else
#line 71
                SmpFlicker_RestoreFlickerValue(g_pakProfileScreenState->music);
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready = 3;
#else
#line 72
                g_pakProfileScreenState->ready = 3;
#endif
            }
            break;
        case 5:
            SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready = 2;
#else
#line 77
            g_pakProfileScreenState->ready = 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->timer = 4;
#else
#line 78
            g_pakProfileScreenState->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((SlotSelectionWidget *) GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->title, MenuWidget *), 0);
#else
#line 79
            Widget_SetWidgetFlag08((SlotSelectionWidget *) g_pakProfileScreenState->title, 0);
#endif
            break;
        }
#if RAGE_NATIVE_SETTINGS
        /* Keys typed on the name entry land before the panels animate, so the frame draws them. */
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready == 3) {
            PAKInterface_TypeNameKeys();
        } else {
            PAKInterface_ClearNameEntry();
        }
#else
        if (g_pakProfileScreenState->ready == 3) {
            PAKInterface_TypeNameKeys();
        } else {
            PAKInterface_ClearNameEntry();
        }
#endif
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->ready == 3) PAKInterface_UpdatePlayerPanelAnimations(event);
#else
#line 82
        if (g_pakProfileScreenState->ready == 3) PAKInterface_UpdatePlayerPanelAnimations(event);
#endif
    }
    return 0;
}
