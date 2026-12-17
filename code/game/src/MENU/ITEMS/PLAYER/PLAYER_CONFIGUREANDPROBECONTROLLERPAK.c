#include "COMMON/ACTORRECAT260.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/RECORDRECATCV1.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"

/* Updates display flags and activates the selected resource. */
s32 Player_GetPlayerIndex(void *, void *);

 /* extern */


 /* extern */

 /* extern */


extern s32 g_pakUseScannedChannel[];

/* Updates object display flags and selects the requested resource. */


s32 Player_GetPlayerIndex(void *, void *);

                               /* extern */

 /* const */
extern void Control_EnableControllerPak(s32 kind);
extern s32 g_pakPlayerMessagePending[];
void Player_ConfigureAndProbeControllerPak(ControllerPakMenuContext *menuContext) {
    s32 playerId;
    s32 controllerIndex;
    ControllerPakMenuActorView *pakUnavailableWidgets;
    ControllerPakMenuActorView *pakAvailableWidgets;
    ControllerPakMenuActorView *profileWidgets;
    ControllerPakMenuActorView *transferWidgets;
    ControllerPakMenuActorView *secondaryWidgets;
    ControllerPakMenuActorView *headerWidgets;
    ControllerPakMenuActorView *statusWidgets;
#if __SIZEOF_POINTER__ > 4
    profileWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 42
    profileWidgets = menuContext->actor;
#endif
#line 43
    profileWidgets->flags238 = (s32) (profileWidgets->flags238 | 0x01800000);
#if __SIZEOF_POINTER__ > 4
    transferWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 44
    transferWidgets = menuContext->actor;
#endif
#line 45
    transferWidgets->flags260 = (s32) (transferWidgets->flags260 | 0x01800000);
#if __SIZEOF_POINTER__ > 4
    secondaryWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 46
    secondaryWidgets = menuContext->actor;
#endif
#line 47
    secondaryWidgets->flags1c0 = (s32) (secondaryWidgets->flags1c0 & 0xFE7FFFFF);
#if __SIZEOF_POINTER__ > 4
    headerWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 48
    headerWidgets = menuContext->actor;
#endif
#line 49
    headerWidgets->flags58 = (s32) (headerWidgets->flags58 & 0xFE7FFFFF);
#if __SIZEOF_POINTER__ > 4
    statusWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 50
    statusWidgets = menuContext->actor;
#endif
#line 51
    statusWidgets->flags210 = (s32) (statusWidgets->flags210 & 0xFE7FFFFF);
    g_pakUseScannedChannel[0] = 0;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
#if __SIZEOF_POINTER__ > 4
        pakAvailableWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 56
        pakAvailableWidgets = menuContext->actor;
#endif
#line 57
        pakAvailableWidgets->flags120 = (s32) (pakAvailableWidgets->flags120 | 0x01000000);
    } else {
#if __SIZEOF_POINTER__ > 4
        pakUnavailableWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 59
        pakUnavailableWidgets = menuContext->actor;
#endif
#line 60
        pakUnavailableWidgets->flags120 = (s32) (pakUnavailableWidgets->flags120 & 0xFEFFFFFF);
    }
    playerId = menuContext->playerAddress;
    if (playerId != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_playerViewRenderContext, GUEST_PTR(playerId, void *));
    }
    Control_EnableControllerPak(controllerIndex);
    Note_ProbeStatus(controllerIndex);
}

                          /* const */

void Player_ConfigureControllerPakMenu(ControllerPakMenuContext *menuContext) {
    s32 playerId;
    s32 controllerIndex;
    ControllerPakMenuActorView *pakUnavailableWidgets;
    ControllerPakMenuActorView *pakAvailableWidgets;
    ControllerPakMenuActorView *profileWidgets;
    ControllerPakMenuActorView *transferWidgets;
    ControllerPakMenuActorView *secondaryWidgets;
    ControllerPakMenuActorView *headerWidgets;
    ControllerPakMenuActorView *statusWidgets;

    playerId = menuContext->playerAddress;
    g_pakPlayerMessagePending[0] = 0;
    controllerIndex = 0;
    if (playerId != 0) {
        controllerIndex = Player_GetPlayerIndex(&g_playerViewRenderContext, GUEST_PTR(playerId, void *));
    }
    Control_EnableControllerPak(controllerIndex);
#if __SIZEOF_POINTER__ > 4
    profileWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 90
    profileWidgets = menuContext->actor;
#endif
#line 91
    profileWidgets->flags238 = (s32) (profileWidgets->flags238 | 0x01800000);
#if __SIZEOF_POINTER__ > 4
    transferWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 92
    transferWidgets = menuContext->actor;
#endif
#line 93
    transferWidgets->flags260 = (s32) (transferWidgets->flags260 | 0x01800000);
#if __SIZEOF_POINTER__ > 4
    secondaryWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 94
    secondaryWidgets = menuContext->actor;
#endif
#line 95
    secondaryWidgets->flags1c0 = (s32) (secondaryWidgets->flags1c0 & 0xFE7FFFFF);
#if __SIZEOF_POINTER__ > 4
    headerWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 96
    headerWidgets = menuContext->actor;
#endif
#line 97
    headerWidgets->flags58 = (s32) (headerWidgets->flags58 & 0xFE7FFFFF);
#if __SIZEOF_POINTER__ > 4
    statusWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 98
    statusWidgets = menuContext->actor;
#endif
#line 99
    statusWidgets->flags210 = (s32) (statusWidgets->flags210 & 0xFE7FFFFF);
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
#if __SIZEOF_POINTER__ > 4
        pakAvailableWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 101
        pakAvailableWidgets = menuContext->actor;
#endif
#line 102
        pakAvailableWidgets->flags120 = (s32) (pakAvailableWidgets->flags120 | 0x01000000);
        return;
    }
#if __SIZEOF_POINTER__ > 4
    pakUnavailableWidgets = GUEST_GET(menuContext->actor, ControllerPakMenuActorView *);
#else
#line 105
    pakUnavailableWidgets = menuContext->actor;
#endif
#line 106
    pakUnavailableWidgets->flags120 = (s32) (pakUnavailableWidgets->flags120 & 0xFEFFFFFF);
}
