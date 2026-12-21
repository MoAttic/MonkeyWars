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
extern void *g_optionsPage;
/* Per-language label pointer tables, indexed by the settings language byte (0x581). */
extern u8 *g_optionsFirstChoiceLabels[];
extern void *g_optionsResolutionFirstChoiceLabels[];
extern void *g_optionsResolutionSecondChoiceLabels[];
extern void *g_optionsResolutionThirdChoiceLabels[];
extern void *g_optionsLocalizedShortcutText[];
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
    ((g_optionsPage) = (Cache_AllocateMemory(sizeof(OptionsCommitContext))));
    ((OptionsCommitContext *)(g_optionsPage))->menu = SmpFade_CreateFadeWidget(79, 80);
    SmpButton_WrapButtonWidget(82);
    SmpButton_WrapButtonWidget(85);
    firstList = SmpButton_CreateListWidget(83, 84);
    settings = &g_gameSettings;
    ((OptionsCommitContext *)(g_optionsPage))->bloodModeList = firstList;
    SmpButton_AppendListText(firstList, g_optionsFirstChoiceLabels[settings->language]);
    SmpButton_AppendListText(((OptionsCommitContext *)(g_optionsPage))->bloodModeList, g_optionsFirstListChoiceZeroLabels[settings->language]);
    SmpButton_AppendListText(((OptionsCommitContext *)(g_optionsPage))->bloodModeList, g_optionsFirstListChoiceOneLabels[settings->language]);
    SmpButton_SelectListEntry(((OptionsCommitContext *)(g_optionsPage))->bloodModeList, settings->bloodMode);
    secondList = SmpButton_CreateListWidget(86, 87);
    ((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList = secondList;
    SmpButton_AppendListText(secondList, ((u8 *)(g_optionsSecondListChoiceZeroLabels[settings->language])));
    SmpButton_AppendListText(((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList, ((u8 *)(g_optionsSecondListChoiceOneLabels[settings->language])));
    SmpButton_SelectListEntry(((OptionsCommitContext *)(g_optionsPage))->twoPlayerScreenList, settings->twoPlayerScreenPreference);
    thirdList = SmpButton_CreateListWidget(88, 89);
    ((OptionsCommitContext *)(g_optionsPage))->resolutionList = thirdList;
    SmpButton_AppendListText(thirdList, ((u8 *)(g_optionsResolutionFirstChoiceLabels[settings->language])));
    if (Defs_GetMemorySize() != 0x400000) {
        SmpButton_AppendListText(((OptionsCommitContext *)(g_optionsPage))->resolutionList, ((u8 *)(g_optionsResolutionSecondChoiceLabels[settings->language])));
        SmpButton_AppendListText(((OptionsCommitContext *)(g_optionsPage))->resolutionList, ((u8 *)(g_optionsResolutionThirdChoiceLabels[settings->language])));
    }
    SmpButton_SelectListEntry(((OptionsCommitContext *)(g_optionsPage))->resolutionList, settings->resolution);
    slider = SmpSlider_CreateSliderWidget(90, 91, 128);
    ((OptionsCommitContext *)(g_optionsPage))->gammaSlider = slider;
    SmpSlider_SetSliderItem(slider, settings->lightingGamma);
    SmpButton_WrapButtonWidget(93);
    Node_FindWidgetByResourceId(node, 94)->text = ((u8 *)(g_optionsLocalizedShortcutText[settings->language]));
    SmpButton_WrapButtonWidget(92);
    title = SmpFlicker_CreateFlickerWidget(81, 110);
    ((OptionsCommitContext *)(g_optionsPage))->state = 3;
    ((OptionsCommitContext *)(g_optionsPage))->title = title;
    ((OptionsCommitContext *)(g_optionsPage))->value = -1;
    return 0;
}
#endif

/* 80408AC4_12.CPP */
#if defined(VERSION_DE)
extern char s_nodeDefaultFieldText[];
extern char s_nodeAlternateFieldText[];
typedef struct { char pad0[0x14]; void *text; } PakOperationLabelItem;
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
extern void *g_courseOptionsScreen;
extern void *Cache_AllocateMemory(s32 size);
extern void *SmpOverlay_CreateOverlayNode(void *, s32);
extern void SmpOverlay_ShowSlotById(void *, s32, s32);
extern void Widget_SetWidgetFlag08(MenuWidget *, s32);
extern void Tsmos_ActivateControllerState(void);

s32 Menu_CreateEuJoinOptions(void *handle) {
    MenuWidget *widget;
    s32 i;
    ((g_courseOptionsScreen) = (Cache_AllocateMemory(sizeof(struct CourseOptionsScreen))));
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->handle = handle;
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->mode = SmpOverlay_CreateOverlayNode(handle, 4);
    SmpOverlay_ShowSlotById(handle, 0, 905);
    SmpOverlay_ShowSlotById(handle, 1, 905);
    SmpOverlay_ShowSlotById(handle, 2, 905);
    SmpOverlay_ShowSlotById(handle, 3, 905);
    widget = Node_FindWidgetByResourceId(handle, 907);
    widget->alpha = 140;
    if (Menu_GetPreviousScreenOwner(0) == 22) {
        Widget_SetWidgetFlag08(widget, 0);
    }
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->timer = 0;
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->selection = 0;
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[0] = Node_FindWidgetByResourceId(handle, 908);
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[1] = Node_FindWidgetByResourceId(handle, 917);
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[2] = Node_FindWidgetByResourceId(handle, 918);
    ((struct CourseOptionsScreen *)(g_courseOptionsScreen))->step = Join_CountUsedSlots();
    for (i = 0; i < 3; i++) {
        Join_UpdateJoinRequestDisplay(i);
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[i], 914), 0);
    }
    Tsmos_ActivateControllerState();
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((struct CourseOptionsScreen *)(g_courseOptionsScreen))->rows[((struct CourseOptionsScreen *)(g_courseOptionsScreen))->selection], 914), 1);
    return 0;
}
#endif
