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
extern void *g_currentStagePreset;
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
#if !defined(VERSION_EU) && !defined(VERSION_EU_X)
extern f32 g_resultTimeToSeconds;
#endif
extern void *g_resultCharacterUnlockFormat, *g_resultUnavailableText, *g_resultPreviouslyCompletedText, *g_resultModeHeadingText, *g_resultTrialModeText, *g_resultChallengeModeText, *g_resultCampaignCompleteText, *g_resultTrialsCompleteText;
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

    ((g_resultsModelPreviewScreen) = ((ModelPreviewScreen *)Cache_AllocateMemory(sizeof(ModelPreviewScreen))));
    ((((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window) = (menu));
#line 70
    Widget_SetWidgetFlag08(menu, 0);
    Frontend_InitMenuImage(((ModelPreviewScreen *)(g_resultsModelPreviewScreen)), 103, 0, 0, 0);
    Frontend_StartMenuImageTransition(((ModelPreviewScreen *)(g_resultsModelPreviewScreen)));
    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->cursor = 1;
    Node_FindWidgetByResourceId(menu, 619 + PREVIEW_ID_SHIFT)->alpha = 110;
    Node_FindWidgetByResourceId(menu, 624 + PREVIEW_ID_SHIFT)->alpha = 20;
    Node_FindWidgetByResourceId(menu, 621 + PREVIEW_ID_SHIFT)->alpha = 20;
    Node_FindWidgetByResourceId(menu, 640 + PREVIEW_ID_SHIFT)->alpha = 25;
    config = g_playerSettings;
    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player = 0;
    for (i = 0; i < 4; i++) {
        if (config[i].active == 1) {
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player = i;
            break;
        }
    }
    CPlayerPreview_ResetSelectionMessageState();
    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->badge = -1;
    game = &g_gameSettings;
    switch (game->controllerMode) {
    case 1:
        if (game->humanWon == 1) {
            Achieve_MarkLevelPlayed(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[0].model = -1;
            if (((Active *)(g_currentStagePreset))->recorded != 0) {
                slot = g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].slot;
                if (Defs_TestBit(g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].slotLevels[slot], g_selectedLevelId) == 1) {
                    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 638 + PREVIEW_ID_SHIFT);
#line 98
                    Widget_SetWidgetFlag08(item, 1);
                    item->alpha = 175;
                    item->text = RW_LOCALIZED_TEXT(g_resultPreviouslyCompletedText, g_resultPreviouslyCompletedTranslations, g_resultPreviouslyCompletedTranslations, Results_CurrentGame()->language);
#line 101
                    goto done;
                }
            }
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[0].model = Match_ApplyLevelCompletionReward(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[0].image = ((s32)(Match_GetResultText(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[0].model)));
#line 106
done:
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->badge = -1;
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
            if (achievement != -1 && Defs_TestBit(g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].achievementFlags, achievement) == 0) {
                Defs_SetBitValue(g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].achievementFlags, achievement, 1);
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->badge = achievement;
                Achieve_UpdateUnlockTiers(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
            }
            if (g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].count >= 18) {
                Defs_SetBitValue(&g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].groupFlags, 1, 1);
            }
            if (g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].count >= 36) {
                Defs_SetBitValue(&g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].groupFlags, 2, 1);
            }
            if (g_selectedLevelId >= 35) {
                Defs_SetBitValue(g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].kindFlags, g_playerSettings[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].kind, 1);
                XPlus_FillMemory(g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].levelFlags[0], 0, 5);
                character = Achieve_AwardCharacterCompletionUnlock(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
                nameGame = Results_CurrentGame();
                if (character >= 0) {
                    character = Key_FindKeyIndex(character);
                    XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText,
                                        ((char *)(RW_LOCALIZED_TEXT(g_resultCharacterUnlockFormat, g_resultCharacterUnlockTranslations, g_resultCharacterUnlockTranslations, nameGame->language))),
                                        ((char *)(RW_LOCALIZED_TEXT(((struct ResultsHeadingName *)(g_resultCharacterHeadings[character].name))[0], ((struct ResultsHeadingName *)(g_resultCharacterHeadingTranslations[character].name)), ((struct ResultsHeadingName *)(g_resultCharacterHeadingTranslations[character].name)), nameGame->language).text)));
#line 144
                    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 145
                    item->alpha = 175;
                    Widget_SetWidgetFlag08(item, 1);
                    ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText));
#line 148
                }
            }
        } else {
            nameGame = Results_CurrentGame();
            XPlus_CopyString(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText, resultsUnavailable(nameGame));
            item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 154
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
            ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText));
#line 157
        }
        break;
    case 3:
        counters = &game->counters;
        if (counters->humanWon == 1) {
            Achieve_MarkLevelPlayed(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
            level = &g_selectedLevelId;
            preset = Achieve_CopyPreset(*level, 3, 0);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            time = counters->timeLimit * 0.06666667f;
#else
            time = counters->timeLimit * g_resultTimeToSeconds;
#endif
            if (g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].times[*level] == 0) {
                g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].times[*level] = preset->time - time;
            } else if (preset->time - time < g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].times[*level]) {
                g_localPlayerProfiles[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player].times[*level] = preset->time - time;
            }
            if (g_selectedLevelId == 35) {
                item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 177
                item->alpha = 175;
                Widget_SetWidgetFlag08(item, 1);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                item->text = RW_LOCALIZED_TEXT(((char *)(g_resultTrialsCompleteText)), g_resultTrialsCompleteTranslations, g_resultTrialsCompleteTranslations, g_languageIndex);
#else
                ((item->text) = (((char *)(g_resultTrialsCompleteText))));
#line 183
#endif
            }
        } else {
            nameGame = Results_CurrentGame();
            XPlus_CopyString(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText, resultsUnavailable(nameGame));
            item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 189
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
            ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText));
#line 192
        }
        break;
    case 4:
        if (game->humanWon == 1) {
            Achieve_MarkLevelPlayed(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player);
            if (g_selectedLevelId == 35) {
                item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 199
                item->alpha = 175;
                Widget_SetWidgetFlag08(item, 1);
                item->text = RW_LOCALIZED_TEXT(g_resultCampaignCompleteText, g_resultCampaignCompleteTranslations, g_resultCampaignCompleteTranslations, Results_CurrentGame()->language);
#line 202
            }
        } else {
            nameGame = Results_CurrentGame();
            XPlus_CopyString(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText, resultsUnavailable(nameGame));
            item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 639 + PREVIEW_ID_SHIFT);
#line 207
            item->alpha = 175;
            Widget_SetWidgetFlag08(item, 1);
            ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->resultText));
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
    Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 625 + PREVIEW_ID_SHIFT)->text = RW_LOCALIZED_TEXT(g_resultModeHeadingText, g_resultModeHeadingTranslations, g_resultModeHeadingTranslations, Results_CurrentGame()->language);
#line 226
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), 626 + PREVIEW_ID_SHIFT);
#line 227
    switch (g_currentResultMode.kind) {
    case 0:
        item->text = RW_LOCALIZED_TEXT(g_resultChallengeModeText, g_resultChallengeModeTranslations, g_resultChallengeModeTranslations, Results_CurrentGame()->language);
#line 230
        break;
    case 1:
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, Results_CurrentGame()->language);
#line 233
        break;
    default:
        item->text = RW_LOCALIZED_TEXT(g_resultTrialModeText, g_resultTrialModeTranslations, g_resultTrialModeTranslations, g_languageIndex);
#line 236
        break;
    }
    item = Node_FindWidgetByResourceId(menu, 620 + PREVIEW_ID_SHIFT);
    Scene_CopyLevelName(&g_world, g_selectedLevelId, levelName, 63);
    XPlus_CopyString(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->nameText, XPlus_UppercaseString(levelName));
    ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->nameText));
#line 242
    ((((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->item24) = (Node_FindWidgetByResourceId(menu, 628 + PREVIEW_ID_SHIFT)));
#line 243
    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->ready = 1;
    g_frontendScreenStatus.status[7] = 1;
    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->started = 0;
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

    player = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->player;
    statIndex = player;
    record = &g_playerSettings[player];
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (629 + PREVIEW_ID_SHIFT));
#line 292
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 150;
    item->value = g_characterPortraitRecords[Key_FindKeyIndex((s32) record->kind)].portrait;
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (630 + PREVIEW_ID_SHIFT));
#line 296
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    ((item->text) = (g_localPlayerProfiles[player].name));
#line 299
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (631 + PREVIEW_ID_SHIFT));
#line 300
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 115;
    ((item->text) = (Match_UpdateRankText(player)));
#line 303
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (632 + PREVIEW_ID_SHIFT));
#line 304
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->killsText, PREVIEW_NUMBER_FORMAT, record->kills);
    ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->killsText));
#line 308
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (633 + PREVIEW_ID_SHIFT));
#line 309
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->scoreText, PREVIEW_NUMBER_FORMAT, record->score + record->total);
    ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->scoreText));
#line 313
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (634 + PREVIEW_ID_SHIFT));
#line 314
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    denominator = g_playerCountedShots[statIndex];
    percent = 0;
    if (denominator > 0) {
        percent = (s32) (g_playerHitCounts[statIndex] * 100) / denominator;
    }
    XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->ratioText, g_resultPercentFormat, percent);
    ((item->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->ratioText));
#line 323
    item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (635 + PREVIEW_ID_SHIFT));
#line 324
    Widget_SetWidgetFlag08(item, 1);
    item->alpha = 175;
    lastItem=item;
    switch (g_currentResultMode.kind) {
    case 0: XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->otherText, PREVIEW_NUMBER_FORMAT, record->other); break;
    case 1: XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->otherText, PREVIEW_NUMBER_FORMAT, record->selected); break;
    default: XStdio_FormatBuffer(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->otherText, PREVIEW_NUMBER_FORMAT, 0); break;
    }
    ((lastItem->text) = (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->otherText));
#line 333
    if (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->badge != -1) {
        item = Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)), (636 + PREVIEW_ID_SHIFT));
#line 335
        item->alpha = 150;
        Widget_SetWidgetFlag08(item, 1);
        item->value = g_resultAchievementBadgeImages[((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->badge];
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
 index=((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->selected;
 displacement=index*20;
 model=((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[index].model;
 if(model>=0) {
  /* the hub's Item view shares the MenuWidget prefix; this unit writes alpha and image through its own view */
  item=(MenuWidget *)Node_FindWidgetByResourceId(((void *)(((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->window)),RESULTS_MODEL_PREVIEW_IMAGE_WIDGET_ID);
#line 359
  Widget_SetWidgetFlag08(item,1);
  item->alpha=175;
  item->image=((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[index].image;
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
  Frontend_InitModelPreviewTransform(&((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->modelWorkspace,0,scale.value,offset.value);
  Frontend_SetPreviewRotation(&((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->modelWorkspace,angle.value);
  Frontend_SetPreviewRotationSpeed(&((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->modelWorkspace,position.value);
  Model_SetPreviewModel(&((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->modelWorkspace,model);
  ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[index].state=0;
  ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[index].fade=10;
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

    selected = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->selected;
    /* The word at +0x1C0 of the screen state has no shared field name yet. */
    if ((((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].model >= 0) && (*((s32 *) ((u8 *) (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))) + 448)) != 0)) {
        g_menuModelFillEnabled = 1;
        g_menuModelFillColor[3] = (f32) ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade;
        Preview_DrawMenuModelItem((void *)&((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->modelWorkspace);
        g_menuModelFillColor[3] = g_resultPreviewDefaultAlpha;
        previewState = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].state;
        g_menuModelFillEnabled = 0;
        switch (previewState) {                          /* irregular */
        case 0:
            nextFadeScale = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade + 2;
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade = nextFadeScale;
            if (nextFadeScale >= 151) {
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade = 150;
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].state = 2;
                if (selected <= 0) {
                    selectedWordOffset = selected * 4;
                    if (((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected + 1].model > 0) {
                        ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].holdTicks = 150;
                        return;
                    }
                    goto block_15;
                }
                selectedWordOffset = selected * 4;
block_15:
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].holdTicks = 911;
                return;
            }
            break;
        case 2:
            holdTicks = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].holdTicks;
            if (holdTicks != 911) {
                nextHoldTicks = holdTicks - 1;
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].holdTicks = nextHoldTicks;
                if (nextHoldTicks <= 0) {
                    ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].state = 1;
                    return;
                }
            }
            break;
        case 1:
            nextFadeOutScale = ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade - 2;
            ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade = nextFadeOutScale;
            if (nextFadeOutScale < 10) {
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->rows[selected].fade = 10;
                ((ModelPreviewScreen *)(g_resultsModelPreviewScreen))->selected += 1;
                Achieve_ConfigureResultModelPreview();
            }
            break;
        }
    }
}
