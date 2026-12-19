#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "FRONTEND/MENU_COMMITOPTIONSPAGE.H"

/* Refreshes the option block g_gameSettings from the menu g_optionsPage points to: the bytes at 0x1B, 0x1F
   and 0x580 from the selections SmpButton_GetListSelection reports for its items at 0xC, 0x10 and 0x14, and the
   word at 0x10 from the position SmpSlider_GetSliderItem reports for its item at 8. */





#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 14
extern GUEST_PTR_FIELD(void *) g_optionsPage;
#define g_optionsPage STORAGE_VIEW(g_optionsPage, OptionsCommitContext *)
#endif

extern s32 SmpButton_GetListSelection(void *);

extern s32 SmpSlider_GetSliderItem(void *);

/* Refreshes the option block g_gameSettings from the menu g_gameOptionsScreenState points to: the bytes at 0x1B and 0x580
   from the selections SmpButton_GetListSelection reports for its items at 4 and 8, and the word at 0x10 from
   the position SmpSlider_GetSliderItem reports for its item at 0. */







#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameOptionsScreenState;
#else
#line 30
extern GUEST_PTR_FIELD(void *) g_gameOptionsScreenState;
#define g_gameOptionsScreenState STORAGE_VIEW(g_gameOptionsScreenState, CompactOptionsCommitContext *)
#endif

/* Refreshes the option block g_gameSettings from the menu g_optionsShortcutScreen points to: the bytes at 0x1B and 0x580
   from the selections SmpButton_GetListSelection reports for its items at 0x54 and 0x58, and the word at 0x10 from
   the position SmpSlider_GetSliderItem reports for its item at 0x50. */







#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 42
extern GUEST_PTR_FIELD(void *) g_optionsShortcutScreen;
#define g_optionsShortcutScreen STORAGE_VIEW(g_optionsShortcutScreen, TabOptionsCommitContext *)
#endif

void Menu_CommitOptionsPage(void) {
    Shared_Game *options;
    s32 value;

#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, void *));
    options = &g_gameSettings;
    options->twoPlayerScreenPreference = value;
#else
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, void *));
    options = &g_gameSettings;
    options->bloodMode = value;
    options->twoPlayerScreenPreference = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, void *));
#endif
#else
#line 48
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(g_optionsPage->twoPlayerScreenList);
    options = &g_gameSettings;
    options->twoPlayerScreenPreference = value;
#else
    value = SmpButton_GetListSelection(g_optionsPage->bloodModeList);
    options = &g_gameSettings;
    options->bloodMode = value;
    options->twoPlayerScreenPreference = SmpButton_GetListSelection(g_optionsPage->twoPlayerScreenList);
#endif
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
    options->resolution = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, void *));
#else
#line 58
    options->resolution = SmpButton_GetListSelection(g_optionsPage->resolutionList);
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
    options->lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->gammaSlider, void *));
#else
#line 59
    options->lightingGamma = SmpSlider_GetSliderItem(g_optionsPage->gammaSlider);
#endif
#line 60
}

void Menu_CommitCompactOptionsPage(void) {
#if __SIZEOF_POINTER__ > 4
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->gammaSlider, void *));
#else
#line 64
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(g_gameOptionsScreenState->gammaSlider);
#endif
#line 65
}

void Menu_CommitTabOptionsPage(void) {
#if __SIZEOF_POINTER__ > 4
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->gammaSlider, void *));
#else
#line 87
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(g_optionsShortcutScreen->gammaSlider);
#endif
#line 88
}

#include "PORT/NATIVE_OPTIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/REQUESTRECAT10.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"

extern struct PlayerSettingsOptionRow g_characterPortraitRecords[];
extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);
extern s32 Player_HasProfileUnlockFlag(char *, s32);
extern unsigned char g_localPlayerProfiles[];

int NativeOptions_GetBloodColor(void) {
    return g_gameSettings.bloodMode;
}

void NativeOptions_SetBloodColor(int value) {
    g_gameSettings.bloodMode = value;
}

int NativeOptions_GetTwoPlayerLayout(void) {
    return g_gameSettings.twoPlayerScreenPreference;
}

void NativeOptions_SetTwoPlayerLayout(int value) {
    g_gameSettings.twoPlayerScreenPreference = value;
}

int NativeOptions_GameMode(void) {
    return g_gameSettings.controllerMode;
}

int NativeOptions_IsBotSeated(int slot) {
    return g_gameSettings.slots[slot].enabled == 1 && g_gameSettings.slots[slot].controller == 1;
}

static int pause_loadout_append_icon(int *weapons_out, int count, int max_weapons, int icon) {
    int i;
    if (icon < 0 || count >= max_weapons) {
        return count;
    }
    for (i = 0; i < count; i++) {
        if (weapons_out[i] == icon) {
            return count;
        }
    }
    weapons_out[count] = icon;
    return count + 1;
}

/* The seat the pause page shows: the first enabled human, else the first enabled seat, else seat 0. */
static int pause_loadout_player(void) {
    int player = -1;
    int i;

    for (i = 0; i < 8; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1 && g_gameSettings.slots[i].controller == 0) {
            player = i;
            break;
        }
    }
    if (player < 0) {
        for (i = 0; i < 8; i++) {
            if (g_gameSettings.playerSettings[i].enabled == 1) {
                player = i;
                break;
            }
        }
    }
    if (player < 0) {
        player = 0;
    }
    return player;
}

int NativeOptions_GetPauseCharacter(int *row_out) {
    const int character = (int)g_gameSettings.playerSettings[pause_loadout_player()].character;
    const int row = Key_FindKeyIndex(character);

    if (row_out) {
        *row_out = row;
    }
    return row >= 0 ? character : -1;
}

int NativeOptions_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons) {
    const int player = pause_loadout_player();
    int i;
    int count = 0;
    s32 character;
    s32 row;

    if (portrait_out) {
        *portrait_out = -1;
    }
    if (max_weapons < 0) {
        max_weapons = 0;
    }
    character = (s32)g_gameSettings.playerSettings[player].character;
    row = Key_FindKeyIndex(character);
    if (portrait_out && row >= 0) {
        *portrait_out = g_characterPortraitRecords[row].portrait;
    }
    if (!weapons_out || max_weapons == 0) {
        return 0;
    }
    for (i = 1; i < 22 && count < max_weapons; i++) {
        if (g_gameSettings.playerSettings[player].weapons[i] == 1) {
            count = pause_loadout_append_icon(weapons_out, count, max_weapons, Results_GetWeaponIconValue(i));
        }
    }
    if (count == 0) {
        struct Model *model = Scene_FindActorDefinition(&g_world, 11, character);
        if (model) {
            for (i = 0; i < 8 && count < max_weapons; i++) {
                s32 id = model->slots[i];
                if (id >= 1219) {
                    id -= 1219;
                    if (id > 0 && (g_gameSettings.controllerMode != 1 ||
                                   Player_HasProfileUnlockFlag((char *)&g_localPlayerProfiles[player * 400], id) == 1)) {
                        count = pause_loadout_append_icon(weapons_out, count, max_weapons,
                                                          Results_GetWeaponIconValue(id));
                    }
                }
            }
        }
    }
    return count;
}
