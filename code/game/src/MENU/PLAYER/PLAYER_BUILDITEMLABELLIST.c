#include "PORT/STORAGE_VIEW.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PLAYER_STOREALTERNATEPLAYERSETTINGSENTRY.H"

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
/* Builds screen state g_alternatePlayerSettingsScreen under a parent window: allocates its 0x50 bytes, opens lists 0x1C9, 0x1D1 and 0x1CB filled with the entries in D_800D74xx at 0x0C, 0x08 and 0x10, opens panels 0x1CF and 0x1CD at 0x0 and 0x4, opens window 0x1C7 at 0x18, clears the word at 0x14, resets through Player_SelectAlternatePlayerSettingsEntry(0) and returns zero.
   Adapted from SmpOverlay_CreatePakDialog with the window openings changed to the list, panel and window calls of this screen and the list entry words declared as arrays. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_alternatePlayerSettingsScreen;
#else
#line 11
extern GUEST_PTR_FIELD(void *) g_alternatePlayerSettingsScreen;
#define g_alternatePlayerSettingsScreen STORAGE_VIEW(g_alternatePlayerSettingsScreen, MenuListScreen *)
#endif
extern void *Cache_AllocateMemory(s32 size);

extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, void *);
extern void *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void *Node_FindWidgetByResourceId(void *, s32);

#if defined(VERSION_DE)
enum { k_altPlayerSettingsButtonFirstWrapId = 450, k_altPlayerSettingsWindowWidgetId = 451, k_altPlayerSettingsButtonSecondWrapId = 452, k_altPlayerSettingsListAFirstId = 453, k_altPlayerSettingsListASecondId = 454, k_altPlayerSettingsListCFirstId = 455, k_altPlayerSettingsListCSecondId = 456, k_altPlayerSettingsSliderBFirstId = 457, k_altPlayerSettingsSliderBSecondId = 458, k_altPlayerSettingsSliderAFirstId = 459, k_altPlayerSettingsSliderASecondId = 460, k_altPlayerSettingsListBFirstId = 461, k_altPlayerSettingsListBSecondId = 462 };
#else
enum { k_altPlayerSettingsButtonFirstWrapId = 454, k_altPlayerSettingsWindowWidgetId = 455, k_altPlayerSettingsButtonSecondWrapId = 456, k_altPlayerSettingsListAFirstId = 457, k_altPlayerSettingsListASecondId = 458, k_altPlayerSettingsListCFirstId = 459, k_altPlayerSettingsListCSecondId = 460, k_altPlayerSettingsSliderBFirstId = 461, k_altPlayerSettingsSliderBSecondId = 462, k_altPlayerSettingsSliderAFirstId = 463, k_altPlayerSettingsSliderASecondId = 464, k_altPlayerSettingsListBFirstId = 465, k_altPlayerSettingsListBSecondId = 466 };
#endif

s32 Player_BuildItemLabelList(void *parent) {
    void *list;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_alternatePlayerSettingsScreen, Cache_AllocateMemory(80));
#else
#line 28
    g_alternatePlayerSettingsScreen = Cache_AllocateMemory(80);
#endif
    SmpButton_WrapButtonWidget(k_altPlayerSettingsButtonFirstWrapId);
    list = SmpButton_CreateListWidget(k_altPlayerSettingsListAFirstId, k_altPlayerSettingsListASecondId);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listA, list);
#else
#line 31
    g_alternatePlayerSettingsScreen->listA = list;
#endif
#line 32
    SmpButton_AppendListText(list, GUEST_PTR(g_matchOptionsCursorLabelThird[0], void *));
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listA, void *), GUEST_PTR(g_playerSettingsPrimaryListLabels[0], void *));
#else
#line 33
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->listA, GUEST_PTR(g_playerSettingsPrimaryListLabels[0], void *));
#endif
#line 34
    list = SmpButton_CreateListWidget(k_altPlayerSettingsListBFirstId, k_altPlayerSettingsListBSecondId);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listB, list);
#else
#line 35
    g_alternatePlayerSettingsScreen->listB = list;
#endif
#line 36
    SmpButton_AppendListText(list, GUEST_PTR(g_toggleListClearLabel[0], void *));
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listB, void *), GUEST_PTR(g_toggleListSetLabel[0], void *));
#else
#line 37
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->listB, GUEST_PTR(g_toggleListSetLabel[0], void *));
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->panels[0], SmpSlider_CreateSliderWidget(k_altPlayerSettingsSliderAFirstId, k_altPlayerSettingsSliderASecondId, 0xFF));
#else
#line 38
    g_alternatePlayerSettingsScreen->panels[0] = SmpSlider_CreateSliderWidget(k_altPlayerSettingsSliderAFirstId, k_altPlayerSettingsSliderASecondId, 0xFF);
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->panels[1], SmpSlider_CreateSliderWidget(k_altPlayerSettingsSliderBFirstId, k_altPlayerSettingsSliderBSecondId, 0xFF));
#else
#line 39
    g_alternatePlayerSettingsScreen->panels[1] = SmpSlider_CreateSliderWidget(k_altPlayerSettingsSliderBFirstId, k_altPlayerSettingsSliderBSecondId, 0xFF);
#endif
#line 40
    list = SmpButton_CreateListWidget(k_altPlayerSettingsListCFirstId, k_altPlayerSettingsListCSecondId);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listC, list);
#else
#line 41
    g_alternatePlayerSettingsScreen->listC = list;
#endif
#line 42
    SmpButton_AppendListText(list, GUEST_PTR(g_playerSettingsSecondaryListLabels[0], void *));
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listC, void *), GUEST_PTR(g_playerSettingsFirstChoiceText[0], void *));
#else
#line 43
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->listC, GUEST_PTR(g_playerSettingsFirstChoiceText[0], void *));
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->listC, void *), GUEST_PTR(g_playerSettingsSecondChoiceText[0], void *));
#else
#line 44
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->listC, GUEST_PTR(g_playerSettingsSecondChoiceText[0], void *));
#endif
#line 45
    SmpButton_WrapButtonWidget(k_altPlayerSettingsButtonSecondWrapId);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->window, Node_FindWidgetByResourceId(parent, k_altPlayerSettingsWindowWidgetId));
#else
#line 46
    g_alternatePlayerSettingsScreen->window = Node_FindWidgetByResourceId(parent, k_altPlayerSettingsWindowWidgetId);
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuListScreen *)->selection = 0;
#else
#line 47
    g_alternatePlayerSettingsScreen->selection = 0;
#endif
    Player_SelectAlternatePlayerSettingsEntry(0);
    return 0;
}
#endif
