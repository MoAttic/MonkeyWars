#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "MENU/MENU_CREATESETTINGSPAGE.H"

#if defined(VERSION_DE)
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "MENU/SCROLL.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
struct MenuFadeWidget;
struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 15
extern OptionsCommitContext *g_optionsPage;
#endif
/* Localized label pointers for the two option lists (rev1 g_optionsSecondListPrimaryLabelsUsRev1..B0, g_optionsResolutionFirstChoiceLabels..213C). */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListPrimaryLabels[1];
#else
#line 17
extern u8 *g_optionsSecondListPrimaryLabels[1];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListSecondaryLabels;
#else
#line 18
extern u8 *g_optionsSecondListSecondaryLabels;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListTertiaryLabels;
#else
#line 19
extern u8 *g_optionsSecondListTertiaryLabels;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern struct MenuFadeWidget *SmpFade_CreateFadeWidget(s32, s32);
extern s32 Defs_GetMemorySize(void);
extern MenuListWidget *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(struct MenuListWidget *, u8 *);
extern void SmpButton_SelectListEntry(struct MenuListWidget *, s32);
extern MenuSliderWidget *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(Scroll *, s32);
/* German Options_CreateOptionsPage: the same options-commit page without the first (blood) list, so the
   lists 0x51/0x52 and 0x53/0x54 fill twoPlayerScreenList and resolutionList and the slider is 0x55/0x56. */
s32 Menu_CreateSettingsPage(void) {
    Shared_Game *settings;
    void *secondList;
    void *thirdList;
    void *title;
    void *slider;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, Cache_AllocateMemory(40));
#else
#line 36
    g_optionsPage = Cache_AllocateMemory(40);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->menu = SmpFade_CreateFadeWidget(77, 78);
#else
#line 37
    g_optionsPage->menu = SmpFade_CreateFadeWidget(77, 78);
#endif
    SmpButton_WrapButtonWidget(87);
    SmpButton_WrapButtonWidget(88);
    secondList = SmpButton_CreateListWidget(81, 82);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList = secondList;
#else
#line 41
    g_optionsPage->twoPlayerScreenList = secondList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondList, GUEST_GET(g_settingsPagePrimaryLocalizedLabels[0], u8 *));
#else
#line 42
    SmpButton_AppendListText(secondList, g_settingsPagePrimaryLocalizedLabels[0]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, GUEST_GET(g_settingsPageSecondaryLocalizedLabels, u8 *));
#else
#line 43
    SmpButton_AppendListText(g_optionsPage->twoPlayerScreenList, g_settingsPageSecondaryLocalizedLabels);
#endif
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#else
#line 45
    SmpButton_SelectListEntry(g_optionsPage->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#endif
    thirdList = SmpButton_CreateListWidget(83, 84);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList = thirdList;
#else
#line 47
    g_optionsPage->resolutionList = thirdList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(thirdList, GUEST_GET(g_optionsSecondListPrimaryLabels[0], u8 *));
#else
#line 48
    SmpButton_AppendListText(thirdList, g_optionsSecondListPrimaryLabels[0]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsSecondListSecondaryLabels, u8 *));
#else
#line 50
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsSecondListSecondaryLabels);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsSecondListTertiaryLabels, u8 *));
#else
#line 51
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsSecondListTertiaryLabels);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, settings->resolution);
#else
#line 53
    SmpButton_SelectListEntry(g_optionsPage->resolutionList, settings->resolution);
#endif
    slider = SmpSlider_CreateSliderWidget(85, 86, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->gammaSlider = slider;
#else
#line 55
    g_optionsPage->gammaSlider = slider;
#endif
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(80);
    title = SmpFlicker_CreateFlickerWidget(79, 110);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->state = 3;
#else
#line 59
    g_optionsPage->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->title = title;
#else
#line 60
    g_optionsPage->title = title;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->value = -1;
#else
#line 61
    g_optionsPage->value = -1;
#endif
    return 0;
}
#endif
