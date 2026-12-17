#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "OVLGAME/MENU_CONTROLLER_SELECTION_VIEW.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "MENU/PLAYERSETTINGS.H"
#include "MENU/MISC/CONFIRMING_SETMENUCONTROLLERPAKENABLED.H"

#if defined(VERSION_EU)
unsigned int g_confirmationDialogCallbackAddressWordsEu[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* Selects a field's text according to its type and option byte. */
#include "TYPES.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow2EnabledText;
#else
#line 24
extern char *g_menuToggleRow2EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow2DisabledText;
#else
#line 25
extern char *g_menuToggleRow2DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow3EnabledText;
#else
#line 26
extern char *g_menuToggleRow3EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow3DisabledText;
#else
#line 27
extern char *g_menuToggleRow3DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow4EnabledText;
#else
#line 28
extern char *g_menuToggleRow4EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow4DisabledText;
#else
#line 29
extern char *g_menuToggleRow4DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow5EnabledText;
#else
#line 30
extern char *g_menuToggleRow5EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow5DisabledText;
#else
#line 31
extern char *g_menuToggleRow5DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow6EnabledText;
#else
#line 32
extern char *g_menuToggleRow6EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow6DisabledText;
#else
#line 33
extern char *g_menuToggleRow6DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow7EnabledText;
#else
#line 34
extern char *g_menuToggleRow7EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow7DisabledText;
#else
#line 35
extern char *g_menuToggleRow7DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow8EnabledText;
#else
#line 36
extern char *g_menuToggleRow8EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow8DisabledText;
#else
#line 37
extern char *g_menuToggleRow8DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow9EnabledText;
#else
#line 38
extern char *g_menuToggleRow9EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow9DisabledText;
#else
#line 39
extern char *g_menuToggleRow9DisabledText;
#endif
#include "MENU/OPTION_TEXT_TYPE.H"


s32 Confirming_SelectToggleRowText(ToggleRowTextView *row) {
    s32 optionType;

    optionType = row->toggleRow;
    switch (optionType) {
    case 2:
    default:
        if (g_gameSettings.menuToggles[0] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow2EnabledText);
#else
#line 51
            row->text = &g_menuToggleRow2EnabledText;
#endif
#line 52
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow2DisabledText);
#else
#line 53
            row->text = &g_menuToggleRow2DisabledText;
#endif
#line 54
        }
        break;
    case 3:
        if (g_gameSettings.menuToggles[1] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow3EnabledText);
#else
#line 58
            row->text = &g_menuToggleRow3EnabledText;
#endif
#line 59
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow3DisabledText);
#else
#line 60
            row->text = &g_menuToggleRow3DisabledText;
#endif
#line 61
        }
        break;
    case 4:
        if (g_gameSettings.menuToggles[2] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow4EnabledText);
#else
#line 65
            row->text = &g_menuToggleRow4EnabledText;
#endif
#line 66
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow4DisabledText);
#else
#line 67
            row->text = &g_menuToggleRow4DisabledText;
#endif
#line 68
        }
        break;
    case 5:
        if (g_gameSettings.menuToggles[3] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow5EnabledText);
#else
#line 72
            row->text = &g_menuToggleRow5EnabledText;
#endif
#line 73
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow5DisabledText);
#else
#line 74
            row->text = &g_menuToggleRow5DisabledText;
#endif
#line 75
        }
        break;
    case 6:
        if (g_gameSettings.menuToggles[4] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow6EnabledText);
#else
#line 79
            row->text = &g_menuToggleRow6EnabledText;
#endif
#line 80
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow6DisabledText);
#else
#line 81
            row->text = &g_menuToggleRow6DisabledText;
#endif
#line 82
        }
        break;
    case 7:
        if (g_gameSettings.menuToggles[5] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow7EnabledText);
#else
#line 86
            row->text = &g_menuToggleRow7EnabledText;
#endif
#line 87
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow7DisabledText);
#else
#line 88
            row->text = &g_menuToggleRow7DisabledText;
#endif
#line 89
        }
        break;
    case 8:
        if (g_gameSettings.menuToggles[6] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow8EnabledText);
#else
#line 93
            row->text = &g_menuToggleRow8EnabledText;
#endif
#line 94
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow8DisabledText);
#else
#line 95
            row->text = &g_menuToggleRow8DisabledText;
#endif
#line 96
        }
        break;
    case 9:
        if (g_gameSettings.menuToggles[8] != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow9EnabledText);
#else
#line 100
            row->text = &g_menuToggleRow9EnabledText;
#endif
#line 101
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(row->text, &g_menuToggleRow9DisabledText);
#else
#line 102
            row->text = &g_menuToggleRow9DisabledText;
#endif
#line 103
        }
        break;
    }
    return 0;
}
#endif

/* note: Clears eight status bytes and selects the first available profile. */
void SoundElement_DisableMusicGainOverride(void);
extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);
extern unsigned char g_controllerProfiles[];
#define g_controllerProfiles STORAGE_VIEW(g_controllerProfiles, s32)
extern unsigned char g_playerPartnerNameFallback[];
#define g_playerPartnerNameFallback STORAGE_VIEW(g_playerPartnerNameFallback, s32)
extern unsigned char g_gameSettingsRecordActiveFlagBase[];
#define g_gameSettingsRecordActiveFlagBase STORAGE_VIEW(g_gameSettingsRecordActiveFlagBase, struct ConfirmingControllerStatusView [])










void Confirming_SelectConfirmingController(MenuControllerSelectionView *menuOwner) {
    ConfirmingControllerSettingsView *settings;
    s8 *status;
    s32 *profile;
    s32 i;

    i = 7;
    status = (s8 *)&g_gameSettingsRecordActiveFlagBase[0];
    for (; i >= 0; i--) {
        ((ConfirmingControllerStatusView *)status)->confirmed = 0;
        status -= sizeof(Shared_PlayerSettingsRecord);
    }
    i = 0;
    settings = (ConfirmingControllerSettingsView *)&g_playerPartnerNameFallback;
    for (; i < 4; i++) {
        profile = (s32 *)((char *)&g_controllerProfiles + i * sizeof(ControllerProfile));
        if (Control_IsAButtonPressed(profile) != 0) {
            settings->controllerSelected = 1;
            settings->controllerIndex = i;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(menuOwner->controllerProfile, profile);
#else
#line 145
            menuOwner->controllerProfile = profile;
#endif
#line 146
            break;
        }
    }
    SoundElement_DisableMusicGainOverride();
}

/** Dispatches to Control_EnableControllerPak_CmenuprofileOpentimedplayerdialog or Control_DisableControllerPakDe with a byte read from menuStorage->widget->controllerPort, chosen by enabled. */

extern void Control_EnableControllerPak(s32 arg);
extern void Control_DisableControllerPak(s32 arg);






void Confirming_SetMenuControllerPakEnabled(void *menuStorage, s32 enabled) {
    s32 val;
    PlayerProfileMenuContext *menu = menuStorage;

#if __SIZEOF_POINTER__ > 4
    val = GUEST_GET(menu->widget, PakMenuSlot *)->controllerPort;
#else
#line 166
    val = menu->widget->controllerPort;
#endif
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
