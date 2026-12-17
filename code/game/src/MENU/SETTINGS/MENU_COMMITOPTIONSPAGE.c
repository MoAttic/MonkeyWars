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
#ifdef RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->gammaSlider, void *));
#else
#line 64
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(g_gameOptionsScreenState->gammaSlider);
#endif
#line 65
#else
#if !RAGE_NATIVE_SETTINGS
#line 62
#endif
    Shared_Game *options;
    s32 value;

#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->resolutionList, void *));
    options = &g_gameSettings;
    options->resolution = value;
#else
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->bloodModeList, void *));
    options = &g_gameSettings;
    options->bloodMode = value;
    options->resolution = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->resolutionList, void *));
#endif
    options->lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_gameOptionsScreenState, CompactOptionsCommitContext *)->gammaSlider, void *));
#else
#line 66
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(g_gameOptionsScreenState->resolutionList);
    options = &g_gameSettings;
    options->resolution = value;
#else
    value = SmpButton_GetListSelection(g_gameOptionsScreenState->bloodModeList);
    options = &g_gameSettings;
    options->bloodMode = value;
#if !RAGE_NATIVE_SETTINGS
#line 78
#endif
    options->resolution = SmpButton_GetListSelection(g_gameOptionsScreenState->resolutionList);
#endif
#if !RAGE_NATIVE_SETTINGS
#line 81
#endif
    options->lightingGamma = SmpSlider_GetSliderItem(g_gameOptionsScreenState->gammaSlider);
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 82
#endif
}

void Menu_CommitTabOptionsPage(void) {
#ifdef RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->gammaSlider, void *));
#else
#line 87
    g_gameSettings.lightingGamma = SmpSlider_GetSliderItem(g_optionsShortcutScreen->gammaSlider);
#endif
#line 88
#else
#if !RAGE_NATIVE_SETTINGS
#line 85
#endif
    Shared_Game *options;
    s32 value;

#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->resolutionList, void *));
    options = &g_gameSettings;
    options->resolution = value;
#else
    value = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->bloodModeList, void *));
    options = &g_gameSettings;
    options->bloodMode = value;
    options->resolution = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->resolutionList, void *));
#endif
    options->lightingGamma = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, TabOptionsCommitContext *)->gammaSlider, void *));
#else
#line 89
#if defined(VERSION_DE)
    value = SmpButton_GetListSelection(g_optionsShortcutScreen->resolutionList);
    options = &g_gameSettings;
    options->resolution = value;
#else
    value = SmpButton_GetListSelection(g_optionsShortcutScreen->bloodModeList);
    options = &g_gameSettings;
    options->bloodMode = value;
#if !RAGE_NATIVE_SETTINGS
#line 101
#endif
    options->resolution = SmpButton_GetListSelection(g_optionsShortcutScreen->resolutionList);
#endif
#if !RAGE_NATIVE_SETTINGS
#line 104
#endif
    options->lightingGamma = SmpSlider_GetSliderItem(g_optionsShortcutScreen->gammaSlider);
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 105
#endif
}
#if RAGE_NATIVE_SETTINGS

#include "PORT/NATIVE_OPTIONS.H"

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
#endif
