#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "MENU/PLAYERSETTINGS.H"
#include "MENU/MISC/CONFIRMING_SETMENUCONTROLLERPAKENABLED.H"


/* note: Clears eight status bytes and selects the first available profile. */
extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);










void Confirming_SelectConfirmingController(Shared_MenuInput *menuOwner) {
    Shared_PlayerSettingsRecord *settings;
    s32 *profile;
    s32 i;

    for (i = 7; i >= 0; i--) {
        g_gameSettings.playerSettings[i].enabled = 0;
    }
    i = 0;
    settings = (Shared_PlayerSettingsRecord *)g_playerPartnerNameFallback;
    for (; i < 4; i++) {
        profile = (s32 *)&g_controllerProfiles[i];
        if (Control_IsAButtonPressed(profile) != 0) {
            settings->enabled = 1;
            settings->slot = i;
            menuOwner->buttons = profile;
#line 146
            break;
        }
    }
}

/** Dispatches to Control_EnableControllerPak_CmenuprofileOpentimedplayerdialog or Control_DisableControllerPakDe with a byte read from menuStorage->widget->controllerPort, chosen by enabled. */

extern void Control_EnableControllerPak(s32 arg);
extern void Control_DisableControllerPak(s32 arg);






void Confirming_SetMenuControllerPakEnabled(void *menuStorage, s32 enabled) {
    s32 val;
    PlayerProfileMenuContext *menu = menuStorage;

    val = ((PakMenuSlot *)(menu->widget))->controllerPort;
#line 167
    if (enabled != 0) {
        Control_EnableControllerPak(val);
    } else {
        Control_DisableControllerPak(val);
    }
}

#include "COMMON/SESSIONHANDLERROW.H"
extern f32 g_confirmationDialogDefaultTimeLimit;

void Confirming_InitMatchCounters(f32 duration, s32 mode, s32 option, s32 teams, s32 last) {
    s32 i;
    CGameStatus *state = &g_gameSettings.counters;
    CGameStatus *result;
    state->m_bFragTagOn = option;
    state->teams = teams;
    state->m_CTFPlayerWithFlag = 0;
    state->timeLimit = duration * g_confirmationDialogTimeScale;
    state->mask = 0xA00;
    state->mode = mode;
    state->elapsed = 0;
    state->m_bCTFOn = last;
    for (i = 0; i < 5; i++) {
        state->scores[i] = 0;
        state->counts[i] = 0;
    }
    result = &g_gameSettings.counters;
    result->round = 0;
    result->state = 0;
    if (result->timeLimit == 0.0f) {
        result->timeLimit = g_confirmationDialogDefaultTimeLimit;
    }
}
