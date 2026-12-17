#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "MENU/PLAYER_INITPLAYERSETTINGSSCREEN.H"
#if RAGE_NATIVE_SETTINGS
#include "COMMON/WIDGETRECAT1A.H"
#include "PORT/CONTROL_SCHEME.H"
#include "input/n64c_look.h"
static char s_classicControlLabel[] = "CLASSIC";
static char s_arcadeControlLabel[] = "ARCADE";
static char s_pcControlLabel[] = "MODERN";
extern void Widget_SetWidgetFlag100(void *, s32);
static int control_settings_overlay(const void *root) {
    return ((const WidgetLayout *)root)->flags & 0x1000;
}
#endif

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#if defined(VERSION_DE)
#define PLAYER_SETTINGS_ID(id) ((id) - 2)
#else
#define PLAYER_SETTINGS_ID(id) (id)
#endif
#if !RAGE_NATIVE_SETTINGS
#line 13
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsScreen;
#else
#line 30
#undef g_playerSettingsScreen
extern GUEST_PTR_FIELD(void *) g_playerSettingsScreen;
#define g_playerSettingsScreen STORAGE_VIEW(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchOptionsCursorLabelThird[1];
#else
#line 31
extern GUEST_PTR_FIELD(void *) g_matchOptionsCursorLabelThird;
#define g_matchOptionsCursorLabelThird STORAGE_VIEW(g_matchOptionsCursorLabelThird, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsPrimaryListLabels[1];
#else
#line 32
extern int g_playerSettingsPrimaryListLabels[];
#define g_playerSettingsPrimaryListLabels STORAGE_VIEW(g_playerSettingsPrimaryListLabels, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_toggleListClearLabel[1];
#else
#line 33
extern int g_toggleListClearLabel[];
#define g_toggleListClearLabel STORAGE_VIEW(g_toggleListClearLabel, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_toggleListSetLabel[1];
#else
#line 34
extern int g_toggleListSetLabel[];
#define g_toggleListSetLabel STORAGE_VIEW(g_toggleListSetLabel, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsSecondaryListLabels[1];
#else
#line 35
extern int g_playerSettingsSecondaryListLabels[];
#define g_playerSettingsSecondaryListLabels STORAGE_VIEW(g_playerSettingsSecondaryListLabels, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsFirstChoiceText[1];
#else
#line 36
extern int g_playerSettingsFirstChoiceText[];
#define g_playerSettingsFirstChoiceText STORAGE_VIEW(g_playerSettingsFirstChoiceText, char *[1])
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsSecondChoiceText[1];
#else
#line 37
extern int g_playerSettingsSecondChoiceText[];
#define g_playerSettingsSecondChoiceText STORAGE_VIEW(g_playerSettingsSecondChoiceText, char *[1])
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpButton_WrapButtonWidget(s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, char *);
extern void *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void *SmpFlicker_CreateFlickerWidget(s32, s32);

#define ST ((void **)g_playerSettingsScreen)
/* Builds the five player-settings controls and opens their parent screen. */
s32 Player_InitPlayerSettingsScreen(void *root) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerSettingsScreen, (struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100));
#else
#line 49
    g_playerSettingsScreen = (struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100);
#endif
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[0], 0);
    if (!control_settings_overlay(root))
        GUEST_SET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[0], SmpFade_CreateFadeWidget(PLAYER_SETTINGS_ID(91), PLAYER_SETTINGS_ID(92)));
#else
    ST[0] = 0;
    if (!control_settings_overlay(root))
        ST[0] = SmpFade_CreateFadeWidget(PLAYER_SETTINGS_ID(91), PLAYER_SETTINGS_ID(92));
#endif
#else
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[0], SmpFade_CreateFadeWidget(PLAYER_SETTINGS_ID(91), PLAYER_SETTINGS_ID(92)));
#else
#if !RAGE_NATIVE_SETTINGS
#line 33
#endif
    ST[0] = SmpFade_CreateFadeWidget(PLAYER_SETTINGS_ID(91), PLAYER_SETTINGS_ID(92));
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 34
#endif
    SmpButton_WrapButtonWidget(PLAYER_SETTINGS_ID(94));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(100), PLAYER_SETTINGS_ID(101)));
#else
#line 36
    g_playerSettingsScreen->a = SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(100), PLAYER_SETTINGS_ID(101));
#endif
#line 37
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_classicControlLabel);
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_arcadeControlLabel);
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_pcControlLabel);
#else
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_classicControlLabel);
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_arcadeControlLabel);
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_pcControlLabel);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), GUEST_GET(g_matchOptionsCursorLabelThird[0], char *));
#else
#line 42
    SmpButton_AppendListText(g_playerSettingsScreen->a, g_matchOptionsCursorLabelThird[0]);
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), GUEST_GET(g_playerSettingsPrimaryListLabels[0], char *));
#else
#line 43
    SmpButton_AppendListText(g_playerSettingsScreen->a, g_playerSettingsPrimaryListLabels[0]);
#endif
#line 44
#endif
#if !RAGE_NATIVE_SETTINGS
#line 38
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(97), PLAYER_SETTINGS_ID(99)));
#else
#line 39
    g_playerSettingsScreen->b = SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(97), PLAYER_SETTINGS_ID(99));
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, void *), GUEST_GET(g_toggleListClearLabel[0], char *));
#else
#line 40
    SmpButton_AppendListText(g_playerSettingsScreen->b, g_toggleListClearLabel[0]);
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, void *), GUEST_GET(g_toggleListSetLabel[0], char *));
#else
#line 41
    SmpButton_AppendListText(g_playerSettingsScreen->b, g_toggleListSetLabel[0]);
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->c, SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(102), PLAYER_SETTINGS_ID(103), 248));
#else
#line 42
    g_playerSettingsScreen->c = SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(102), PLAYER_SETTINGS_ID(103), 248);
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->d, SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(106), PLAYER_SETTINGS_ID(107), 248));
#else
#line 43
    g_playerSettingsScreen->d = SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(106), PLAYER_SETTINGS_ID(107), 248);
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(104), PLAYER_SETTINGS_ID(105)));
#else
#line 44
    g_playerSettingsScreen->e = SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(104), PLAYER_SETTINGS_ID(105));
#endif
#line 45
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, void *), GUEST_GET(g_playerSettingsSecondaryListLabels[0], char *));
#else
#line 45
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_playerSettingsSecondaryListLabels[0]);
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, void *), GUEST_GET(g_playerSettingsFirstChoiceText[0], char *));
#else
#line 46
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_playerSettingsFirstChoiceText[0]);
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, void *), GUEST_GET(g_playerSettingsSecondChoiceText[0], char *));
#else
#line 47
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_playerSettingsSecondChoiceText[0]);
#endif
#line 48
    SmpButton_WrapButtonWidget(PLAYER_SETTINGS_ID(96));
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[1], 0);
    if (!control_settings_overlay(root))
        GUEST_SET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[1], SmpFlicker_CreateFlickerWidget(PLAYER_SETTINGS_ID(93), 110));
#else
    ST[1] = 0;
    if (!control_settings_overlay(root))
        ST[1] = SmpFlicker_CreateFlickerWidget(PLAYER_SETTINGS_ID(93), 110);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[1], SmpFlicker_CreateFlickerWidget(PLAYER_SETTINGS_ID(93), 110));
#else
#if !RAGE_NATIVE_SETTINGS
#line 48
#endif
    ST[1] = SmpFlicker_CreateFlickerWidget(PLAYER_SETTINGS_ID(93), 110);
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 49
#endif
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[9] = 3;
#else
#line 50
    ((s32 *)g_playerSettingsScreen)[9] = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[8] = -1;
#else
#line 51
    ((s32 *)g_playerSettingsScreen)[8] = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[11], Node_FindWidgetByResourceId(root, PLAYER_SETTINGS_ID(95)));
#else
#line 52
    ST[11] = Node_FindWidgetByResourceId(root, PLAYER_SETTINGS_ID(95));
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[10] = 0;
#else
#line 53
    ((s32 *)g_playerSettingsScreen)[10] = 0;
#endif
    Player_SelectPlayerSettingsEntry(0);
    return 0;
}
#undef ST
#undef PLAYER_SETTINGS_ID
#else
#include "TYPES.H"
#if defined(VERSION_EU_X)
#define EU_ID(eu, eux) (eux)
#else
#define EU_ID(eu, eux) (eu)
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsScreen;
#else
#line 219
extern struct StateMenuSelectPlayerSettingsEntry *g_playerSettingsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchOptionsCursorLabelThirdByLanguage[], g_alternateSettingsModeLabels[], g_optionsFirstChoiceLabels[], g_alternateSettingsControlLabels[], g_alternateSettingsHandLabels[], g_alternateSettingsFinalChoiceLabelsEu[], g_alternateSettingsFinalChoiceLabelsEuX[];
#else
#line 220
extern char *g_matchOptionsCursorLabelThirdByLanguage[], *g_alternateSettingsModeLabels[], *g_optionsFirstChoiceLabels[], *g_alternateSettingsControlLabels[], *g_alternateSettingsHandLabels[], *g_alternateSettingsFinalChoiceLabelsEu[], *g_alternateSettingsFinalChoiceLabelsEuX[];
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void *SmpFade_CreateFadeWidget(s32, s32);
extern void SmpButton_WrapButtonWidget(s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, char *);
extern void *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void *SmpFlicker_CreateFlickerWidget(s32, s32);

#define ST ((void **)g_playerSettingsScreen)
/* Builds the five player-settings controls (labels picked by the current language) and opens their parent screen. */
s32 Player_InitPlayerSettingsScreen(void *root) {
    u8 *settings = (u8 *)&g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerSettingsScreen, (struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100));
#else
#line 233
    g_playerSettingsScreen = (struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100);
#endif
#if RAGE_NATIVE_SETTINGS
    ST[0] = 0;
    if (!control_settings_overlay(root))
        ST[0] = SmpFade_CreateFadeWidget(EU_ID(91, 95), EU_ID(92, 96));
#else
    ST[0] = SmpFade_CreateFadeWidget(EU_ID(91, 95), EU_ID(92, 96));
#endif
    SmpButton_WrapButtonWidget(EU_ID(94, 98));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a = SmpButton_CreateListWidget(EU_ID(100, 104), EU_ID(101, 105));
#else
#line 242
    g_playerSettingsScreen->a = SmpButton_CreateListWidget(EU_ID(100, 104), EU_ID(101, 105));
#endif
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_classicControlLabel);
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_arcadeControlLabel);
    SmpButton_AppendListText(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), s_pcControlLabel);
#else
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_classicControlLabel);
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_arcadeControlLabel);
    SmpButton_AppendListText(g_playerSettingsScreen->a, s_pcControlLabel);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, GUEST_GET(g_matchOptionsCursorLabelThirdByLanguage[settings[1409]], char *));
#else
#line 248
    SmpButton_AppendListText(g_playerSettingsScreen->a, g_matchOptionsCursorLabelThirdByLanguage[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, GUEST_GET(g_alternateSettingsModeLabels[settings[1409]], char *));
#else
#line 249
    SmpButton_AppendListText(g_playerSettingsScreen->a, g_alternateSettingsModeLabels[settings[1409]]);
#endif
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b = SmpButton_CreateListWidget(EU_ID(97, 101), EU_ID(99, 102));
#else
#line 251
    g_playerSettingsScreen->b = SmpButton_CreateListWidget(EU_ID(97, 101), EU_ID(99, 102));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, GUEST_GET(g_optionsFirstChoiceLabels[settings[1409]], char *));
#else
#line 252
    SmpButton_AppendListText(g_playerSettingsScreen->b, g_optionsFirstChoiceLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, GUEST_GET(g_alternateSettingsControlLabels[settings[1409]], char *));
#else
#line 253
    SmpButton_AppendListText(g_playerSettingsScreen->b, g_alternateSettingsControlLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->c = SmpSlider_CreateSliderWidget(EU_ID(102, 106), EU_ID(103, 107), 248);
#else
#line 254
    g_playerSettingsScreen->c = SmpSlider_CreateSliderWidget(EU_ID(102, 106), EU_ID(103, 107), 248);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->d = SmpSlider_CreateSliderWidget(EU_ID(106, 110), EU_ID(107, 111), 248);
#else
#line 255
    g_playerSettingsScreen->d = SmpSlider_CreateSliderWidget(EU_ID(106, 110), EU_ID(107, 111), 248);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e = SmpButton_CreateListWidget(EU_ID(104, 108), EU_ID(105, 109));
#else
#line 256
    g_playerSettingsScreen->e = SmpButton_CreateListWidget(EU_ID(104, 108), EU_ID(105, 109));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, GUEST_GET(g_alternateSettingsHandLabels[settings[1409]], char *));
#else
#line 257
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_alternateSettingsHandLabels[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, GUEST_GET(g_alternateSettingsFinalChoiceLabelsEu[settings[1409]], char *));
#else
#line 258
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_alternateSettingsFinalChoiceLabelsEu[settings[1409]]);
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, GUEST_GET(g_alternateSettingsFinalChoiceLabelsEuX[settings[1409]], char *));
#else
#line 259
    SmpButton_AppendListText(g_playerSettingsScreen->e, g_alternateSettingsFinalChoiceLabelsEuX[settings[1409]]);
#endif
    SmpButton_WrapButtonWidget(EU_ID(96, 100));
#if RAGE_NATIVE_SETTINGS
    ST[1] = 0;
    if (!control_settings_overlay(root))
        ST[1] = SmpFlicker_CreateFlickerWidget(EU_ID(93, 97), 110);
#else
    ST[1] = SmpFlicker_CreateFlickerWidget(EU_ID(93, 97), 110);
#endif
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[9] = 3;
#else
#line 268
    ((s32 *)g_playerSettingsScreen)[9] = 3;
#endif
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[8] = -1;
#else
#line 269
    ((s32 *)g_playerSettingsScreen)[8] = -1;
#endif
    ST[11] = Node_FindWidgetByResourceId(root, EU_ID(95, 99));
#if __SIZEOF_POINTER__ > 4
    ((s32 *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[10] = 0;
#else
#line 271
    ((s32 *)g_playerSettingsScreen)[10] = 0;
#endif
    Player_SelectPlayerSettingsEntry(0);
    return 0;
}
#undef ST
#undef EU_ID
#endif

/* Stores entryIndex into its own g_playerSettingsSlotByteBase entry and pushes the five settings of slot entryIndex of the g_profileSlotSettingsByte7B table into the objects g_playerSettingsScreen holds through SmpButton_SelectListEntry_PlayerInitplayersettingsscreen and SmpSlider_SetSliderItem. */


#if !RAGE_NATIVE_SETTINGS
#line 110
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsScreen;
#else
#line 291
#undef g_playerSettingsScreen
extern GUEST_PTR_FIELD(void *) g_playerSettingsScreen;
#define g_playerSettingsScreen STORAGE_VIEW(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)
#endif
extern s8 g_profileSlotSettingsByte7B[];
extern void SmpButton_SelectListEntry(void *, s32);
extern void SmpSlider_SetSliderItem(void *, s32);
#if RAGE_NATIVE_SETTINGS
extern s32 SmpButton_GetListSelection(void *);

s32 Player_RefreshControlLookSpring(void) {
#if __SIZEOF_POINTER__ > 4
    void *a = GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *);
    void *b = GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, void *);
    s32 pc = SmpButton_GetListSelection(a) == 2;
    if (pc && SmpButton_GetListSelection(b) != 0) {
        SmpButton_SelectListEntry(b, 0);
    }
    Widget_SetWidgetFlag100(b, pc);
    ((WidgetLayout *)b)->alpha = pc ? 128 : 255;
    return pc;
#else
    s32 pc = SmpButton_GetListSelection(g_playerSettingsScreen->a) == 2;
    if (pc && SmpButton_GetListSelection(g_playerSettingsScreen->b) != 0) {
        SmpButton_SelectListEntry(g_playerSettingsScreen->b, 0);
    }
    Widget_SetWidgetFlag100(g_playerSettingsScreen->b, pc);
    ((WidgetLayout *)g_playerSettingsScreen->b)->alpha = pc ? 128 : 255;
    return pc;
#endif
}

void *Player_ControlSettingsFade(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(((N64cGuestPtr *)GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *))[0], void *);
#else
    return ((void **)g_playerSettingsScreen)[0];
#endif
}
#endif

#if !RAGE_NATIVE_SETTINGS
#line 115
#endif
void Player_SelectPlayerSettingsEntry(s32 entryIndex) {
    u8 *slot = &g_gameSettings.playerSettings[entryIndex].slot;

#if RAGE_NATIVE_SETTINGS
    Port_ShowProfileScheme(&g_profileSlotSettingsByte7B[entryIndex * 400], &g_profileSlotSettingsByte7D[entryIndex * 400], entryIndex);
#endif
    *slot = entryIndex;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *), g_profileSlotSettingsByte7B[entryIndex * 400]);
#else
#line 123
    SmpButton_SelectListEntry(g_playerSettingsScreen->a, g_profileSlotSettingsByte7B[entryIndex * 400]);
#endif
#line 124
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, void *), g_profileSlotSettingsByte7D[entryIndex * 400]);
#else
#line 124
    SmpButton_SelectListEntry(g_playerSettingsScreen->b, g_profileSlotSettingsByte7D[entryIndex * 400]);
#endif
#line 125
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetSliderItem(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->c, void *), g_profileSlotSettingsByte79[entryIndex * 400]);
#else
#line 125
    SmpSlider_SetSliderItem(g_playerSettingsScreen->c, g_profileSlotSettingsByte79[entryIndex * 400]);
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetSliderItem(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->d, void *), g_profileSlotSettingsByte7A[entryIndex * 400]);
#else
#line 126
    SmpSlider_SetSliderItem(g_playerSettingsScreen->d, g_profileSlotSettingsByte7A[entryIndex * 400]);
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, void *), g_profileSlotSettingsByte82[entryIndex * 400]);
#else
#line 127
    SmpButton_SelectListEntry(g_playerSettingsScreen->e, g_profileSlotSettingsByte82[entryIndex * 400]);
#endif
#line 128
#if RAGE_NATIVE_SETTINGS
    Player_RefreshControlLookSpring();
#endif
#if !RAGE_NATIVE_SETTINGS
#line 124
#endif
}

/* Reads five settings from the objects g_playerSettingsScreen holds through SmpButton_GetListSelection and SmpSlider_GetSliderItem into slot entryIndex of the g_profileSlotSettingsByte7B table and copies them into the matching bytes of the entryIndex entry of g_playerSettings_Achieve. */


extern u8 g_playerSettings[];
extern s32 SmpButton_GetListSelection(void *);
extern s32 SmpSlider_GetSliderItem(void *);

void Player_StorePlayerSettingsEntry(s32 entryIndex) {
    u8 *config;

#if RAGE_NATIVE_SETTINGS
    Player_RefreshControlLookSpring();
#endif
#if !RAGE_NATIVE_SETTINGS
#line 136
#endif
    config = g_playerSettings + entryIndex * sizeof(Shared_PlayerSettingsRecord);
#if __SIZEOF_POINTER__ > 4
    g_profileSlotSettingsByte7B[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->a, void *));
#else
#line 138
    g_profileSlotSettingsByte7B[entryIndex * 400] = SmpButton_GetListSelection(g_playerSettingsScreen->a);
#endif
#line 139
    do {
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte7D[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->b, void *));
#else
#line 140
        g_profileSlotSettingsByte7D[entryIndex * 400] = SmpButton_GetListSelection(g_playerSettingsScreen->b);
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte79[entryIndex * 400] = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->c, void *));
#else
#line 141
        g_profileSlotSettingsByte79[entryIndex * 400] = SmpSlider_GetSliderItem(g_playerSettingsScreen->c);
#endif
#line 142
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte7A[entryIndex * 400] = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->d, void *));
#else
#line 142
        g_profileSlotSettingsByte7A[entryIndex * 400] = SmpSlider_GetSliderItem(g_playerSettingsScreen->d);
#endif
#line 143
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte82[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct StateMenuSelectPlayerSettingsEntry *)->e, void *));
#else
#line 143
        g_profileSlotSettingsByte82[entryIndex * 400] = SmpButton_GetListSelection(g_playerSettingsScreen->e);
#endif
#line 144
    } while (0);
    config[123] = g_profileSlotSettingsByte7B[entryIndex * 400];
    config[125] = g_profileSlotSettingsByte7D[entryIndex * 400];
    config[121] = g_profileSlotSettingsByte79[entryIndex * 400];
    config[122] = g_profileSlotSettingsByte7A[entryIndex * 400];
    config[130] = g_profileSlotSettingsByte82[entryIndex * 400];
#if RAGE_NATIVE_SETTINGS
    Port_StoreProfileScheme(entryIndex, g_profileSlotSettingsByte7B[entryIndex * 400]);
#endif
}
