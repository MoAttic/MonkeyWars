#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "MENU/LOCALIZED_GAME_OPTION_CHOICES.H"

/* 80408AC4_21.CPP */
#if defined(VERSION_DE)
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern ResidentEventHandlerEntry g_joinOptionsEventHandlers[];

s32 Menu_DispatchGermanJoinOptionsEvent(MenuWidget *pThis, s32 event, s32 eventData, s32 eventValue, s32 eventContext) {
    s32 i;
    for (i = 0; g_joinOptionsEventHandlers[i].handler != 0; i++) {
        if (g_joinOptionsEventHandlers[i].event == event &&
            (g_joinOptionsEventHandlers[i].actorKind == pThis->resource || g_joinOptionsEventHandlers[i].actorKind == 30000)) {
            return g_joinOptionsEventHandlers[i].handler(pThis, event, eventData, eventValue, eventContext);
        }
    }
    return 0;
}
#endif

#if defined(VERSION_DE)
unsigned char g_MenuOpenlocalizedgameoptionsTrailingBytes[8] = { 0x00, 0x00, 0x20, 0x21, 0x8F, 0xAA, 0x00, 0x40 };
#endif

/* 80408CB0_28.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "MENU/SCROLL.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
struct MenuFadeWidget;
struct MenuResourceWidget;
/* Per-language label pointer tables, indexed by the settings language byte (0x581). */
extern u8 *g_optionsFirstChoiceLabels[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionFirstChoiceLabels[];
#else
#line 41
extern u8 *g_optionsResolutionFirstChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionSecondChoiceLabels[];
#else
#line 42
extern u8 *g_optionsResolutionSecondChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionThirdChoiceLabels[];
#else
#line 43
extern u8 *g_optionsResolutionThirdChoiceLabels[];
#endif
extern void *Cache_AllocateMemory(s32 size);
extern s32 Defs_GetMemorySize(void);
extern struct MenuFadeWidget *SmpFade_CreateFadeWidget(s32, s32);
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);
extern MenuListWidget *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(struct MenuListWidget *, u8 *);
extern void SmpButton_SelectListEntry(struct MenuListWidget *, s32);
extern MenuSliderWidget *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(Scroll *, s32);
extern void Tsmos_DeactivateControllerState(void);
#endif

#if defined(VERSION_EU)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 57
extern OptionsCommitContext *g_optionsPage;
#endif
/* PAL Options_CreateOptionsPage: the three option lists take their labels from the per-language tables
   indexed by settings->language. */
s32 Menu_CreateEuropeanSettingsPage(void) {
    Shared_Game *settings;
    void *firstList;
    void *secondList;
    void *thirdList;
    void *title;
    void *slider;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, Cache_AllocateMemory(40));
#else
#line 67
    g_optionsPage = Cache_AllocateMemory(40);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->menu = SmpFade_CreateFadeWidget(77, 78);
#else
#line 68
    g_optionsPage->menu = SmpFade_CreateFadeWidget(77, 78);
#endif
    SmpButton_WrapButtonWidget(87);
    SmpButton_WrapButtonWidget(88);
    firstList = SmpButton_CreateListWidget(89, 90);
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList = firstList;
#else
#line 73
    g_optionsPage->bloodModeList = firstList;
#endif
    SmpButton_AppendListText(firstList, g_optionsFirstChoiceLabels[settings->language]);
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#else
#line 75
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, g_optionsFirstListChoiceOneLabels[settings->language]);
#else
#line 76
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, settings->bloodMode);
#else
#line 77
    SmpButton_SelectListEntry(g_optionsPage->bloodModeList, settings->bloodMode);
#endif
    secondList = SmpButton_CreateListWidget(85, 86);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList = secondList;
#else
#line 79
    g_optionsPage->twoPlayerScreenList = secondList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondList, GUEST_GET(g_optionsSecondListChoiceZeroLabels[settings->language], u8 *));
#else
#line 80
    SmpButton_AppendListText(secondList, g_optionsSecondListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, GUEST_GET(g_optionsSecondListChoiceOneLabels[settings->language], u8 *));
#else
#line 81
    SmpButton_AppendListText(g_optionsPage->twoPlayerScreenList, g_optionsSecondListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#else
#line 82
    SmpButton_SelectListEntry(g_optionsPage->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#endif
    thirdList = SmpButton_CreateListWidget(81, 82);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList = thirdList;
#else
#line 84
    g_optionsPage->resolutionList = thirdList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(thirdList, GUEST_GET(g_optionsResolutionFirstChoiceLabels[settings->language], u8 *));
#else
#line 85
    SmpButton_AppendListText(thirdList, g_optionsResolutionFirstChoiceLabels[settings->language]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsResolutionSecondChoiceLabels[settings->language], u8 *));
#else
#line 87
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionSecondChoiceLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsResolutionThirdChoiceLabels[settings->language], u8 *));
#else
#line 88
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionThirdChoiceLabels[settings->language]);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, settings->resolution);
#else
#line 90
    SmpButton_SelectListEntry(g_optionsPage->resolutionList, settings->resolution);
#endif
    slider = SmpSlider_CreateSliderWidget(83, 84, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->gammaSlider = slider;
#else
#line 92
    g_optionsPage->gammaSlider = slider;
#endif
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(80);
    title = SmpFlicker_CreateFlickerWidget(79, 110);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->state = 3;
#else
#line 96
    g_optionsPage->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->title = title;
#else
#line 97
    g_optionsPage->title = title;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->value = -1;
#else
#line 98
    g_optionsPage->value = -1;
#endif
    return 0;
}
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
#define MENU_RESOURCE_ID(id) ((id) + 4)
#else
#define MENU_RESOURCE_ID(id) (id)
#endif
/* Game-options screen state (0x10 bytes, rev1 SliderScreen in FRONTEND/80423280_30.CPP). */
#if __SIZEOF_POINTER__ > 4
typedef struct GameOptionsScreen {
    N64cGuestPtr slider;
    N64cGuestPtr firstList;
    N64cGuestPtr secondList;
    s32 state;
} GameOptionsScreen;
#else
#line 110
typedef struct GameOptionsScreen {
    void *slider;
    void *firstList;
    void *secondList;
    s32 state;
} GameOptionsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameOptionsScreenState;
#else
#line 116
extern GameOptionsScreen *g_gameOptionsScreenState;
#endif
/* PAL Frontend_CreateGameOptionsScreen: the list labels come from the per-language tables. */
s32 Menu_CreateSessionSettingsControls(void) {
    Shared_Game *settings;
    void *firstList;
    void *secondList;
    void *slider;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_gameOptionsScreenState, Cache_AllocateMemory(16));
#else
#line 124
    g_gameOptionsScreenState = Cache_AllocateMemory(16);
#endif
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(445));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(450));
    firstList = SmpButton_CreateListWidget(MENU_RESOURCE_ID(443), MENU_RESOURCE_ID(444));
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->firstList = firstList;
#else
#line 129
    g_gameOptionsScreenState->firstList = firstList;
#endif
    SmpButton_AppendListText(firstList, g_optionsFirstChoiceLabels[settings->language]);
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->firstList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#else
#line 131
    SmpButton_AppendListText(g_gameOptionsScreenState->firstList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->firstList, g_optionsFirstListChoiceOneLabels[settings->language]);
#else
#line 132
    SmpButton_AppendListText(g_gameOptionsScreenState->firstList, g_optionsFirstListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->firstList, settings->bloodMode);
#else
#line 133
    SmpButton_SelectListEntry(g_gameOptionsScreenState->firstList, settings->bloodMode);
#endif
    secondList = SmpButton_CreateListWidget(MENU_RESOURCE_ID(446), MENU_RESOURCE_ID(447));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->secondList = secondList;
#else
#line 135
    g_gameOptionsScreenState->secondList = secondList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondList, GUEST_GET(g_optionsResolutionFirstChoiceLabels[settings->language], u8 *));
#else
#line 136
    SmpButton_AppendListText(secondList, g_optionsResolutionFirstChoiceLabels[settings->language]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->secondList, GUEST_GET(g_optionsResolutionSecondChoiceLabels[settings->language], u8 *));
#else
#line 138
        SmpButton_AppendListText(g_gameOptionsScreenState->secondList, g_optionsResolutionSecondChoiceLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->secondList, GUEST_GET(g_optionsResolutionThirdChoiceLabels[settings->language], u8 *));
#else
#line 139
        SmpButton_AppendListText(g_gameOptionsScreenState->secondList, g_optionsResolutionThirdChoiceLabels[settings->language]);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->secondList, settings->resolution);
#else
#line 141
    SmpButton_SelectListEntry(g_gameOptionsScreenState->secondList, settings->resolution);
#endif
    slider = SmpSlider_CreateSliderWidget(MENU_RESOURCE_ID(448), MENU_RESOURCE_ID(449), 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->slider = slider;
#else
#line 143
    g_gameOptionsScreenState->slider = slider;
#endif
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(451));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(452));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, GameOptionsScreen *)->state = 0;
#else
#line 147
    g_gameOptionsScreenState->state = 0;
#endif
    Tsmos_DeactivateControllerState();
    return 0;
}
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 155
extern Shared_OptionsScreen *g_optionsShortcutScreen;
#endif
extern Shared_MenuReply g_selectionMessageReply;
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag08(void *, s32);
extern void Widget_SetWidgetFlag100(void *, s32);
extern void Frontend_InitMenuImage(Shared_OptionsScreen *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(Shared_OptionsScreen *);
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif
/* PAL Options_OpenOptionsScreen: the list labels come from the per-language tables. */
s32 Menu_OpenLocalizedGameOptions(void *node) {
    Shared_Game *settings;
    MenuWidget *handle;
    MenuWidget *marker;
    MenuWidget *header;
    MenuWidget *rumble;
    MenuWidget *pak;
    MenuWidget *prompt;
    MenuListWidget *firstListHandle;
    MenuListWidget *secondListHandle;
    void *slider;
    s32 i;
    s32 rem;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsShortcutScreen, Cache_AllocateMemory(108));
#else
#line 177
    g_optionsShortcutScreen = Cache_AllocateMemory(108);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->sound = SoundElement_GetMusicPlaybackEnabled();
#else
#line 178
    g_optionsShortcutScreen->sound = SoundElement_GetMusicPlaybackEnabled();
#endif
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
    SoundElement_DisableMusicGainOverride();
    SoundElement_StopAudioExceptKey(-1);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->page = 1;
#else
#line 182
    g_optionsShortcutScreen->page = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pages = 4;
#else
#line 183
    g_optionsShortcutScreen->pages = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(897));
#else
#line 184
    g_optionsShortcutScreen->leftTab = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(897));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->x -= GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width;
#else
#line 185
    g_optionsShortcutScreen->leftTab->x -= g_optionsShortcutScreen->leftTab->width;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width / 4;
#else
#line 186
    g_optionsShortcutScreen->leftStep = g_optionsShortcutScreen->leftTab->width / 4;
#endif
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftStep * 4;
#else
#line 187
    rem = g_optionsShortcutScreen->leftTab->width - g_optionsShortcutScreen->leftStep * 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->leftTab->x += rem;
#else
#line 188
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
            MENU_RESOURCE_ID(899));
        if (tabIcon) {
            Widget_SetWidgetFlag08(tabIcon, 0);
        }
    }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(904));
#else
#line 189
    g_optionsShortcutScreen->rightTab = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(904));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->x += GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width;
#else
#line 190
    g_optionsShortcutScreen->rightTab->x += g_optionsShortcutScreen->rightTab->width;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width / 4;
#else
#line 191
    g_optionsShortcutScreen->rightStep = g_optionsShortcutScreen->rightTab->width / 4;
#endif
#if __SIZEOF_POINTER__ > 4
    rem = GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->width - GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightStep * 4;
#else
#line 192
    rem = g_optionsShortcutScreen->rightTab->width - g_optionsShortcutScreen->rightStep * 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rightTab->x -= rem;
#else
#line 193
    g_optionsShortcutScreen->rightTab->x -= rem;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->title = SmpFlicker_CreateFlickerWidget(MENU_RESOURCE_ID(883), 110);
#else
#line 194
    g_optionsShortcutScreen->title = SmpFlicker_CreateFlickerWidget(MENU_RESOURCE_ID(883), 110);
#endif
    marker = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(882));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->marker = marker;
#else
#line 196
    g_optionsShortcutScreen->marker = marker;
#endif
    Widget_SetWidgetFlag08(marker, 0);
    (Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(902)))->alpha = 110;
    header = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(903));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->header = header;
#else
#line 200
    g_optionsShortcutScreen->header = header;
#endif
    header->alpha = 140;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->footer = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(880));
#else
#line 202
    g_optionsShortcutScreen->footer = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(880));
#endif
    rumble = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(900));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->rumbleIcon = rumble;
#else
#line 204
    g_optionsShortcutScreen->rumbleIcon = rumble;
#endif
    Widget_SetWidgetFlag08(rumble, 1);
    (Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(901)))->alpha = 110;
    pak = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(884));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->pakIcon = pak;
#else
#line 208
    g_optionsShortcutScreen->pakIcon = pak;
#endif
    Widget_SetWidgetFlag08(pak, 0);
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(887));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(892));
    firstListHandle = SmpButton_CreateListWidget(MENU_RESOURCE_ID(885), MENU_RESOURCE_ID(886));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList = firstListHandle;
#else
#line 213
    g_optionsShortcutScreen->firstList = firstListHandle;
#endif
    settings = &g_gameSettings;
    SmpButton_AppendListText(firstListHandle, g_optionsFirstChoiceLabels[settings->language]);
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#else
#line 216
    SmpButton_AppendListText(g_optionsShortcutScreen->firstList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, g_optionsFirstListChoiceOneLabels[settings->language]);
#else
#line 217
    SmpButton_AppendListText(g_optionsShortcutScreen->firstList, g_optionsFirstListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->firstList, settings->bloodMode);
#else
#line 218
    SmpButton_SelectListEntry(g_optionsShortcutScreen->firstList, settings->bloodMode);
#endif
    secondListHandle = SmpButton_CreateListWidget(MENU_RESOURCE_ID(888), MENU_RESOURCE_ID(889));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList = secondListHandle;
#else
#line 220
    g_optionsShortcutScreen->secondList = secondListHandle;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondListHandle, GUEST_GET(g_optionsResolutionFirstChoiceLabels[settings->language], u8 *));
#else
#line 221
    SmpButton_AppendListText(secondListHandle, g_optionsResolutionFirstChoiceLabels[settings->language]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, GUEST_GET(g_optionsResolutionSecondChoiceLabels[settings->language], u8 *));
#else
#line 223
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsResolutionSecondChoiceLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, GUEST_GET(g_optionsResolutionThirdChoiceLabels[settings->language], u8 *));
#else
#line 224
        SmpButton_AppendListText(g_optionsShortcutScreen->secondList, g_optionsResolutionThirdChoiceLabels[settings->language]);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->secondList, settings->slots[7].secondListMode);
#else
#line 226
    SmpButton_SelectListEntry(g_optionsShortcutScreen->secondList, settings->slots[7].secondListMode);
#endif
    slider = SmpSlider_CreateSliderWidget(MENU_RESOURCE_ID(890), MENU_RESOURCE_ID(891), 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->slider = slider;
#else
#line 228
    g_optionsShortcutScreen->slider = slider;
#endif

    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    switch (settings->controllerMode) {
    case 0:
        if (ScenarioSetup_IsCupSelected() == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(894)), 1);
        }
        handle = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(896));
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
        handle = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(896));
        Widget_SetWidgetFlag100(handle, 1);
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(894)), 1);
        break;
    }
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(896));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(893));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(894));
    SmpButton_WrapButtonWidget(MENU_RESOURCE_ID(895));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->state = 0;
#else
#line 258
    g_optionsShortcutScreen->state = 0;
#endif
    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *), 103, 0, 0, 0);
#else
#line 260
    Frontend_InitMenuImage(g_optionsShortcutScreen, 103, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *));
#else
#line 261
    Frontend_StartMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->cursor = 0;
#else
#line 262
    g_optionsShortcutScreen->cursor = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->selection = -1;
#else
#line 263
    g_optionsShortcutScreen->selection = -1;
#endif
    Widget_SetWidgetFlag08(node, 0);
    g_gameSession.clockPaused = 1;
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    Menu_ConfigureOptionsCamera();
    prompt = Node_FindWidgetByResourceId(node, MENU_RESOURCE_ID(881));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)->prompt = prompt;
#else
#line 270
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
