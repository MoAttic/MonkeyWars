#include "PORT/STORAGE_VIEW.H"
extern char *Match_UpdateRankText(int);
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/MATCH_GETRESULTTEXT.H"
#include "COMMON/PLAYERPROFILES.H"
#include "RESMGR/X_PLUS.H"

const float g_resultPreviewTransformConstants[6] = {
    0.3f, 0.009f, 3.0f, -5.0f,
    -1e+02f, -3e+01f,
};

#include "COMMON/MENU_TEXT.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "FRONTEND/RESULTS_SETUP_TEXT.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "ACHIEVE/MODELPREVIEWSCREEN.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_currentStagePreset;
#else
#line 33
extern GUEST_PTR_FIELD(void *) g_currentStagePreset;
#define g_currentStagePreset STORAGE_VIEW(g_currentStagePreset, Active *)
#endif
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
#if !defined(VERSION_EU) && !defined(VERSION_EU_X)
extern f32 g_resultTimeToSeconds;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultCharacterUnlockFormat, g_resultUnavailableText, g_resultPreviouslyCompletedText, g_resultModeHeadingText, g_resultTrialModeText, g_resultChallengeModeText, g_resultCampaignCompleteText, g_resultTrialsCompleteText;
#else
#line 38
extern char *g_resultCharacterUnlockFormat, *g_resultUnavailableText, *g_resultPreviouslyCompletedText, *g_resultModeHeadingText, *g_resultTrialModeText, *g_resultChallengeModeText, *g_resultCampaignCompleteText, *g_resultTrialsCompleteText;
#endif
extern void Frontend_InitMenuImage(void *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(void *);
extern void CPlayerPreview_ResetSelectionMessageState(void);
extern void Achieve_MarkLevelPlayed(s32);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);
extern s32 Match_ApplyLevelCompletionReward(s32);
extern s32 Achieve_AwardCharacterCompletionUnlock(s32);
extern s32 Key_FindKeyIndex(s32);
extern int XStdio_FormatBuffer(void *, const char *, ...);
extern void XPlus_CopyString(char *, char *);
extern void Widget_SetWidgetFlag100(MenuWidget *, s32);
extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);
extern char *XPlus_UppercaseString(char *);
extern void Achieve_UpdatePlayerPreviewStats(void);
extern void Achieve_ConfigureResultModelPreview(void);
/* Opens the level results screen: allocates the preview state, records the finished level for the winning
   player, unlocks the level-end achievements and fills the level name and status lines. */
static inline Shared_Game *Results_CurrentGame(void) { return &g_gameSettings; }
s32 Achieve_CreateResultsScreen(MenuWidget *menu) {
    char levelName[64];
    MenuWidget *item;
    Active *preset;
    SlotSelectionPlayerConfig *config;
    Shared_Game *game;
    CGameStatus *counters;
    s32 achievement;
    s32 time;
    s32 slot;
    s32 character;
    Shared_Game *nameGame;
    s32 *level;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_resultsModelPreviewScreen, (ModelPreviewScreen *)Cache_AllocateMemory(sizeof(ModelPreviewScreen)));
#else
#line 73
    g_resultsModelPreviewScreen = (ModelPreviewScreen *)Cache_AllocateMemory(sizeof(ModelPreviewScreen));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, menu);
#else
#line 69
    g_resultsModelPreviewScreen->window = menu;
#endif
#line 70
    Widget_SetWidgetFlag08(menu, 0);
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *), 103, 0, 0, 0);
#else
#line 71
    Frontend_InitMenuImage(g_resultsModelPreviewScreen, 103, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *));
#else
#line 72
    Frontend_StartMenuImageTransition(g_resultsModelPreviewScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->cursor = 1;
#else
#line 73
    g_resultsModelPreviewScreen->cursor = 1;
#endif
    Node_FindWidgetByResourceId(menu, 619 + PREVIEW_ID_SHIFT)->alpha = 110;
    Node_FindWidgetByResourceId(menu, 624 + PREVIEW_ID_SHIFT)->alpha = 20;
    Node_FindWidgetByResourceId(menu, 621 + PREVIEW_ID_SHIFT)->alpha = 20;
    Node_FindWidgetByResourceId(menu, 640 + PREVIEW_ID_SHIFT)->alpha = 25;
    config = g_playerSettings;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player = 0;
#else
#line 79
    g_resultsModelPreviewScreen->player = 0;
#endif
    for (i = 0; i < 4; i++) {
        if (config[i].active == 1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player = i;
#else
#line 82
            g_resultsModelPreviewScreen->player = i;
#endif
            break;
        }
    }
    CPlayerPreview_ResetSelectionMessageState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->badge = -1;
#else
#line 87
    g_resultsModelPreviewScreen->badge = -1;
#endif
    game = &g_gameSettings;
    switch (game->controllerMode) {
    case 1:
        if (game->humanWon == 1) {
#if __SIZEOF_POINTER__ > 4
            Achieve_MarkLevelPlayed(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 92
            Achieve_MarkLevelPlayed(g_resultsModelPreviewScreen->player);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[0].model = -1;
#else
#line 93
            g_resultsModelPreviewScreen->rows[0].model = -1;
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_currentStagePreset, Active *)->recorded != 0) {
#else
#line 94
            if (g_currentStagePreset->recorded != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                slot = g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].slot;
#else
#line 95
                slot = g_localPlayerProfiles[g_resultsModelPreviewScreen->player].slot;
#endif
#if __SIZEOF_POINTER__ > 4
                if (Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].slotLevels[slot], g_selectedLevelId) == 1) {
#else
#line 96
                if (Defs_TestBit(g_localPlayerProfiles[g_resultsModelPreviewScreen->player].slotLevels[slot], g_selectedLevelId) == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 638 + PREVIEW_ID_SHIFT);
#else
#line 97
                    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 638 + PREVIEW_ID_SHIFT);
#endif
#line 98
                    Widget_SetWidgetFlag08(item, 1);
                    item->alpha = 175;
#if __SIZEOF_POINTER__ > 4
                    item->text = RW_LOCALIZED_TEXT(g_resultPreviouslyCompletedText, g_resultPreviouslyCompletedTranslations, g_resultPreviouslyCompletedTranslations, Results_CurrentGame()->language);
#else
#line 100
                    item->text = RW_LOCALIZED_TEXT(g_resultPreviouslyCompletedText, g_resultPreviouslyCompletedTranslations, g_resultPreviouslyCompletedTranslations, Results_CurrentGame()->language);
#endif
#line 101
                    goto done;
                }
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[0].model = Match_ApplyLevelCompletionReward(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 104
            g_resultsModelPreviewScreen->rows[0].model = Match_ApplyLevelCompletionReward(g_resultsModelPreviewScreen->player);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[0].image = GUEST_WORD(s32, Match_GetResultText(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[0].model));
#else
#line 105
            g_resultsModelPreviewScreen->rows[0].image = GUEST_WORD(int, Match_GetResultText(g_resultsModelPreviewScreen->rows[0].model));
#endif
#line 106
done:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->badge = -1;
#else
#line 107
            g_resultsModelPreviewScreen->badge = -1;
#endif
            switch (g_selectedLevelId) {
            case 4:
                achievement = 45;
                break;
            case 9:
                achievement = 46;
                break;
            case 22:
                achievement = 47;
                break;
            case 35:
                achievement = 48;
                break;
            default:
                achievement = -1;
                break;
            }
#if __SIZEOF_POINTER__ > 4
            if (achievement != -1 && Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].achievementFlags, achievement) == 0) {
#else
#line 125
            if (achievement != -1 && Defs_TestBit(g_localPlayerProfiles[g_resultsModelPreviewScreen->player].achievementFlags, achievement) == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                Defs_SetBitValue(g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].achievementFlags, achievement, 1);
#else
#line 126
                Defs_SetBitValue(g_localPlayerProfiles[g_resultsModelPreviewScreen->player].achievementFlags, achievement, 1);
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->badge = achievement;
#else
#line 127
                g_resultsModelPreviewScreen->badge = achievement;
#endif
#if __SIZEOF_POINTER__ > 4
                Achieve_UpdateUnlockTiers(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 128
                Achieve_UpdateUnlockTiers(g_resultsModelPreviewScreen->player);
#endif
            }
#if __SIZEOF_POINTER__ > 4
            if (g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].count >= 18) {
#else
#line 130
            if (g_localPlayerProfiles[g_resultsModelPreviewScreen->player].count >= 18) {
#endif
#if __SIZEOF_POINTER__ > 4
                Defs_SetBitValue(&g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].groupFlags, 1, 1);
#else
#line 131
                Defs_SetBitValue(&g_localPlayerProfiles[g_resultsModelPreviewScreen->player].groupFlags, 1, 1);
#endif
            }
#if __SIZEOF_POINTER__ > 4
            if (g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].count >= 36) {
#else
#line 133
            if (g_localPlayerProfiles[g_resultsModelPreviewScreen->player].count >= 36) {
#endif
#if __SIZEOF_POINTER__ > 4
                Defs_SetBitValue(&g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].groupFlags, 2, 1);
#else
#line 134
                Defs_SetBitValue(&g_localPlayerProfiles[g_resultsModelPreviewScreen->player].groupFlags, 2, 1);
#endif
            }
            if (g_selectedLevelId >= 35) {
#if __SIZEOF_POINTER__ > 4
                Defs_SetBitValue(g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].kindFlags, g_playerSettings[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].kind, 1);
#else
#line 137
                Defs_SetBitValue(g_localPlayerProfiles[g_resultsModelPreviewScreen->player].kindFlags, g_playerSettings[g_resultsModelPreviewScreen->player].kind, 1);
#endif
#if __SIZEOF_POINTER__ > 4
                XPlus_FillMemory(g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].levelFlags[0], 0, 5);
#else
#line 138
                XPlus_FillMemory(g_localPlayerProfiles[g_resultsModelPreviewScreen->player].levelFlags[0], 0, 5);
#endif
#if __SIZEOF_POINTER__ > 4
                character = Achieve_AwardCharacterCompletionUnlock(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 139
                character = Achieve_AwardCharacterCompletionUnlock(g_resultsModelPreviewScreen->player);
#endif
                nameGame = Results_CurrentGame();
                if (character >= 0) {
                    character = Key_FindKeyIndex(character);
#if __SIZEOF_POINTER__ > 4
                    XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText,
                                        GUEST_GET(RW_LOCALIZED_TEXT(g_resultCharacterUnlockFormat, g_resultCharacterUnlockTranslations, g_resultCharacterUnlockTranslations, nameGame->language), char *),
                                        GUEST_GET(RW_LOCALIZED_TEXT(GUEST_GET(g_resultCharacterHeadings[character].name, struct ResultsHeadingName *)[0], GUEST_GET(g_resultCharacterHeadingTranslations[character].name, struct ResultsHeadingName *), GUEST_GET(g_resultCharacterHeadingTranslations[character].name, struct ResultsHeadingName *), nameGame->language).text, char *));
#else
#line 143
                    XStdio_FormatBuffer(g_resultsModelPreviewScreen->resultText, RW_LOCALIZED_TEXT(g_resultCharacterUnlockFormat, g_resultCharacterUnlockTranslations, g_resultCharacterUnlockTranslations, nameGame->language), RW_LOCALIZED_TEXT(g_resultCharacterHeadings[character].name[0], g_resultCharacterHeadingTranslations[character].name, g_resultCharacterHeadingTranslations[character].name, nameGame->language));
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
                    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 144
                    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 145
                    item->alpha = 175;
                    Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText);
#else
#line 147
                    item->text = g_resultsModelPreviewScreen->resultText;
#endif
#line 148
                }
            }
        } else {
            nameGame = Results_CurrentGame();
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyString(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText, resultsUnavailable(nameGame));
#else
#line 152
            XPlus_CopyString(g_resultsModelPreviewScreen->resultText, resultsUnavailable(nameGame));
#endif
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 153
            item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 154
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText);
#else
#line 156
            item->text = g_resultsModelPreviewScreen->resultText;
#endif
#line 157
        }
        break;
    case 3:
        counters = &game->counters;
        if (counters->humanWon == 1) {
#if __SIZEOF_POINTER__ > 4
            Achieve_MarkLevelPlayed(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 162
            Achieve_MarkLevelPlayed(g_resultsModelPreviewScreen->player);
#endif
            level = &g_selectedLevelId;
            preset = Achieve_CopyPreset(*level, 3, 0);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            time = counters->timeLimit * 0.06666667f;
#else
            time = counters->timeLimit * g_resultTimeToSeconds;
#endif
#if __SIZEOF_POINTER__ > 4
            if (g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].times[*level] == 0) {
#else
#line 170
            if (g_localPlayerProfiles[g_resultsModelPreviewScreen->player].times[*level] == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].times[*level] = preset->time - time;
#else
#line 171
                g_localPlayerProfiles[g_resultsModelPreviewScreen->player].times[*level] = preset->time - time;
#endif
#if __SIZEOF_POINTER__ > 4
            } else if (preset->time - time < g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].times[*level]) {
#else
#line 172
            } else if (preset->time - time < g_localPlayerProfiles[g_resultsModelPreviewScreen->player].times[*level]) {
#endif
#if __SIZEOF_POINTER__ > 4
                g_localPlayerProfiles[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player].times[*level] = preset->time - time;
#else
#line 173
                g_localPlayerProfiles[g_resultsModelPreviewScreen->player].times[*level] = preset->time - time;
#endif
            }
            if (g_selectedLevelId == 35) {
#if __SIZEOF_POINTER__ > 4
                item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 176
                item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 177
                item->alpha = 175;
                Widget_SetWidgetFlag08(item, 1);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
                item->text = RW_LOCALIZED_TEXT(GUEST_GET(g_resultTrialsCompleteText, char *), g_resultTrialsCompleteTranslations, g_resultTrialsCompleteTranslations, g_languageIndex);
#else
#line 180
                item->text = RW_LOCALIZED_TEXT(g_resultTrialsCompleteText, g_resultTrialsCompleteTranslations, g_resultTrialsCompleteTranslations, g_languageIndex);
#endif
#else
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(item->text, GUEST_GET(g_resultTrialsCompleteText, char *));
#else
#line 182
                item->text = g_resultTrialsCompleteText;
#endif
#line 183
#endif
            }
        } else {
            nameGame = Results_CurrentGame();
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyString(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText, resultsUnavailable(nameGame));
#else
#line 187
            XPlus_CopyString(g_resultsModelPreviewScreen->resultText, resultsUnavailable(nameGame));
#endif
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 188
            item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 189
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText);
#else
#line 191
            item->text = g_resultsModelPreviewScreen->resultText;
#endif
#line 192
        }
        break;
    case 4:
        if (game->humanWon == 1) {
#if __SIZEOF_POINTER__ > 4
            Achieve_MarkLevelPlayed(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player);
#else
#line 196
            Achieve_MarkLevelPlayed(g_resultsModelPreviewScreen->player);
#endif
            if (g_selectedLevelId == 35) {
#if __SIZEOF_POINTER__ > 4
                item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 198
                item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 199
                item->alpha = 175;
                Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
                item->text = RW_LOCALIZED_TEXT(g_resultCampaignCompleteText, g_resultCampaignCompleteTranslations, g_resultCampaignCompleteTranslations, Results_CurrentGame()->language);
#else
#line 201
                item->text = RW_LOCALIZED_TEXT(g_resultCampaignCompleteText, g_resultCampaignCompleteTranslations, g_resultCampaignCompleteTranslations, Results_CurrentGame()->language);
#endif
#line 202
            }
        } else {
            nameGame = Results_CurrentGame();
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyString(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText, resultsUnavailable(nameGame));
#else
#line 205
            XPlus_CopyString(g_resultsModelPreviewScreen->resultText, resultsUnavailable(nameGame));
#endif
#if __SIZEOF_POINTER__ > 4
            item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 639 + PREVIEW_ID_SHIFT);
#else
#line 206
            item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 639 + PREVIEW_ID_SHIFT);
#endif
#line 207
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->resultText);
#else
#line 209
            item->text = g_resultsModelPreviewScreen->resultText;
#endif
#line 210
        }
        break;
    }
    Achieve_UpdatePlayerPreviewStats();
    Achieve_ConfigureResultModelPreview();
    SmpButton_WrapButtonWidget(622 + PREVIEW_ID_SHIFT);
    SmpButton_WrapButtonWidget(623 + PREVIEW_ID_SHIFT);
    SmpButton_WrapButtonWidget(627 + PREVIEW_ID_SHIFT);
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(menu, 623 + PREVIEW_ID_SHIFT), 1);
    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0 && g_localPlayerProfiles[i].fresh == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(menu, 623 + PREVIEW_ID_SHIFT), 0);
            break;
        }
    }
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 625 + PREVIEW_ID_SHIFT)->text = RW_LOCALIZED_TEXT(g_resultModeHeadingText, g_resultModeHeadingTranslations, g_resultModeHeadingTranslations, Results_CurrentGame()->language);
#else
#line 225
    Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 625 + PREVIEW_ID_SHIFT)->text = RW_LOCALIZED_TEXT(g_resultModeHeadingText, g_resultModeHeadingTranslations, g_resultModeHeadingTranslations, Results_CurrentGame()->language);
#endif
#line 226
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), 626 + PREVIEW_ID_SHIFT);
#else
#line 226
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, 626 + PREVIEW_ID_SHIFT);
#endif
#line 227
    switch (g_currentResultMode.kind) {
    case 0:
#if __SIZEOF_POINTER__ > 4
        item->text = RW_LOCALIZED_TEXT(g_resultChallengeModeText, g_resultChallengeModeTranslations, g_resultChallengeModeTranslations, Results_CurrentGame()->language);
#else
#line 229
        item->text = RW_LOCALIZED_TEXT(g_resultChallengeModeText, g_resultChallengeModeTranslations, g_resultChallengeModeTranslations, Results_CurrentGame()->language);
#endif
#line 230
        break;
    case 1:
#if __SIZEOF_POINTER__ > 4
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, Results_CurrentGame()->language);
#else
#line 232
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, Results_CurrentGame()->language);
#endif
#line 233
        break;
    default:
#if __SIZEOF_POINTER__ > 4
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, g_languageIndex);
#else
#line 235
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, g_languageIndex);
#endif
#line 236
        break;
    }
    item = Node_FindWidgetByResourceId(menu, 620 + PREVIEW_ID_SHIFT);
    Scene_CopyLevelName(&g_world, g_selectedLevelId, levelName, 63);
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->nameText, XPlus_UppercaseString(levelName));
#else
#line 240
    XPlus_CopyString(g_resultsModelPreviewScreen->nameText, XPlus_UppercaseString(levelName));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->nameText);
#else
#line 241
    item->text = g_resultsModelPreviewScreen->nameText;
#endif
#line 242
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->item24, Node_FindWidgetByResourceId(menu, 628 + PREVIEW_ID_SHIFT));
#else
#line 242
    g_resultsModelPreviewScreen->item24 = Node_FindWidgetByResourceId(menu, 628 + PREVIEW_ID_SHIFT);
#endif
#line 243
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->ready = 1;
#else
#line 243
    g_resultsModelPreviewScreen->ready = 1;
#endif
    g_frontendScreenStatus.status[7] = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->started = 0;
#else
#line 245
    g_resultsModelPreviewScreen->started = 0;
#endif
    Tsmos_DeactivateControllerState();
    return 0;
}


#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "ACHIEVE/MODELPREVIEWSCREEN.H"
#include "COMMON/OBJECTRECAT28.H"
extern char g_resultPercentFormat[];

#if !defined(VERSION_US) && !defined(VERSION_US_REV1)
extern int XStdio_FormatBuffer(void *, const char *, ...);
#endif

#if defined(VERSION_DE)
extern char g_resultPreviewNumberFormatDe[];
#define PREVIEW_NUMBER_FORMAT g_resultPreviewNumberFormatDe
#elif defined(VERSION_US)
extern char g_resultPreviewNumberFormatUs[];
#define PREVIEW_NUMBER_FORMAT g_resultPreviewNumberFormatUs
#elif defined(VERSION_US_REV1)
extern char k_AchieveEncodedBytes[];
#define PREVIEW_NUMBER_FORMAT k_AchieveEncodedBytes
#elif defined(VERSION_EU)
extern char g_resultPreviewNumberFormatEu[];
#define PREVIEW_NUMBER_FORMAT g_resultPreviewNumberFormatEu
#elif defined(VERSION_EU_X)
extern char g_resultPreviewNumberFormatEuX[];
#define PREVIEW_NUMBER_FORMAT g_resultPreviewNumberFormatEuX
#endif

/* Fill the selected player's preview statistics and optional rank badge. */
void Achieve_UpdatePlayerPreviewStats(void) {
    MenuWidget *item, *lastItem;
    SlotSelectionPlayerConfig *record;
    s32 denominator;
    s32 player;
    s32 statIndex;
    s32 percent;

#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->player;
#else
#line 288
    player = g_resultsModelPreviewScreen->player;
#endif
    statIndex = player;
    record = &g_playerSettings[player];
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (629 + PREVIEW_ID_SHIFT));
#else
#line 291
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (629 + PREVIEW_ID_SHIFT));
#endif
#line 292
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 150;
    item->value = g_characterPortraitRecords[Key_FindKeyIndex((s32) record->kind)].portrait;
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (630 + PREVIEW_ID_SHIFT));
#else
#line 295
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (630 + PREVIEW_ID_SHIFT));
#endif
#line 296
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, g_localPlayerProfiles[player].name);
#else
#line 298
    item->text = g_localPlayerProfiles[player].name;
#endif
#line 299
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (631 + PREVIEW_ID_SHIFT));
#else
#line 299
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (631 + PREVIEW_ID_SHIFT));
#endif
#line 300
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 115;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, Match_UpdateRankText(player));
#else
#line 302
    item->text = Match_UpdateRankText(player);
#endif
#line 303
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (632 + PREVIEW_ID_SHIFT));
#else
#line 303
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (632 + PREVIEW_ID_SHIFT));
#endif
#line 304
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->killsText, PREVIEW_NUMBER_FORMAT, record->kills);
#else
#line 306
    XStdio_FormatBuffer(g_resultsModelPreviewScreen->killsText, PREVIEW_NUMBER_FORMAT, record->kills);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->killsText);
#else
#line 307
    item->text = g_resultsModelPreviewScreen->killsText;
#endif
#line 308
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (633 + PREVIEW_ID_SHIFT));
#else
#line 308
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (633 + PREVIEW_ID_SHIFT));
#endif
#line 309
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->scoreText, PREVIEW_NUMBER_FORMAT, record->score + record->total);
#else
#line 311
    XStdio_FormatBuffer(g_resultsModelPreviewScreen->scoreText, PREVIEW_NUMBER_FORMAT, record->score + record->total);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->scoreText);
#else
#line 312
    item->text = g_resultsModelPreviewScreen->scoreText;
#endif
#line 313
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (634 + PREVIEW_ID_SHIFT));
#else
#line 313
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (634 + PREVIEW_ID_SHIFT));
#endif
#line 314
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    denominator = g_playerCountedShots[statIndex];
    percent = 0;
    if (denominator > 0) {
        percent = (s32) (g_playerHitCounts[statIndex] * 100) / denominator;
    }
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->ratioText, g_resultPercentFormat, percent);
#else
#line 321
    XStdio_FormatBuffer(g_resultsModelPreviewScreen->ratioText, g_resultPercentFormat, percent);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->ratioText);
#else
#line 322
    item->text = g_resultsModelPreviewScreen->ratioText;
#endif
#line 323
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (635 + PREVIEW_ID_SHIFT));
#else
#line 323
    item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (635 + PREVIEW_ID_SHIFT));
#endif
#line 324
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    lastItem=item;
    switch (g_currentResultMode.kind) {
#if __SIZEOF_POINTER__ > 4
    case 0: XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->otherText, PREVIEW_NUMBER_FORMAT, record->other); break;
#else
#line 328
    case 0: XStdio_FormatBuffer(g_resultsModelPreviewScreen->otherText, PREVIEW_NUMBER_FORMAT, record->other); break;
#endif
#if __SIZEOF_POINTER__ > 4
    case 1: XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->otherText, PREVIEW_NUMBER_FORMAT, record->selected); break;
#else
#line 329
    case 1: XStdio_FormatBuffer(g_resultsModelPreviewScreen->otherText, PREVIEW_NUMBER_FORMAT, record->selected); break;
#endif
#if __SIZEOF_POINTER__ > 4
    default: XStdio_FormatBuffer(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->otherText, PREVIEW_NUMBER_FORMAT, 0); break;
#else
#line 330
    default: XStdio_FormatBuffer(g_resultsModelPreviewScreen->otherText, PREVIEW_NUMBER_FORMAT, 0); break;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(lastItem->text, GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->otherText);
#else
#line 332
    lastItem->text = g_resultsModelPreviewScreen->otherText;
#endif
#line 333
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->badge != -1) {
#else
#line 333
    if (g_resultsModelPreviewScreen->badge != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *), (636 + PREVIEW_ID_SHIFT));
#else
#line 334
        item = Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window, (636 + PREVIEW_ID_SHIFT));
#endif
#line 335
        item->alpha = 150;
        Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
        item->value = g_resultAchievementBadgeImages[GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->badge];
#else
#line 337
        item->value = g_resultAchievementBadgeImages[g_resultsModelPreviewScreen->badge];
#endif
    }
}

#undef PREVIEW_NUMBER_FORMAT

/* This function's literal pool (retained rodata): 0.3, 0.009, 3.0, -5.0, -100.0, -30.0. */
extern f32 g_resultPreviewSmallScale;
extern f32 g_resultPreviewCameraZ[2];
/* Shows the selected preview row's model: sets its image widget, scales the model (0.3 for the listed models,
   0.009 otherwise; 0.3 with a lower camera for 0x1390/0x1392), places it and resets the row's fade. */
void Achieve_ConfigureResultModelPreview(void) {
 SetupModelVector scale,offset,angle,position;
 s32 index, displacement, model;
 MenuWidget *item;
 ModelPreviewScreen *slot;
#if __SIZEOF_POINTER__ > 4
 index=GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->selected;
#else
#line 353
 index=g_resultsModelPreviewScreen->selected;
#endif
 displacement=index*20;
#if __SIZEOF_POINTER__ > 4
 model=GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[index].model;
#else
#line 355
 model=g_resultsModelPreviewScreen->rows[index].model;
#endif
 if(model>=0) {
  /* the hub's Item view shares the MenuWidget prefix; this unit writes alpha and image through its own view */
#if __SIZEOF_POINTER__ > 4
  item=(MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->window, void *),RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID);
#else
#line 358
  item=(MenuWidget *)Node_FindWidgetByResourceId(g_resultsModelPreviewScreen->window,RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID);
#endif
#line 359
  Widget_SetWidgetFlag08(item,1);
  item->alpha=175;
#if __SIZEOF_POINTER__ > 4
  item->image=GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[index].image;
#else
#line 361
  item->image=g_resultsModelPreviewScreen->rows[index].image;
#endif
  if ((u32)(model-5001)<2U || model==5023 || model==5024 || model==5057 || model==5016 || model==5053) {
   scale.value.x=g_resultPreviewLargeScale; scale.value.y=g_resultPreviewLargeScale; scale.value.z=g_resultPreviewLargeScale;
  } else { scale.value.x=g_resultPreviewSmallScale; scale.value.y=g_resultPreviewSmallScale; scale.value.z=g_resultPreviewSmallScale; }
  angle.value.x=0;angle.value.y=0;angle.value.z=0;
  position.value.x=0;position.value.y=g_resultPreviewRotationSpeedY[0];position.value.z=0;
  offset.value.x=0;offset.value.y=g_resultPreviewRotationSpeedY[1];offset.value.z=g_resultPreviewCameraZ[0];
  if (model==5008 || model==5010) {
   offset.value.x=0;offset.value.y=g_resultPreviewCameraZ[1];offset.value.z=g_resultPreviewCameraZ[0];
   scale.value.x=g_resultPreviewLowerCameraScale;scale.value.y=g_resultPreviewLowerCameraScale;scale.value.z=g_resultPreviewLowerCameraScale;
  }
#if __SIZEOF_POINTER__ > 4
  Frontend_InitModelPreviewTransform(&GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->modelWorkspace,0,scale.value,offset.value);
#else
#line 372
  Frontend_InitModelPreviewTransform(&g_resultsModelPreviewScreen->modelWorkspace,0,scale.value,offset.value);
#endif
#if __SIZEOF_POINTER__ > 4
  Frontend_SetPreviewRotation(&GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->modelWorkspace,angle.value);
#else
#line 373
  Frontend_SetPreviewRotation(&g_resultsModelPreviewScreen->modelWorkspace,angle.value);
#endif
#if __SIZEOF_POINTER__ > 4
  Frontend_SetPreviewRotationSpeed(&GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->modelWorkspace,position.value);
#else
#line 374
  Frontend_SetPreviewRotationSpeed(&g_resultsModelPreviewScreen->modelWorkspace,position.value);
#endif
#if __SIZEOF_POINTER__ > 4
  Model_SetPreviewModel(&GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->modelWorkspace,model);
#else
#line 375
  Model_SetPreviewModel(&g_resultsModelPreviewScreen->modelWorkspace,model);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[index].state=0;
#else
#line 376
  g_resultsModelPreviewScreen->rows[index].state=0;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[index].fade=10;
#else
#line 377
  g_resultsModelPreviewScreen->rows[index].fade=10;
#endif
 }
}

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "ACHIEVE/MODELPREVIEWSCREEN.H"
#include "COMMON/OBJECTRECAT28.H"
#include "TYPES.H"
#if defined(VERSION_DE)
#define Preview_DrawMenuModelItem Frontend_DrawResultModelPreviewDe
#else
void Preview_DrawMenuModelItem(MenuModelItem *item);
#endif
void Achieve_ConfigureResultModelPreview(void);
extern f32 g_resultPreviewDefaultAlpha;

/* Advances the selected row's model preview animation one step: the preview scale (fade) ramps up by 2
   toward 0x96 in state 0, holds in state 2 while the countdown (holdTicks) runs, and ramps back down to 10 in
   state 1, then moves the selection on. */
void Achieve_AdvanceResultModelPreview(void) {
    s32 selected;
    s32 nextFadeScale;
    s32 nextHoldTicks;
    s32 nextFadeOutScale;
    s32 previewState;
    s32 holdTicks;
    s32 selectedWordOffset;

#if __SIZEOF_POINTER__ > 4
    selected = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->selected;
#else
#line 406
    selected = g_resultsModelPreviewScreen->selected;
#endif
    /* The word at +0x1C0 of the screen state has no shared field name yet. */
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].model >= 0) && (*((s32 *) ((u8 *) (GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)) + 448)) != 0)) {
#else
#line 408
    if ((g_resultsModelPreviewScreen->rows[selected].model >= 0) && (*((s32 *) ((u8 *) (g_resultsModelPreviewScreen) + 448)) != 0)) {
#endif
        g_menuModelFillEnabled = 1;
#if __SIZEOF_POINTER__ > 4
        g_menuModelFillColor[3] = (f32) GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade;
#else
#line 410
        g_menuModelFillColor[3] = (f32) g_resultsModelPreviewScreen->rows[selected].fade;
#endif
#if __SIZEOF_POINTER__ > 4
        Preview_DrawMenuModelItem((void *)&GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->modelWorkspace);
#else
#line 411
        Preview_DrawMenuModelItem((void *)&g_resultsModelPreviewScreen->modelWorkspace);
#endif
        g_menuModelFillColor[3] = g_resultPreviewDefaultAlpha;
#if __SIZEOF_POINTER__ > 4
        previewState = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].state;
#else
#line 413
        previewState = g_resultsModelPreviewScreen->rows[selected].state;
#endif
        g_menuModelFillEnabled = 0;
        switch (previewState) {                          /* irregular */
        case 0:
#if __SIZEOF_POINTER__ > 4
            nextFadeScale = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade + 2;
#else
#line 417
            nextFadeScale = g_resultsModelPreviewScreen->rows[selected].fade + 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade = nextFadeScale;
#else
#line 418
            g_resultsModelPreviewScreen->rows[selected].fade = nextFadeScale;
#endif
            if (nextFadeScale >= 151) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade = 150;
#else
#line 420
                g_resultsModelPreviewScreen->rows[selected].fade = 150;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].state = 2;
#else
#line 421
                g_resultsModelPreviewScreen->rows[selected].state = 2;
#endif
                if (selected <= 0) {
                    selectedWordOffset = selected * 4;
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected + 1].model > 0) {
#else
#line 424
                    if (g_resultsModelPreviewScreen->rows[selected + 1].model > 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].holdTicks = 150;
#else
#line 425
                        g_resultsModelPreviewScreen->rows[selected].holdTicks = 150;
#endif
                        return;
                    }
                    goto block_15;
                }
                selectedWordOffset = selected * 4;
block_15:
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].holdTicks = 911;
#else
#line 432
                g_resultsModelPreviewScreen->rows[selected].holdTicks = 911;
#endif
                return;
            }
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            holdTicks = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].holdTicks;
#else
#line 437
            holdTicks = g_resultsModelPreviewScreen->rows[selected].holdTicks;
#endif
            if (holdTicks != 911) {
                nextHoldTicks = holdTicks - 1;
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].holdTicks = nextHoldTicks;
#else
#line 440
                g_resultsModelPreviewScreen->rows[selected].holdTicks = nextHoldTicks;
#endif
                if (nextHoldTicks <= 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].state = 1;
#else
#line 442
                    g_resultsModelPreviewScreen->rows[selected].state = 1;
#endif
                    return;
                }
            }
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            nextFadeOutScale = GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade - 2;
#else
#line 448
            nextFadeOutScale = g_resultsModelPreviewScreen->rows[selected].fade - 2;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade = nextFadeOutScale;
#else
#line 449
            g_resultsModelPreviewScreen->rows[selected].fade = nextFadeOutScale;
#endif
            if (nextFadeOutScale < 10) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->rows[selected].fade = 10;
#else
#line 451
                g_resultsModelPreviewScreen->rows[selected].fade = 10;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_resultsModelPreviewScreen, ModelPreviewScreen *)->selected += 1;
#else
#line 452
                g_resultsModelPreviewScreen->selected += 1;
#endif
                Achieve_ConfigureResultModelPreview();
            }
            break;
        }
    }
}
