#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#if defined(VERSION_EU_X)
#define ID(id) ((id) + 4)
#else
#define ID(id) (id)
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct { N64cGuestPtr a0, a4, a8, aC, a10; s32 a14; N64cGuestPtr a18; } MenuBlockEu;
#else
#line 9
typedef struct { void *a0, *a4, *a8, *aC, *a10; s32 a14; void *a18; } MenuBlockEu;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_alternatePlayerSettingsScreen;
#else
#line 10
extern MenuBlockEu *g_alternatePlayerSettingsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchOptionsCursorLabelThirdByLanguage[], g_alternateSettingsModeLabels[], g_optionsFirstChoiceLabels[], g_alternateSettingsControlLabels[], g_alternateSettingsHandLabels[], g_alternateSettingsFinalChoiceLabelsEu[], g_alternateSettingsFinalChoiceLabelsEuX[];
#else
#line 11
extern char *g_matchOptionsCursorLabelThirdByLanguage[], *g_alternateSettingsModeLabels[], *g_optionsFirstChoiceLabels[], *g_alternateSettingsControlLabels[], *g_alternateSettingsHandLabels[], *g_alternateSettingsFinalChoiceLabelsEu[], *g_alternateSettingsFinalChoiceLabelsEuX[];
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void SmpButton_WrapButtonWidget(s32), SmpButton_AppendListText(void *, char *);
extern void *SmpButton_CreateListWidget(s32, s32), *SmpSlider_CreateSliderWidget(s32, s32, s32), *Node_FindWidgetByResourceId(void *, s32);
extern void Player_SelectAlternatePlayerSettingsEntry(s32);
/* Builds the 0x50-byte confirm popup: its three button rows (ids 0x1C9, 0x1D1, 0x1CB) get the labels of the current language,
   the two fade windows ID(0x1CF)/ID(0x1CD) are created, and item ID(0x1C7) is kept as the cursor. Returns 0. */
s32 Player_OpenAlternatePlayerSettingsScreen(void *window) {
    u8 *settings = (u8 *)&g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_alternatePlayerSettingsScreen, Cache_AllocateMemory(80));
#else
#line 20
    g_alternatePlayerSettingsScreen = Cache_AllocateMemory(80);
#endif
    SmpButton_WrapButtonWidget(ID(454));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->aC = SmpButton_CreateListWidget(ID(457), ID(458));
#else
#line 22
    g_alternatePlayerSettingsScreen->aC = SmpButton_CreateListWidget(ID(457), ID(458));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->aC, GUEST_GET(g_matchOptionsCursorLabelThirdByLanguage[settings[1409]], char *));
#else
#line 23
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->aC, g_matchOptionsCursorLabelThirdByLanguage[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->aC, GUEST_GET(g_alternateSettingsModeLabels[settings[1409]], char *));
#else
#line 24
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->aC, g_alternateSettingsModeLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a8 = SmpButton_CreateListWidget(ID(465), ID(466));
#else
#line 25
    g_alternatePlayerSettingsScreen->a8 = SmpButton_CreateListWidget(ID(465), ID(466));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a8, GUEST_GET(g_optionsFirstChoiceLabels[settings[1409]], char *));
#else
#line 26
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->a8, g_optionsFirstChoiceLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a8, GUEST_GET(g_alternateSettingsControlLabels[settings[1409]], char *));
#else
#line 27
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->a8, g_alternateSettingsControlLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a0 = SmpSlider_CreateSliderWidget(ID(463), ID(464), 0xFF);
#else
#line 28
    g_alternatePlayerSettingsScreen->a0 = SmpSlider_CreateSliderWidget(ID(463), ID(464), 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a4 = SmpSlider_CreateSliderWidget(ID(461), ID(462), 0xFF);
#else
#line 29
    g_alternatePlayerSettingsScreen->a4 = SmpSlider_CreateSliderWidget(ID(461), ID(462), 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a10 = SmpButton_CreateListWidget(ID(459), ID(460));
#else
#line 30
    g_alternatePlayerSettingsScreen->a10 = SmpButton_CreateListWidget(ID(459), ID(460));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a10, GUEST_GET(g_alternateSettingsHandLabels[settings[1409]], char *));
#else
#line 31
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->a10, g_alternateSettingsHandLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a10, GUEST_GET(g_alternateSettingsFinalChoiceLabelsEu[settings[1409]], char *));
#else
#line 32
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->a10, g_alternateSettingsFinalChoiceLabelsEu[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a10, GUEST_GET(g_alternateSettingsFinalChoiceLabelsEuX[settings[1409]], char *));
#else
#line 33
    SmpButton_AppendListText(g_alternatePlayerSettingsScreen->a10, g_alternateSettingsFinalChoiceLabelsEuX[settings[1409]]);
#endif
    SmpButton_WrapButtonWidget(ID(456));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a18 = Node_FindWidgetByResourceId(window, ID(455));
#else
#line 35
    g_alternatePlayerSettingsScreen->a18 = Node_FindWidgetByResourceId(window, ID(455));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_alternatePlayerSettingsScreen, MenuBlockEu *)->a14 = 0;
#else
#line 36
    g_alternatePlayerSettingsScreen->a14 = 0;
#endif
    Player_SelectAlternatePlayerSettingsEntry(0);
    return 0;
}
#undef ID
#endif
