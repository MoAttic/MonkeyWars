#include "include_asm.h"
#include "MENU/LOCALIZED_GAME_OPTION_CHOICES.H"
#include "COMMON/FRONTEND_RESOURCE_LOAD_STATE.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"

/* 80406A88_6.CPP */
#if defined(VERSION_EU_X)
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/SCROLL.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
struct MenuFadeWidget;
struct MenuResourceWidget;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 16
extern OptionsCommitContext *g_optionsPage;
#endif
/* Per-language label pointer tables, indexed by the settings language byte (0x581). */
extern u8 *g_optionsFirstChoiceLabels[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionFirstChoiceLabels[];
#else
#line 19
extern u8 *g_optionsResolutionFirstChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionSecondChoiceLabels[];
#else
#line 20
extern u8 *g_optionsResolutionSecondChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsResolutionThirdChoiceLabels[];
#else
#line 21
extern u8 *g_optionsResolutionThirdChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsLocalizedShortcutText[];
#else
#line 22
extern u8 *g_optionsLocalizedShortcutText[];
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
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);
/* eu-x Options_CreateOptionsPage: the PAL options page with its own resource ids, plus the caption widget
   0x5E whose text is set from the per-language table g_optionsLocalizedShortcutText. */
s32 Menu_CreateLocalizedSettingsPage(void *node) {
    Shared_Game *settings;
    void *firstList;
    void *secondList;
    void *thirdList;
    void *title;
    void *slider;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsPage, Cache_AllocateMemory(40));
#else
#line 42
    g_optionsPage = Cache_AllocateMemory(40);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->menu = SmpFade_CreateFadeWidget(79, 80);
#else
#line 43
    g_optionsPage->menu = SmpFade_CreateFadeWidget(79, 80);
#endif
    SmpButton_WrapButtonWidget(82);
    SmpButton_WrapButtonWidget(85);
    firstList = SmpButton_CreateListWidget(83, 84);
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList = firstList;
#else
#line 48
    g_optionsPage->bloodModeList = firstList;
#endif
    SmpButton_AppendListText(firstList, g_optionsFirstChoiceLabels[settings->language]);
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#else
#line 50
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, g_optionsFirstListChoiceOneLabels[settings->language]);
#else
#line 51
    SmpButton_AppendListText(g_optionsPage->bloodModeList, g_optionsFirstListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->bloodModeList, settings->bloodMode);
#else
#line 52
    SmpButton_SelectListEntry(g_optionsPage->bloodModeList, settings->bloodMode);
#endif
    secondList = SmpButton_CreateListWidget(86, 87);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList = secondList;
#else
#line 54
    g_optionsPage->twoPlayerScreenList = secondList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(secondList, GUEST_GET(g_optionsSecondListChoiceZeroLabels[settings->language], u8 *));
#else
#line 55
    SmpButton_AppendListText(secondList, g_optionsSecondListChoiceZeroLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, GUEST_GET(g_optionsSecondListChoiceOneLabels[settings->language], u8 *));
#else
#line 56
    SmpButton_AppendListText(g_optionsPage->twoPlayerScreenList, g_optionsSecondListChoiceOneLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#else
#line 57
    SmpButton_SelectListEntry(g_optionsPage->twoPlayerScreenList, settings->twoPlayerScreenPreference);
#endif
    thirdList = SmpButton_CreateListWidget(88, 89);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList = thirdList;
#else
#line 59
    g_optionsPage->resolutionList = thirdList;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(thirdList, GUEST_GET(g_optionsResolutionFirstChoiceLabels[settings->language], u8 *));
#else
#line 60
    SmpButton_AppendListText(thirdList, g_optionsResolutionFirstChoiceLabels[settings->language]);
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsResolutionSecondChoiceLabels[settings->language], u8 *));
#else
#line 62
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionSecondChoiceLabels[settings->language]);
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, GUEST_GET(g_optionsResolutionThirdChoiceLabels[settings->language], u8 *));
#else
#line 63
        SmpButton_AppendListText(g_optionsPage->resolutionList, g_optionsResolutionThirdChoiceLabels[settings->language]);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(g_optionsPage, OptionsCommitContext *)->resolutionList, settings->resolution);
#else
#line 65
    SmpButton_SelectListEntry(g_optionsPage->resolutionList, settings->resolution);
#endif
    slider = SmpSlider_CreateSliderWidget(90, 91, 128);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->gammaSlider = slider;
#else
#line 67
    g_optionsPage->gammaSlider = slider;
#endif
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(93);
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(node, 94)->text = GUEST_GET(g_optionsLocalizedShortcutText[settings->language], u8 *);
#else
#line 70
    Node_FindWidgetByResourceId(node, 94)->text = g_optionsLocalizedShortcutText[settings->language];
#endif
    SmpButton_WrapButtonWidget(92);
    title = SmpFlicker_CreateFlickerWidget(81, 110);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->state = 3;
#else
#line 73
    g_optionsPage->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->title = title;
#else
#line 74
    g_optionsPage->title = title;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsPage, OptionsCommitContext *)->value = -1;
#else
#line 75
    g_optionsPage->value = -1;
#endif
    return 0;
}
#endif

/* 80408AC4_12.CPP */
#if defined(VERSION_DE)
extern char s_nodeDefaultFieldText[];
extern char s_nodeAlternateFieldText[];
#if __SIZEOF_POINTER__ > 4
typedef struct { char pad0[0x14]; N64cGuestPtr text; } PakOperationLabelItem;
#else
#line 84
typedef struct { char pad0[0x14]; char *text; } PakOperationLabelItem;
#endif
s32 Menu_SelectPakOperationActionLabel(PakOperationLabelItem *labelItem) {
    switch (g_frontendResourceLoadStage) {
    case 0:
    default:
        labelItem->text = s_nodeDefaultFieldText;
        break;
    case 3:
        labelItem->text = s_nodeDefaultFieldText;
        break;
    case 4:
        labelItem->text = s_nodeDefaultFieldText;
        break;
    case 1:
    case 2:
        labelItem->text = s_nodeAlternateFieldText;
        break;
    }
    return 0;
}
#endif

#if defined(VERSION_DE)
unsigned char g_MenuCreatelocalizedsettingspageTrailingBytes[4] = { 0xD3, 0x1F, 0xFF, 0x0D };
#endif

/* 80408CB0_24.CPP */
#if defined(VERSION_EU)
#include "COMMON/REQUESTRECAT10.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 113
extern struct CourseOptionsScreen *g_courseOptionsScreen;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern s32 SmpOverlay_CreateOverlayNode(void *, s32);
extern void SmpOverlay_ShowSlotById(void *, s32, s32);
extern void Widget_SetWidgetFlag08(MenuWidget *, s32);
extern void Tsmos_ActivateControllerState(void);

s32 Menu_CreateEuJoinOptions(void *handle) {
    MenuWidget *widget;
    s32 i;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_courseOptionsScreen, Cache_AllocateMemory(32));
#else
#line 123
    g_courseOptionsScreen = Cache_AllocateMemory(32);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->handle = handle;
#else
#line 124
    g_courseOptionsScreen->handle = handle;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->mode = SmpOverlay_CreateOverlayNode(handle, 4);
#else
#line 125
    g_courseOptionsScreen->mode = SmpOverlay_CreateOverlayNode(handle, 4);
#endif
    SmpOverlay_ShowSlotById(handle, 0, 905);
    SmpOverlay_ShowSlotById(handle, 1, 905);
    SmpOverlay_ShowSlotById(handle, 2, 905);
    SmpOverlay_ShowSlotById(handle, 3, 905);
    widget = Node_FindWidgetByResourceId(handle, 907);
    widget->alpha = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(widget, 0);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer = 0;
#else
#line 135
    g_courseOptionsScreen->timer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = 0;
#else
#line 136
    g_courseOptionsScreen->selection = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[0] = Node_FindWidgetByResourceId(handle, 908);
#else
#line 137
    g_courseOptionsScreen->rows[0] = Node_FindWidgetByResourceId(handle, 908);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[1] = Node_FindWidgetByResourceId(handle, 917);
#else
#line 138
    g_courseOptionsScreen->rows[1] = Node_FindWidgetByResourceId(handle, 917);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[2] = Node_FindWidgetByResourceId(handle, 918);
#else
#line 139
    g_courseOptionsScreen->rows[2] = Node_FindWidgetByResourceId(handle, 918);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step = Join_CountUsedSlots();
#else
#line 140
    g_courseOptionsScreen->step = Join_CountUsedSlots();
#endif
    for (i = 0; i < 3; i++) {
        Join_UpdateJoinRequestDisplay(i);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[i], 914), 0);
#else
#line 143
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[i], 914), 0);
#endif
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], 914), 1);
#else
#line 146
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 914), 1);
#endif
    return 0;
}
#endif
