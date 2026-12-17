#include "PORT/STORAGE_VIEW.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "MENU/OPTIONS.H"

/* OPTIONS.CPP */
#if defined(VERSION_US) || defined(VERSION_US_REV1)
#if defined(VERSION_US)
unsigned int func_8042250C_us_rev1_padding_19050C[1] = {
    0x5F574541,
};
#endif
#if defined(VERSION_US_REV1)
unsigned int func_8042250C_us_rev1_padding_19050C[1] = {
    0x24020001,
};
#endif
#endif

#if defined(VERSION_US) || defined(VERSION_US_REV1)
#include "MENU/SCROLL.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
struct MenuFadeWidget;
struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
#include "COMMON/SHARED_GAMESLOT.H"

/* Builds the options-commit state: allocates its 0x28 bytes through Cache_AllocateMemory and keeps the
   record at g_optionsPage, creates the fade widget 0x4D/0x4E and the title object 0x4F/0x6E, then builds
   the three option lists 0x59/0x5A, 0x55/0x56 and 0x51/0x52, appends their localized labels, and
   selects the entry named by the game settings g_gameSettings bytes 0x1B, 0x1F and 0x580 - the third list
   gains the labels at 0x800D74B8 and 0x800D74BC only when Defs_GetMemorySize does not return 0x400000.
   The 0x80-step slider 0x53/0x54 is created and positioned at the settings' position byte, menu nodes
   0x57, 0x58 and 0x50 are released, and the record is finally armed with a selection value of -1 and
   commit state 3, returning zero. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 42
extern GUEST_PTR_FIELD(void *) g_optionsPage;
#define g_optionsPage STORAGE_VIEW(g_optionsPage, OptionsCommitContext *)
#endif
/* Localized label pointers supplied to each option list. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_toggleListClearLabel[1];
#else
#line 44
extern int g_toggleListClearLabel[];
#define g_toggleListClearLabel STORAGE_VIEW(g_toggleListClearLabel, u8 *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsFirstListPrimaryLabel;
#else
#line 45
extern u8 *g_optionsFirstListPrimaryLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsFirstListSecondaryLabel;
#else
#line 46
extern u8 *g_optionsFirstListSecondaryLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionFirstChoiceLabels[1];
#else
#line 47
extern u8 *g_optionsResolutionFirstChoiceLabels[1];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionSecondChoiceLabels;
#else
#line 48
extern u8 *g_optionsResolutionSecondChoiceLabels;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionThirdChoiceLabels;
#else
#line 49
extern u8 *g_optionsResolutionThirdChoiceLabels;
#endif

extern void *Cache_AllocateMemory(s32 size);
extern struct MenuFadeWidget *SmpFade_CreateFadeWidget(s32, s32);

extern s32 Defs_GetMemorySize(void);
extern MenuListWidget *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(struct MenuListWidget *, u8 *);
extern void SmpButton_SelectListEntry(struct MenuListWidget *, s32);
extern MenuSliderWidget *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(Scroll *, s32);

s32 Options_CreateOptionsPage(void) {
    Shared_Game *settings;
    void *firstList;
    void *secondList;
    void *thirdList;
    void *title;
    void *slider;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, Cache_AllocateMemory(40));
#else
#line 69
    g_optionsPage = Cache_AllocateMemory(40);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->menu, SmpFade_CreateFadeWidget(77, 78));
#else
#line 70
    g_optionsPage->menu = SmpFade_CreateFadeWidget(77, 78);
#endif
#line 71
    SmpButton_WrapButtonWidget(87);
    SmpButton_WrapButtonWidget(88);
    firstList = SmpButton_CreateListWidget(89, 90);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, firstList);
#else
#line 74
    g_optionsPage->bloodModeList = firstList;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(firstList, GUEST_GET(g_toggleListClearLabel[0], u8 *));
#else
#line 75
    SmpButton_AppendListText(firstList, g_toggleListClearLabel[0]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, struct MenuListWidget *), GUEST_GET(g_optionsFirstListPrimaryLabel, u8 *));
#else
#line 76
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListPrimaryLabel);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, struct MenuListWidget *), GUEST_GET(g_optionsFirstListSecondaryLabel, u8 *));
#else
#line 77
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListSecondaryLabel);
#endif
#line 78
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, struct MenuListWidget *), settings->bloodMode);
#else
#line 79
    SmpButton_SelectListEntry(g_optionsPage->bloodModeList, settings->bloodMode);
#endif
#line 80
    secondList = SmpButton_CreateListWidget(85, 86);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, secondList);
#else
#line 81
    g_optionsPage->twoPlayerScreenList = secondList;
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondList, GUEST_GET(g_optionsPrimaryLocalizedLabels[0], u8 *));
#else
#line 82
    SmpButton_AppendListText(secondList, g_optionsPrimaryLocalizedLabels[0]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, struct MenuListWidget *), GUEST_GET(g_optionsSecondaryLocalizedLabels, u8 *));
#else
#line 83
    SmpButton_AppendListText(g_optionsPage->twoPlayerScreenList, g_optionsSecondaryLocalizedLabels);
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, struct MenuListWidget *), settings->twoPlayerScreenPreference);
#else
#line 84
    SmpButton_SelectListEntry(g_optionsPage->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#endif
#line 85
    thirdList = SmpButton_CreateListWidget(81, 82);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, thirdList);
#else
#line 86
    g_optionsPage->resolutionList = thirdList;
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(thirdList, GUEST_GET(g_optionsResolutionFirstChoiceLabels[0], u8 *));
#else
#line 87
    SmpButton_AppendListText(thirdList, g_optionsResolutionFirstChoiceLabels[0]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, struct MenuListWidget *), GUEST_GET(g_optionsResolutionSecondChoiceLabels, u8 *));
#else
#line 89
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionSecondChoiceLabels);
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, struct MenuListWidget *), GUEST_GET(g_optionsResolutionThirdChoiceLabels, u8 *));
#else
#line 90
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionThirdChoiceLabels);
#endif
#line 91
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, struct MenuListWidget *), settings->resolution);
#else
#line 92
    SmpButton_SelectListEntry(g_optionsPage->resolutionList, settings->resolution);
#endif
#line 93
    slider = SmpSlider_CreateSliderWidget(83, 84, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->gammaSlider, slider);
#else
#line 94
    g_optionsPage->gammaSlider = slider;
#endif
#line 95
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(80);
    title = SmpFlicker_CreateFlickerWidget(79, 110);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->state = 3;
#else
#line 98
    g_optionsPage->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsPage, OptionsCommitContext *)->title, title);
#else
#line 99
    g_optionsPage->title = title;
#endif
#line 100
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->value = -1;
#else
#line 100
    g_optionsPage->value = -1;
#endif
    return 0;
}

#endif

#if defined(VERSION_US) || defined(VERSION_US_REV1)
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 193
extern GUEST_PTR_FIELD(void *) g_optionsShortcutScreen;
#define g_optionsShortcutScreen STORAGE_VIEW(g_optionsShortcutScreen, Shared_OptionsScreen *)
#endif
extern Shared_MenuReply g_selectionMessageReply;
extern void Widget_SetWidgetFlag08(void *, s32);
extern void Widget_SetWidgetFlag100(void *, s32);
extern void Tsmos_DeactivateControllerState(void);
extern void Frontend_InitMenuImage(Shared_OptionsScreen *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(Shared_OptionsScreen *);
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

s32 Options_OpenOptionsScreen(void *node) {
    Shared_Game *settings;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 121
#endif
    MenuWidget *handle;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 122
#endif
    MenuWidget *marker;
    MenuWidget *header;
    MenuWidget *rumble;
    MenuWidget *pak;
    MenuWidget *prompt;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 127
#endif
    MenuListWidget *firstListHandle;
#if !RAGE_NATIVE_SETTINGS
#line 129
#endif
    MenuListWidget *secondListHandle;
#endif
    void *slider;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 132
#endif
    s32 i;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 133
#endif
    s32 rem;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsShortcutScreen, Cache_AllocateMemory(108));
#else
#line 136
    g_optionsShortcutScreen = Cache_AllocateMemory(108);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->sound = SoundElement_GetMusicPlaybackEnabled();
#else
#line 137
    g_optionsShortcutScreen->sound = SoundElement_GetMusicPlaybackEnabled();
#endif
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    SoundElement_DisableMusicGainOverride();
    SoundElement_StopAudioExceptKey(-1);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->page = 1;
#else
#line 141
    g_optionsShortcutScreen->page = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pages = 4;
#else
#line 142
    g_optionsShortcutScreen->pages = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, Node_FindWidgetByResourceId(node, 897));
#else
#line 143
    g_optionsShortcutScreen->leftTab = Node_FindWidgetByResourceId(node, 897);
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, struct MenuWidget *)->x -= GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, struct MenuWidget *)->width;
#else
#line 144
    g_optionsShortcutScreen->leftTab->x -= g_optionsShortcutScreen->leftTab->width;
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep = GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, struct MenuWidget *)->width / 4;
#else
#line 145
    g_optionsShortcutScreen->leftStep = g_optionsShortcutScreen->leftTab->width / 4;
#endif
#line 146
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, struct MenuWidget *)->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep * 4;
#else
#line 146
    rem = g_optionsShortcutScreen->leftTab->width - g_optionsShortcutScreen->leftStep * 4;
#endif
#line 147
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, struct MenuWidget *)->x += rem;
#else
#line 147
    g_optionsShortcutScreen->leftTab->x += rem;
#endif
#ifdef RAGE_NATIVE_SETTINGS
    {
        MenuWidget *tabIcon = Node_FindWidgetByResourceId(
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, void *),
#else
            g_optionsShortcutScreen->leftTab,
#endif
            899);
        if (tabIcon) {
            Widget_SetWidgetFlag08(tabIcon, 0);
        }
    }
#endif
#line 148
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, Node_FindWidgetByResourceId(node, 904));
#else
#line 148
    g_optionsShortcutScreen->rightTab = Node_FindWidgetByResourceId(node, 904);
#endif
#line 149
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, struct MenuWidget *)->x += GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, struct MenuWidget *)->width;
#else
#line 149
    g_optionsShortcutScreen->rightTab->x += g_optionsShortcutScreen->rightTab->width;
#endif
#line 150
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep = GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, struct MenuWidget *)->width / 4;
#else
#line 150
    g_optionsShortcutScreen->rightStep = g_optionsShortcutScreen->rightTab->width / 4;
#endif
#line 151
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, struct MenuWidget *)->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep * 4;
#else
#line 151
    rem = g_optionsShortcutScreen->rightTab->width - g_optionsShortcutScreen->rightStep * 4;
#endif
#line 152
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab, struct MenuWidget *)->x -= rem;
#else
#line 152
    g_optionsShortcutScreen->rightTab->x -= rem;
#endif
#line 153
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->title, SmpFlicker_CreateFlickerWidget(883, 110));
#else
#line 153
    g_optionsShortcutScreen->title = SmpFlicker_CreateFlickerWidget(883, 110);
#endif
#line 154
    marker = Node_FindWidgetByResourceId(node, 882);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->marker, marker);
#else
#line 155
    g_optionsShortcutScreen->marker = marker;
#endif
#line 156
    Widget_SetWidgetFlag08(marker, 0);
    (Node_FindWidgetByResourceId(node, 902))->alpha = 110;
    header = Node_FindWidgetByResourceId(node, 903);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->header, header);
#else
#line 159
    g_optionsShortcutScreen->header = header;
#endif
#line 160
    header->alpha = 140;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->footer, Node_FindWidgetByResourceId(node, 880));
#else
#line 161
    g_optionsShortcutScreen->footer = Node_FindWidgetByResourceId(node, 880);
#endif
#line 162
    rumble = Node_FindWidgetByResourceId(node, 900);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rumbleIcon, rumble);
#else
#line 163
    g_optionsShortcutScreen->rumbleIcon = rumble;
#endif
#line 164
    Widget_SetWidgetFlag08(rumble, 1);
    (Node_FindWidgetByResourceId(node, 901))->alpha = 110;
    pak = Node_FindWidgetByResourceId(node, 884);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pakIcon, pak);
#else
#line 167
    g_optionsShortcutScreen->pakIcon = pak;
#endif
#line 168
    Widget_SetWidgetFlag08(pak, 0);
    SmpButton_WrapButtonWidget(887);
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_WrapGatewayRows(GAME_PAGE_TAB_OPTIONS);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, 0);
#else
#line 172
    g_optionsShortcutScreen->firstList = 0;
#endif
#line 173
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, 0);
#else
#line 173
    g_optionsShortcutScreen->secondList = 0;
#endif
#line 174
    settings = &g_gameSettings;
#else
#if !RAGE_NATIVE_SETTINGS
#line 173
#endif
    SmpButton_WrapButtonWidget(892);
#if !RAGE_NATIVE_SETTINGS
#line 175
#endif
    firstListHandle = SmpButton_CreateListWidget(885, 886);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, firstListHandle);
    SmpButton_AppendListText(firstListHandle, GUEST_GET(g_toggleListClearLabel[0], u8 *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, void *), GUEST_GET(g_optionsFirstListPrimaryLabel, u8 *));
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, void *), GUEST_GET(g_optionsFirstListSecondaryLabel, u8 *));
    settings = &g_gameSettings;
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, void *), settings->bloodMode);
#else
#line 177
    g_optionsShortcutScreen->firstList = firstListHandle;
    SmpButton_AppendListText(firstListHandle, g_toggleListClearLabel[0]);
    SmpButton_AppendListText(g_optionsShortcutScreen->firstList, g_optionsFirstListPrimaryLabel);
    SmpButton_AppendListText(g_optionsShortcutScreen->firstList, g_optionsFirstListSecondaryLabel);
    settings = &g_gameSettings;
    SmpButton_SelectListEntry(g_optionsShortcutScreen->firstList, settings->bloodMode);
#endif
#if !RAGE_NATIVE_SETTINGS
#line 183
#endif
    secondListHandle = SmpButton_CreateListWidget(888, 889);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, secondListHandle);
    SmpButton_AppendListText(secondListHandle, GUEST_GET(g_optionsResolutionFirstChoiceLabels[0], u8 *));
    if (Defs_GetMemorySize() != 0x400000) {
        SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, void *), GUEST_GET(g_optionsResolutionSecondChoiceLabels, u8 *));
        SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, void *), GUEST_GET(g_optionsResolutionThirdChoiceLabels, u8 *));
    }
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, void *), settings->slots[7].secondListMode);
#else
#line 185
    g_optionsShortcutScreen->secondList = secondListHandle;
    SmpButton_AppendListText(secondListHandle, g_optionsResolutionFirstChoiceLabels[0]);
    if (Defs_GetMemorySize() != 0x400000) {
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsResolutionSecondChoiceLabels);
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsResolutionThirdChoiceLabels);
    }
    SmpButton_SelectListEntry(g_optionsShortcutScreen->secondList, settings->slots[7].secondListMode);
#endif
#line 192
#endif
    slider = SmpSlider_CreateSliderWidget(890, 891, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->slider, slider);
#else
#line 194
    g_optionsShortcutScreen->slider = slider;
#endif
#line 195

    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    switch (settings->controllerMode) {
    case 0:
        if (ScenarioSetup_IsCupSelected() == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 894), 1);
        }
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 201
#endif
        handle = Node_FindWidgetByResourceId(node, 896);
        Widget_SetWidgetFlag100(handle, 1);
        for (i = 0; i < 8; i++) {
            if (settings->slots[i].enabled == 1 && settings->slots[i].controller == 1) {
                Widget_SetWidgetFlag100(handle, 0);
                break;
            }
        }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 209
#endif
        break;
    case 1:
    case 2:
    case 3:
    case 4:
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 214
#endif
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 896), 1);
#endif
#if !RAGE_NATIVE_SETTINGS
#line 215
#endif
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 894), 1);
        break;
    }
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 218
#endif
    SmpButton_WrapButtonWidget(896);
#endif
#if !RAGE_NATIVE_SETTINGS
#line 219
#endif
    SmpButton_WrapButtonWidget(893);
    SmpButton_WrapButtonWidget(894);
    SmpButton_WrapButtonWidget(895);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->state = 0;
#else
#line 223
    g_optionsShortcutScreen->state = 0;
#endif
    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *), 103, 0, 0, 0);
#else
#line 225
    Frontend_InitMenuImage(g_optionsShortcutScreen, 103, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *));
#else
#line 226
    Frontend_StartMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->cursor = 0;
#else
#line 227
    g_optionsShortcutScreen->cursor = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->selection = -1;
#else
#line 228
    g_optionsShortcutScreen->selection = -1;
#endif
    Widget_SetWidgetFlag08(node, 0);
    g_gameSession.clockPaused = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    Menu_ConfigureOptionsCamera();
    prompt = Node_FindWidgetByResourceId(node, 881);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->prompt, prompt);
#else
#line 235
    g_optionsShortcutScreen->prompt = prompt;
#endif
#line 236
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_ResetTabSubmenuTransition();
    Widget_SetWidgetFlag08(prompt, 0);
#else
    Widget_SetWidgetFlag08(prompt, 1);
#endif
    return 0;
}

#endif

/* 80408AC4_24.CPP */
#if defined(VERSION_DE)
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "MENU/SCROLL.H"
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 531
extern Shared_OptionsScreen *g_optionsShortcutScreen;
#endif
extern Shared_MenuReply g_selectionMessageReply;
/* Localized label pointers for the memory-mode list (rev1 g_optionsResolutionFirstChoiceLabels..g_optionsResolutionThirdChoiceLabels). */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListPrimaryLabels[1];
#else
#line 534
extern u8 *g_optionsSecondListPrimaryLabels[1];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListSecondaryLabels;
#else
#line 535
extern u8 *g_optionsSecondListSecondaryLabels;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsSecondListTertiaryLabels;
#else
#line 536
extern u8 *g_optionsSecondListTertiaryLabels;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void Widget_SetWidgetFlag08(void *, s32);
extern void Widget_SetWidgetFlag100(void *, s32);
extern s32 Defs_GetMemorySize(void);
extern MenuListWidget *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(struct MenuListWidget *, u8 *);
extern void SmpButton_SelectListEntry(struct MenuListWidget *, s32);
extern MenuSliderWidget *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(Scroll *, s32);
extern s32 ScenarioSetup_IsCupSelected(void);
extern void Tsmos_DeactivateControllerState(void);
extern void Frontend_InitMenuImage(Shared_OptionsScreen *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(Shared_OptionsScreen *);
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif
/* German Options_OpenOptionsScreen: the same options screen without the first (blood) list; the
   widget resource ids are 6..0x14 lower and settings is first taken after the memory-mode labels. */
s32 Menu_OpenGameOptionsScreen(void *node) {
    Shared_Game *settings;
    MenuWidget *handle;
    MenuWidget *marker;
    MenuWidget *header;
    MenuWidget *rumble;
    MenuWidget *pak;
    MenuWidget *prompt;
    MenuListWidget *secondListHandle;
    void *slider;
    s32 i;
    s32 rem;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsShortcutScreen, Cache_AllocateMemory(108));
#else
#line 565
    g_optionsShortcutScreen = Cache_AllocateMemory(108);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->sound = SoundElement_GetMusicPlaybackEnabled();
#else
#line 566
    g_optionsShortcutScreen->sound = SoundElement_GetMusicPlaybackEnabled();
#endif
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    SoundElement_DisableMusicGainOverride();
    SoundElement_StopAudioExceptKey(-1);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->page = 1;
#else
#line 570
    g_optionsShortcutScreen->page = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pages = 4;
#else
#line 571
    g_optionsShortcutScreen->pages = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab = Node_FindWidgetByResourceId(node, 891);
#else
#line 572
    g_optionsShortcutScreen->leftTab = Node_FindWidgetByResourceId(node, 891);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->x -= GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width;
#else
#line 573
    g_optionsShortcutScreen->leftTab->x -= g_optionsShortcutScreen->leftTab->width;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width / 4;
#else
#line 574
    g_optionsShortcutScreen->leftStep = g_optionsShortcutScreen->leftTab->width / 4;
#endif
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep * 4;
#else
#line 575
    rem = g_optionsShortcutScreen->leftTab->width - g_optionsShortcutScreen->leftStep * 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->x += rem;
#else
#line 576
    g_optionsShortcutScreen->leftTab->x += rem;
#endif
#ifdef RAGE_NATIVE_SETTINGS
    {
        MenuWidget *tabIcon = Node_FindWidgetByResourceId(
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab, void *),
#else
            g_optionsShortcutScreen->leftTab,
#endif
            893);
        if (tabIcon) {
            Widget_SetWidgetFlag08(tabIcon, 0);
        }
    }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab = Node_FindWidgetByResourceId(node, 898);
#else
#line 577
    g_optionsShortcutScreen->rightTab = Node_FindWidgetByResourceId(node, 898);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->x += GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width;
#else
#line 578
    g_optionsShortcutScreen->rightTab->x += g_optionsShortcutScreen->rightTab->width;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width / 4;
#else
#line 579
    g_optionsShortcutScreen->rightStep = g_optionsShortcutScreen->rightTab->width / 4;
#endif
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep * 4;
#else
#line 580
    rem = g_optionsShortcutScreen->rightTab->width - g_optionsShortcutScreen->rightStep * 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->x -= rem;
#else
#line 581
    g_optionsShortcutScreen->rightTab->x -= rem;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->title = SmpFlicker_CreateFlickerWidget(879, 110);
#else
#line 582
    g_optionsShortcutScreen->title = SmpFlicker_CreateFlickerWidget(879, 110);
#endif
    marker = Node_FindWidgetByResourceId(node, 878);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->marker = marker;
#else
#line 584
    g_optionsShortcutScreen->marker = marker;
#endif
    Widget_SetWidgetFlag08(marker, 0);
    (Node_FindWidgetByResourceId(node, 896))->alpha = 110;
    header = Node_FindWidgetByResourceId(node, 897);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->header = header;
#else
#line 588
    g_optionsShortcutScreen->header = header;
#endif
    header->alpha = 140;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->footer = Node_FindWidgetByResourceId(node, 876);
#else
#line 590
    g_optionsShortcutScreen->footer = Node_FindWidgetByResourceId(node, 876);
#endif
    rumble = Node_FindWidgetByResourceId(node, 894);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rumbleIcon = rumble;
#else
#line 592
    g_optionsShortcutScreen->rumbleIcon = rumble;
#endif
    Widget_SetWidgetFlag08(rumble, 1);
    (Node_FindWidgetByResourceId(node, 895))->alpha = 110;
    pak = Node_FindWidgetByResourceId(node, 880);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pakIcon = pak;
#else
#line 596
    g_optionsShortcutScreen->pakIcon = pak;
#endif
    Widget_SetWidgetFlag08(pak, 0);
    SmpButton_WrapButtonWidget(889);
    SmpButton_WrapButtonWidget(890);
    secondListHandle = SmpButton_CreateListWidget(887, 888);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList = secondListHandle;
#else
#line 601
    g_optionsShortcutScreen->secondList = secondListHandle;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondListHandle, GUEST_GET(g_optionsSecondListPrimaryLabels[0], u8 *));
#else
#line 602
    SmpButton_AppendListText(secondListHandle, g_optionsSecondListPrimaryLabels[0]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, GUEST_GET(g_optionsSecondListSecondaryLabels, u8 *));
#else
#line 604
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsSecondListSecondaryLabels);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, GUEST_GET(g_optionsSecondListTertiaryLabels, u8 *));
#else
#line 605
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsSecondListTertiaryLabels);
#endif
    }
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, settings->slots[7].secondListMode);
#else
#line 608
    SmpButton_SelectListEntry(g_optionsShortcutScreen->secondList, settings->slots[7].secondListMode);
#endif
    slider = SmpSlider_CreateSliderWidget(881, 882, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->slider = slider;
#else
#line 610
    g_optionsShortcutScreen->slider = slider;
#endif

    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    switch (settings->controllerMode) {
    case 0:
        if (ScenarioSetup_IsCupSelected() == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 884), 1);
        }
        handle = Node_FindWidgetByResourceId(node, 886);
        Widget_SetWidgetFlag100(handle, 1);
        for (i = 0; i < 8; i++) {
            if (settings->slots[i].enabled == 1 && settings->slots[i].controller == 1) {
                Widget_SetWidgetFlag100(handle, 0);
                break;
            }
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 886), 1);
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 884), 1);
        break;
    }
    SmpButton_WrapButtonWidget(886);
    SmpButton_WrapButtonWidget(883);
    SmpButton_WrapButtonWidget(884);
    SmpButton_WrapButtonWidget(885);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->state = 0;
#else
#line 639
    g_optionsShortcutScreen->state = 0;
#endif
    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *), 103, 0, 0, 0);
#else
#line 641
    Frontend_InitMenuImage(g_optionsShortcutScreen, 103, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *));
#else
#line 642
    Frontend_StartMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->cursor = 0;
#else
#line 643
    g_optionsShortcutScreen->cursor = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->selection = -1;
#else
#line 644
    g_optionsShortcutScreen->selection = -1;
#endif
    Widget_SetWidgetFlag08(node, 0);
    g_gameSession.clockPaused = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    Menu_ConfigureOptionsCamera();
    prompt = Node_FindWidgetByResourceId(node, 877);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->prompt = prompt;
#else
#line 651
    g_optionsShortcutScreen->prompt = prompt;
#endif
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_ResetTabSubmenuTransition();
    Widget_SetWidgetFlag08(prompt, 0);
#else
    Widget_SetWidgetFlag08(prompt, 1);
#endif
    return 0;
}
#endif
