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

extern void *g_optionsPage;
/* Localized label pointers supplied to each option list. */
extern void *g_toggleListClearLabel[1];
extern void *g_optionsFirstListPrimaryLabel;
extern void *g_optionsFirstListSecondaryLabel;
extern void *g_optionsResolutionFirstChoiceLabels[1];
extern void *g_optionsResolutionSecondChoiceLabels;
extern void *g_optionsResolutionThirdChoiceLabels;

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

    ((g_optionsPage) = (Cache_AllocateMemory(40)));
    ((((OptionsCommitContext *)(g_optionsPage))->menu) = (SmpFade_CreateFadeWidget(77, 78)));
#line 71
    SmpButton_WrapButtonWidget(87);
    SmpButton_WrapButtonWidget(88);
    firstList = SmpButton_CreateListWidget(89, 90);
    ((((OptionsCommitContext *)(g_optionsPage))->bloodModeList) = (firstList));
#line 75
    SmpButton_AppendListText(firstList, ((u8 *)(g_toggleListClearLabel[0])));
    SmpButton_AppendListText(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->bloodModeList)), ((u8 *)(g_optionsFirstListPrimaryLabel)));
#line 77
    SmpButton_AppendListText(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->bloodModeList)), ((u8 *)(g_optionsFirstListSecondaryLabel)));
#line 78
    settings = &g_gameSettings;
    SmpButton_SelectListEntry(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->bloodModeList)), settings->bloodMode);
#line 80
    secondList = SmpButton_CreateListWidget(85, 86);
    ((((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList) = (secondList));
#line 82
    SmpButton_AppendListText(secondList, ((u8 *)(g_optionsPrimaryLocalizedLabels[0])));
    SmpButton_AppendListText(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList)), ((u8 *)(g_optionsSecondaryLocalizedLabels)));
#line 84
    SmpButton_SelectListEntry(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList)), settings->twoPlayerScreenPreference);
#line 85
    thirdList = SmpButton_CreateListWidget(81, 82);
    ((((OptionsCommitContext *)(g_optionsPage))->resolutionList) = (thirdList));
#line 87
    SmpButton_AppendListText(thirdList, ((u8 *)(g_optionsResolutionFirstChoiceLabels[0])));
    if (Defs_GetMemorySize() != 0x400000) {
        SmpButton_AppendListText(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->resolutionList)), ((u8 *)(g_optionsResolutionSecondChoiceLabels)));
#line 90
        SmpButton_AppendListText(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->resolutionList)), ((u8 *)(g_optionsResolutionThirdChoiceLabels)));
#line 91
    }
    SmpButton_SelectListEntry(((struct MenuListWidget *)(((OptionsCommitContext *)(g_optionsPage))->resolutionList)), settings->resolution);
#line 93
    slider = SmpSlider_CreateSliderWidget(83, 84, 128);
    ((((OptionsCommitContext *)(g_optionsPage))->gammaSlider) = (slider));
#line 95
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(80);
    title = SmpFlicker_CreateFlickerWidget(79, 110);
    ((OptionsCommitContext *)(g_optionsPage))->state = 3;
    ((((OptionsCommitContext *)(g_optionsPage))->title) = (title));
#line 100
    ((OptionsCommitContext *)(g_optionsPage))->value = -1;
    return 0;
}

#endif

#if defined(VERSION_US) || defined(VERSION_US_REV1)
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
extern void *g_optionsShortcutScreen;
extern Shared_MenuReply g_selectionMessageReply;
extern void Widget_SetWidgetFlag08(void *, s32);
extern void Widget_SetWidgetFlag100(void *, s32);
extern void Tsmos_DeactivateControllerState(void);
extern void Frontend_InitMenuImage(Shared_OptionsScreen *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(Shared_OptionsScreen *);
#include "PORT/UI_OPTIONS.H"

s32 Options_OpenOptionsScreen(void *node) {
    Shared_Game *settings;
    MenuWidget *marker;
    MenuWidget *header;
    MenuWidget *rumble;
    MenuWidget *pak;
    MenuWidget *prompt;
    void *slider;
    s32 rem;

    ((g_optionsShortcutScreen) = (Cache_AllocateMemory(108)));
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->sound = SoundElement_GetMusicPlaybackEnabled();
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    SoundElement_DisableMusicGainOverride();
    SoundElement_StopAudioExceptKey(-1);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page = 1;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages = 4;
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab) = (Node_FindWidgetByResourceId(node, 897)));
#line 144
    ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab))->x -= ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab))->width;
#line 145
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep = ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab))->width / 4;
#line 146
    rem = ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab))->width - ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep * 4;
#line 147
    ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab))->x += rem;
    {
        MenuWidget *tabIcon = Node_FindWidgetByResourceId(
            ((void *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab)),
            899);
        if (tabIcon) {
            Widget_SetWidgetFlag08(tabIcon, 0);
        }
    }
#line 148
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab) = (Node_FindWidgetByResourceId(node, 904)));
#line 149
    ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab))->x += ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab))->width;
#line 150
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep = ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab))->width / 4;
#line 151
    rem = ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab))->width - ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep * 4;
#line 152
    ((struct MenuWidget *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab))->x -= rem;
#line 153
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->title) = (SmpFlicker_CreateFlickerWidget(883, 110)));
#line 154
    marker = Node_FindWidgetByResourceId(node, 882);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker) = (marker));
#line 156
    Widget_SetWidgetFlag08(marker, 0);
    /* The upper left bay's backing is clear: the live character model is drawn into it before the widgets. */
    (Node_FindWidgetByResourceId(node, 902))->alpha = 0;
    header = Node_FindWidgetByResourceId(node, 903);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->header) = (header));
#line 160
    header->alpha = 140;
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->footer) = (Node_FindWidgetByResourceId(node, 880)));
#line 162
    rumble = Node_FindWidgetByResourceId(node, 900);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rumbleIcon) = (rumble));
#line 164
    Widget_SetWidgetFlag08(rumble, 1);
    (Node_FindWidgetByResourceId(node, 901))->alpha = 110;
    pak = Node_FindWidgetByResourceId(node, 884);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon) = (pak));
#line 168
    Widget_SetWidgetFlag08(pak, 0);
    SmpButton_WrapButtonWidget(887);
    UI_Options_WrapGatewayRows(GAME_PAGE_TAB_OPTIONS);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->firstList) = (void *)(0));
#line 173
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->secondList) = (void *)(0));
#line 174
    settings = &g_gameSettings;
    slider = SmpSlider_CreateSliderWidget(890, 891, 128);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->slider) = (slider));
#line 195

    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    switch (settings->controllerMode) {
    case 0:
        if (ScenarioSetup_IsCupSelected() == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 894), 1);
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, 894), 1);
        break;
    }
    SmpButton_WrapButtonWidget(893);
    SmpButton_WrapButtonWidget(894);
    SmpButton_WrapButtonWidget(895);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->state = 0;
    Tsmos_DeactivateControllerState();
    Frontend_InitMenuImage(((Shared_OptionsScreen *)(g_optionsShortcutScreen)), 103, 0, 0, 0);
    Frontend_StartMenuImageTransition(((Shared_OptionsScreen *)(g_optionsShortcutScreen)));
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->cursor = 0;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->selection = -1;
    Widget_SetWidgetFlag08(node, 0);
    g_gameSession.clockPaused = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    Menu_ConfigureOptionsCamera();
    prompt = Node_FindWidgetByResourceId(node, 881);
    ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt) = (prompt));
#line 236
    UI_Options_ResetTabSubmenuTransition();
    Widget_SetWidgetFlag08(prompt, 0);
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
extern void *g_optionsShortcutScreen;
extern Shared_MenuReply g_selectionMessageReply;
/* Localized label pointers for the memory-mode list (rev1 g_optionsResolutionFirstChoiceLabels..g_optionsResolutionThirdChoiceLabels). */
extern void *g_optionsSecondListPrimaryLabels[1];
extern void *g_optionsSecondListSecondaryLabels;
extern void *g_optionsSecondListTertiaryLabels;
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
#include "PORT/UI_OPTIONS.H"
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

    ((g_optionsShortcutScreen) = (Cache_AllocateMemory(108)));
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->sound = SoundElement_GetMusicPlaybackEnabled();
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    SoundElement_DisableMusicGainOverride();
    SoundElement_StopAudioExceptKey(-1);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page = 1;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages = 4;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab = Node_FindWidgetByResourceId(node, 891);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab->x -= ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab->width;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep = ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab->width / 4;
    rem = ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab->width - ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep * 4;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab->x += rem;
    {
        MenuWidget *tabIcon = Node_FindWidgetByResourceId(
            ((void *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab)),
            893);
        if (tabIcon) {
            Widget_SetWidgetFlag08(tabIcon, 0);
        }
    }
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab = Node_FindWidgetByResourceId(node, 898);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab->x += ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab->width;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep = ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab->width / 4;
    rem = ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab->width - ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep * 4;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab->x -= rem;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->title = SmpFlicker_CreateFlickerWidget(879, 110);
    marker = Node_FindWidgetByResourceId(node, 878);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker = marker;
    Widget_SetWidgetFlag08(marker, 0);
    (Node_FindWidgetByResourceId(node, 896))->alpha = 110;
    header = Node_FindWidgetByResourceId(node, 897);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->header = header;
    header->alpha = 140;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->footer = Node_FindWidgetByResourceId(node, 876);
    rumble = Node_FindWidgetByResourceId(node, 894);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rumbleIcon = rumble;
    Widget_SetWidgetFlag08(rumble, 1);
    (Node_FindWidgetByResourceId(node, 895))->alpha = 110;
    pak = Node_FindWidgetByResourceId(node, 880);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon = pak;
    Widget_SetWidgetFlag08(pak, 0);
    SmpButton_WrapButtonWidget(889);
    SmpButton_WrapButtonWidget(890);
    secondListHandle = SmpButton_CreateListWidget(887, 888);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->secondList = secondListHandle;
    SmpButton_AppendListText(secondListHandle, ((u8 *)(g_optionsSecondListPrimaryLabels[0])));
    if (Defs_GetMemorySize() != 0x400000) {
        SmpButton_AppendListText(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->secondList, ((u8 *)(g_optionsSecondListSecondaryLabels)));
        SmpButton_AppendListText(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->secondList, ((u8 *)(g_optionsSecondListTertiaryLabels)));
    }
    settings = &g_gameSettings;
    SmpButton_SelectListEntry(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->secondList, settings->slots[7].secondListMode);
    slider = SmpSlider_CreateSliderWidget(881, 882, 128);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->slider = slider;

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
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->state = 0;
    Tsmos_DeactivateControllerState();
    Frontend_InitMenuImage(((Shared_OptionsScreen *)(g_optionsShortcutScreen)), 103, 0, 0, 0);
    Frontend_StartMenuImageTransition(((Shared_OptionsScreen *)(g_optionsShortcutScreen)));
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->cursor = 0;
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->selection = -1;
    Widget_SetWidgetFlag08(node, 0);
    g_gameSession.clockPaused = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    Menu_ConfigureOptionsCamera();
    prompt = Node_FindWidgetByResourceId(node, 877);
    ((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt = prompt;
    UI_Options_ResetTabSubmenuTransition();
    Widget_SetWidgetFlag08(prompt, 0);
    return 0;
}
#endif
