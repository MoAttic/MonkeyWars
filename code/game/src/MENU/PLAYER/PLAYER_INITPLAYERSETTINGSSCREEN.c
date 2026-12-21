#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "MENU/PLAYER_INITPLAYERSETTINGSSCREEN.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "PORT/CONTROL_SCHEME.H"
#include "input/in_look.h"
static char s_classicControlLabel[] = "CLASSIC";
static char s_arcadeControlLabel[] = "ARCADE";
static char s_pcControlLabel[] = "MODERN";
extern void Widget_SetWidgetFlag100(void *, s32);
static int control_settings_overlay(const void *root) {
    return ((const WidgetLayout *)root)->flags & 0x1000;
}

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#if defined(VERSION_DE)
#define PLAYER_SETTINGS_ID(id) ((id) - 2)
#else
#define PLAYER_SETTINGS_ID(id) (id)
#endif
extern void *g_playerSettingsScreen;
extern void *g_matchOptionsCursorLabelThird[1];
extern void *g_playerSettingsPrimaryListLabels[1];
extern void *g_toggleListClearLabel[1];
extern void *g_toggleListSetLabel[1];
extern void *g_playerSettingsSecondaryListLabels[1];
extern void *g_playerSettingsFirstChoiceText[1];
extern void *g_playerSettingsSecondChoiceText[1];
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
    ((g_playerSettingsScreen) = ((struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100)));
    ((((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[0]) = (void *)(0));
    if (!control_settings_overlay(root))
        ((((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[0]) = (SmpFade_CreateFadeWidget(PLAYER_SETTINGS_ID(91), PLAYER_SETTINGS_ID(92))));
    SmpButton_WrapButtonWidget(PLAYER_SETTINGS_ID(94));
    ((((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a) = (SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(100), PLAYER_SETTINGS_ID(101))));
#line 37
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_classicControlLabel);
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_arcadeControlLabel);
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_pcControlLabel);
    ((((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b) = (SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(97), PLAYER_SETTINGS_ID(99))));
#line 40
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b)), ((char *)(g_toggleListClearLabel[0])));
#line 41
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b)), ((char *)(g_toggleListSetLabel[0])));
#line 42
    ((((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->c) = (SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(102), PLAYER_SETTINGS_ID(103), 248)));
#line 43
    ((((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->d) = (SmpSlider_CreateSliderWidget(PLAYER_SETTINGS_ID(106), PLAYER_SETTINGS_ID(107), 248)));
#line 44
    ((((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e) = (SmpButton_CreateListWidget(PLAYER_SETTINGS_ID(104), PLAYER_SETTINGS_ID(105))));
#line 45
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e)), ((char *)(g_playerSettingsSecondaryListLabels[0])));
#line 46
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e)), ((char *)(g_playerSettingsFirstChoiceText[0])));
#line 47
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e)), ((char *)(g_playerSettingsSecondChoiceText[0])));
#line 48
    SmpButton_WrapButtonWidget(PLAYER_SETTINGS_ID(96));
    ((((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[1]) = (void *)(0));
    if (!control_settings_overlay(root))
        ((((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[1]) = (SmpFlicker_CreateFlickerWidget(PLAYER_SETTINGS_ID(93), 110)));
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[9] = 3;
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[8] = -1;
    ((((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[11]) = (Node_FindWidgetByResourceId(root, PLAYER_SETTINGS_ID(95))));
#line 53
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[10] = 0;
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
extern void *g_playerSettingsScreen;
extern void *g_matchOptionsCursorLabelThirdByLanguage[], *g_alternateSettingsModeLabels[], *g_optionsFirstChoiceLabels[], *g_alternateSettingsControlLabels[], *g_alternateSettingsHandLabels[], *g_alternateSettingsFinalChoiceLabelsEu[], *g_alternateSettingsFinalChoiceLabelsEuX[];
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
    ((g_playerSettingsScreen) = ((struct StateMenuSelectPlayerSettingsEntry *)Cache_AllocateMemory(100)));
    ST[0] = 0;
    if (!control_settings_overlay(root))
        ST[0] = SmpFade_CreateFadeWidget(EU_ID(91, 95), EU_ID(92, 96));
    SmpButton_WrapButtonWidget(EU_ID(94, 98));
    ((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a = SmpButton_CreateListWidget(EU_ID(100, 104), EU_ID(101, 105));
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_classicControlLabel);
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_arcadeControlLabel);
    SmpButton_AppendListText(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), s_pcControlLabel);
    ((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b = SmpButton_CreateListWidget(EU_ID(97, 101), EU_ID(99, 102));
    SmpButton_AppendListText(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b, ((char *)(g_optionsFirstChoiceLabels[settings[1409]])));
    SmpButton_AppendListText(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b, ((char *)(g_alternateSettingsControlLabels[settings[1409]])));
    ((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->c = SmpSlider_CreateSliderWidget(EU_ID(102, 106), EU_ID(103, 107), 248);
    ((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->d = SmpSlider_CreateSliderWidget(EU_ID(106, 110), EU_ID(107, 111), 248);
    ((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e = SmpButton_CreateListWidget(EU_ID(104, 108), EU_ID(105, 109));
    SmpButton_AppendListText(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e, ((char *)(g_alternateSettingsHandLabels[settings[1409]])));
    SmpButton_AppendListText(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e, ((char *)(g_alternateSettingsFinalChoiceLabelsEu[settings[1409]])));
    SmpButton_AppendListText(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e, ((char *)(g_alternateSettingsFinalChoiceLabelsEuX[settings[1409]])));
    SmpButton_WrapButtonWidget(EU_ID(96, 100));
    ST[1] = 0;
    if (!control_settings_overlay(root))
        ST[1] = SmpFlicker_CreateFlickerWidget(EU_ID(93, 97), 110);
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[9] = 3;
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[8] = -1;
    ST[11] = Node_FindWidgetByResourceId(root, EU_ID(95, 99));
    ((s32 *)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[10] = 0;
    Player_SelectPlayerSettingsEntry(0);
    return 0;
}
#undef ST
#undef EU_ID
#endif

/* Stores entryIndex into its own g_playerSettingsSlotByteBase entry and pushes the five settings of slot entryIndex of the g_profileSlotSettingsByte7B table into the objects g_playerSettingsScreen holds through SmpButton_SelectListEntry_PlayerInitplayersettingsscreen and SmpSlider_SetSliderItem. */


extern void *g_playerSettingsScreen;

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7B ((s8 *)(ProfileStorage() + 0x189))

extern void SmpButton_SelectListEntry(void *, s32);
extern void SmpSlider_SetSliderItem(void *, s32);
extern s32 SmpButton_GetListSelection(void *);

s32 Player_RefreshControlLookSpring(void) {
    void *a = ((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a));
    void *b = ((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b));
    void *e = ((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e));
    s32 native_modern = mwui_control_scheme() >= 0;
    s32 pc = native_modern || SmpButton_GetListSelection(a) == 2;
    if (native_modern && SmpButton_GetListSelection(a) != 2) {
        SmpButton_SelectListEntry(a, 2);
    }
    Widget_SetWidgetFlag100(a, native_modern);
    ((WidgetLayout *)a)->alpha = native_modern ? 128 : 255;
    if (pc && SmpButton_GetListSelection(b) != 0) {
        SmpButton_SelectListEntry(b, 0);
    }
    Widget_SetWidgetFlag100(b, pc);
    ((WidgetLayout *)b)->alpha = pc ? 128 : 255;
    if (native_modern && SmpButton_GetListSelection(e) != 0) {
        SmpButton_SelectListEntry(e, 0);
    }
    Widget_SetWidgetFlag100(e, native_modern);
    ((WidgetLayout *)e)->alpha = native_modern ? 128 : 255;
    return pc;
}

void *Player_ControlSettingsFade(void) {
    return ((void *)(((void **)((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen)))[0]));
}

void Player_SelectPlayerSettingsEntry(s32 entryIndex) {
    u8 *slot = &g_gameSettings.playerSettings[entryIndex].slot;

    Port_ShowProfileScheme(&g_profileSlotSettingsByte7B[entryIndex * 400], &g_profileSlotSettingsByte7D[entryIndex * 400], entryIndex);
    *slot = entryIndex;
    SmpButton_SelectListEntry(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)), g_profileSlotSettingsByte7B[entryIndex * 400]);
#line 124
    SmpButton_SelectListEntry(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b)), g_profileSlotSettingsByte7D[entryIndex * 400]);
#line 125
    SmpSlider_SetSliderItem(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->c)), g_profileSlotSettingsByte79[entryIndex * 400]);
#line 126
    SmpSlider_SetSliderItem(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->d)), g_profileSlotSettingsByte7A[entryIndex * 400]);
#line 127
    SmpButton_SelectListEntry(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e)), g_profileSlotSettingsByte82[entryIndex * 400]);
#line 128
    Player_RefreshControlLookSpring();
}

/* Reads five settings from the objects g_playerSettingsScreen holds through SmpButton_GetListSelection and SmpSlider_GetSliderItem into slot entryIndex of the g_profileSlotSettingsByte7B table and copies them into the matching bytes of the entryIndex entry of g_playerSettings_Achieve. */


extern u8 g_playerSettings[];
extern s32 SmpButton_GetListSelection(void *);
extern s32 SmpSlider_GetSliderItem(void *);

void Player_StorePlayerSettingsEntry(s32 entryIndex) {
    u8 *config;

    Player_RefreshControlLookSpring();
    config = g_playerSettings + entryIndex * sizeof(Shared_PlayerSettingsRecord);
    g_profileSlotSettingsByte7B[entryIndex * 400] = SmpButton_GetListSelection(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->a)));
#line 139
    do {
        g_profileSlotSettingsByte7D[entryIndex * 400] = SmpButton_GetListSelection(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->b)));
#line 141
        g_profileSlotSettingsByte79[entryIndex * 400] = SmpSlider_GetSliderItem(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->c)));
#line 142
        g_profileSlotSettingsByte7A[entryIndex * 400] = SmpSlider_GetSliderItem(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->d)));
#line 143
        g_profileSlotSettingsByte82[entryIndex * 400] = SmpButton_GetListSelection(((void *)(((struct StateMenuSelectPlayerSettingsEntry *)(g_playerSettingsScreen))->e)));
#line 144
    } while (0);
    if (mwui_control_scheme() >= 0) {
        g_profileSlotSettingsByte7B[entryIndex * 400] = PC_CONTROL_SCHEME;
        g_profileSlotSettingsByte7D[entryIndex * 400] = 0;
        g_profileSlotSettingsByte82[entryIndex * 400] = 0;
    }
    config[123] = g_profileSlotSettingsByte7B[entryIndex * 400];
    config[125] = g_profileSlotSettingsByte7D[entryIndex * 400];
    config[121] = g_profileSlotSettingsByte79[entryIndex * 400];
    config[122] = g_profileSlotSettingsByte7A[entryIndex * 400];
    config[130] = g_profileSlotSettingsByte82[entryIndex * 400];
    Port_StoreProfileScheme(entryIndex, g_profileSlotSettingsByte7B[entryIndex * 400]);
}
