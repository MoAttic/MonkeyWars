/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/STATEPAIR.H"

float k_actionFadeStrengthScale = 8.5f;
float k_actionFadeMaximum = 255.0f;
f32 g_actorModelViewEffectConstants[2] = {
    1.78289358e+28f, 0.5f,
};
float g_defaultMusicGain = 1.0f;
s32 g_controllerSetupSaved = 0;
/** The titles of a profile by its medal count, lowest first, as Match_UpdateRankText picks them. */
void *g_profileRankTitles[20] = {
    "NOVICE", "NEWCOMER", "GRUNT", "SCOUT", "BRAVE", "TRACKER", "HUNTER",
    "WARRIOR", "DARKLING", "SEEKER", "ASSASSIN", "BANE", "WARLORD", "DEATHWIND",
    "CONQUEROR", "MASTER", "TYRANT", "WARSLAVE", "GODHAND", "CHIEFTAIN",
};
void *g_toggleListClearLabel = "OFF";
void *g_toggleListSetLabel = "ON";
void *g_optionsFirstListPrimaryLabel = "RED";
void *g_optionsFirstListSecondaryLabel = "GREEN";
void *g_optionsPrimaryLocalizedLabels = "HORIZONTAL";
void *g_optionsSecondaryLocalizedLabels = "VERTICAL";
void *g_optionsResolutionFirstChoiceLabels = "LOREZ";
void *g_optionsResolutionSecondChoiceLabels = "HIREZ";
void *g_optionsResolutionThirdChoiceLabels = "LETTERBOX";
void *g_matchOptionsSelectLabelFirst = "NO";
void *g_matchOptionsSelectLabelSecond = "YES";
void *g_matchOptionsCursorLabelFirst = "NOVICE";
void *g_matchOptionsCursorLabelSecond = "EASY";
void *g_matchOptionsCursorLabelThird = "NORMAL";
void *g_matchOptionsCursorLabelFourth = "VETERAN";
void *g_matchOptionsCursorLabelFifth = "EXPERT";
void *g_playerSettingsPrimaryListLabels = "ARCADE";
void *g_playerSettingsSecondaryListLabels = "WHEEL";
void *g_playerSettingsFirstChoiceText = "TAP";
void *g_playerSettingsSecondChoiceText = "MIXED";
void *g_playerSettingsSlotNumberFormat = "CONTROLLER %d";
void *g_matchResult5001TextDe = "ACQUIRED EAGLE TALISMAN. 1 UP!";
void *g_matchResult5002PlayedTextDe = "ACQUIRED HALF EAGLE TALISMAN. ANoTHER GIVES 1 UP";
void *g_matchResult5002UnplayedTextDe = "ACQUIRED THE OTHER EAGLE TALISMAN, GAINED 1 UP!";
void *g_matchResult5016TextDe = "ACQUIRED BEAR TALISMAN. EXPLOSIVE AMMO UP 5";
void *g_matchResult5024TextDe = "ACQUIRED COYOTE TALISMAN. BULLET AMMO UP 50";
void *g_matchResult5023TextDe = "ACQUIRED COUGAR TALISMAN. ENERGY AMMO UP 50";
void *g_matchResult5057TextDe = "ACQUIRED VIPER TALISMAN. HEAlTH MAX UP 5";
void *g_matchResult5052TextDe = "ACQUIRED COOPERATIVE TALISMAN";
void *g_matchResult5053TextDe = "ACQUIRED MINIGAME ICON";
void *g_matchResult5031TextDe = "ACQUIRED ASSAULT RIFLE";
void *g_matchResult5009TextDe = "ACQUIRED ASSAULT RIFLE RAPID FIRE UPGRADE";
void *g_matchResult5004TextDe = "ACQUIRED TEK CROSS BOW SNIPER SCOPE";
void *g_matchResult5015TextDe = "ACQUIRED GRENADE LAUNCHER";
void *g_matchResult5021TextDe = "ACQUIRED GRENADE LAUNCHER UPGRADE";
void *g_matchResult5007TextDe = "ACQUIRED PLASMA RIFLE";
void *g_matchResult5029TextDe = "ACQUIRED PLASMA RIFLE SCOPE";
void *g_matchResult5010TextDe = "ACQUIRED ACID SPIT ATTACK";
void *g_matchResult5008TextDe = "ACQUIRED JUMP CLAW ATTACK";
void *g_matchResult5026TextDe = "ACQUIRED RADIOACTIVE FLARE GUN";
void *g_matchResult5028TextDe = "ACQUIRED RADIOACTIVE FLARE GUN UPGRADE";
void *g_matchResult5037TextDe = "ACQUIRED SCORPION LAUNCHER";
void *g_matchResult5020TextDe = "ACQUIRED SCORPION LAUNCHER MAGNET UPGRADE";
void *g_matchResult5018TextDe = "ACQUIRED FREEZE GUN";
void *g_matchResult5017TextDe = "ACQUIRED FREEZE GUN UPGRADE";
void *g_matchResult5014TextDe = "ACQUIRED NAPALM GEL";
void *g_matchResult5022TextDe = "ACQUIRED MAG 60 LASER SIGHT UPGRADE";
void *g_matchResult5019TextDe = "ACQUIRED CHESTBURSTER";
void *g_matchResult5005TextDe = "ACQUIRED INFLATOR";
void *g_matchResult5012TextDe = "ACQUIRED INFLATOR UPGRADE";
void *g_matchResult5033TextDe = "ACQUIRED BOOMERANG";
void *g_matchResult5027TextDe = "ACQUIRED BOOMERANG UPGRADE";
void *g_matchResult5011TextDe = "ACQUIRED MINIGUN";
void *g_matchResult5006TextDe = "ACQUIRED MINIGUN PERSONAL SHIELD UPGRADE";
void *g_matchResult5013TextDe = "ACQUIRED SHOTGUN STREETSWEEPER UPGRADE";
void *g_matchResult5025TextDe = "ACQUIRED EMACIATOR";
void *g_matchResult5030TextDe = "ACQUIRED EMACIATOR UPGRADE";
void *g_matchResult5034TextDe = "ACQUIRED WARHAMMER ROCKET UPGRADE";
void *g_resultCharacterUnlockFormat = "YOU HAVE UNLOCKED %s";
void *g_resultUnavailableText = "MISSION FAILED";
void *g_resultPreviouslyCompletedText = "ITEM PREVIOUSLY ACQUIRED";
void *g_resultFirstHeadingText = "TEAM";
void *g_resultModeHeadingText = "HIT%";
void *g_resultTrialModeText = "TAGS";
void *g_resultChallengeModeText = "FLAGS";
void *g_resultCampaignCompleteText = "CONGRATULATIONS! YOU HAVE COMPLETED FRAG FEST";
void *g_resultTrialsCompleteText = "CONGRATULATIONS! YOU HAVE COMPLETED TIME TRIAL";
void *g_pakProfileGameNameFixed = "RAGE WARS";
void *g_pakCompanyCodeFixed = "51";
void *g_pakLegacySnapshotGameNameFixed = "NRWE";
void *g_pakDefaultNoteNameFixed = "OTHER GAME";
float g_fadeWidgetInitialScale = 0.333333343f;
float g_fadeWidgetInitialProgress = 0.0500000007f;
char g_profileStatisticsNumberFormat[] = "%d";
f32 g_cameraAspectRatios[] = {45.0f, 1.33333302f, 45.0f};
f32 g_setupFirstPreviewScale = 0.0179999992f;
f32 g_setupFirstPreviewYOffset = 5.0f;
f32 g_setupFirstPreviewY = 13.0f;
f32 g_setupPreviewDepth = -50.0f;
f32 g_setupSecondPreviewScale = 0.0399999991f;
f32 g_setupSecondPreviewX = 17.0f;
f32 g_setupSecondPreviewY = -10.0f;
f32 g_scenarioPreviewScale = 0.300000012f;
float g_scenarioPreviewPositionY = 3.0f;
f32 g_scenarioPreviewOffsetY = -30.0f;
f32 g_resultBadgeDrawParameters[2] = {
    -100.0f, 150.0f,
};
f32 g_resultBadgeDefaultAlpha = 255.0f;
char s_playerCountFormat[] = "%d";
char controller_pak_note_label_format[] = "%d.%s.%s";
char s_pakNoteSizeFormatEuropean[] = "%d.%s";
float g_pakPanelPulsePhaseScale[2] = {
    0.00333333341f, 100.0f,
};
float g_pakPanelPulseUnsignedThreshold[2] = {
    150.0f, 2.14748365e+09f,
};
f32 g_resultTimeToSeconds = 0.0666666701f;
char g_resultPercentFormat[] = "%d%%";
float g_resultPreviewLargeScale = 0.300000012f;
f32 g_resultPreviewSmallScale = 0.00899999961f;
float g_resultPreviewRotationSpeedY[2] = {
    3.0f, -5.0f,
};
f32 g_resultPreviewCameraZ[2] = {
    -100.0f, -30.0f,
};
float g_resultPreviewLowerCameraScale = 0.300000012f;
f32 g_resultPreviewDefaultAlpha = 255.0f;
float g_menuModelPreviewPitchSpeedScale = 0.0174532942f;
float g_menuModelPreviewYawSpeedScale = 0.0174532942f;
float g_menuModelPreviewRollAndRotationScales[4] = {
    0.0174532942f, 0.0174532942f, 0.0174532942f, 0.0174532942f,
};
float g_fourPlayerBadgeAngularVelocity = 5.0f;
f32 g_fourPlayerBadgeDepth = -100.0f;
f32 g_fourPlayerBadgeBaseY = 28.0f;
float g_fourPlayerBadgeUpperY = -3.0f;
float g_fourPlayerBadgeLowerY = -18.0f;
s32 g_pakProfileControllerPort = -1;
s32 g_pakDialogProbeStateUsRev1 = 0;
s32 g_pakProfileOperationPhase = 0;
void *g_pakDialog;
int g_resultAchievementBadgeImages[52] = {
    107, 108, 109, 110, 102, 112, 113, 114,
    115, 116, 117, 118, 119, 120, 121, 122,
    123, 124, 125, 126, 127, 128, 129, 130,
    131, 132, 133, 134, 135, 136, 137, 138,
    139, 140, 141, 142, 143, 144, 111, 146,
    147, 148, 106, 104, 105, 103, 150, 151,
    149, 145, 4366800, 2,
};
void *g_extraOptionsScreen;
void *g_sixChoiceMenuState;
void *g_optionsImageTransition;
void *g_optionsPage;
void *g_gameOptionsScreenState;
void *g_optionsShortcutScreen;
void *g_playModeMenuState;
void *g_matchOptionsScreen;
void *g_playerCountScreen;
void *g_pauseTimedMenu;
void *g_residentChoiceScreen;
void *g_playerSettingsScreen;
void *g_alternatePlayerSettingsScreen;
void *g_resultsModelPreviewScreen;
void *g_soundOptionsScreen;
void *g_soundOptionSliders;
void *g_profileResetScreen;
u16 g_fourPlayerResultsWidgetIds[115] = {
    232, 0, 247, 0, 307, 0, 273, 0,
    274, 0, 275, 0, 276, 0, 277, 0,
    278, 0, 296, 0, 297, 0, 298, 0,
    299, 0, 300, 0, 251, 0, 253, 0,
    255, 0, 257, 0, 259, 0, 261, 0,
    207, 0, 308, 0, 240, 0, 241, 0,
    242, 0, 243, 0, 244, 0, 245, 0,
    305, 0, 304, 0, 303, 0, 302, 0,
    301, 0, 211, 0, 213, 0, 215, 0,
    217, 0, 219, 0, 221, 0, 249, 0,
    309, 0, 279, 0, 280, 0, 281, 0,
    282, 0, 283, 0, 284, 0, 291, 0,
    292, 0, 293, 0, 294, 0, 295, 0,
    262, 0, 264, 0, 266, 0, 268, 0,
    270, 0, 272,
};
