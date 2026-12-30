/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "DATA/GAME_TEXT.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "RESMGR/STATEPAIR.H"

float k_actionFadeStrengthScale = 8.5f;
float k_actionFadeMaximum = 255.0f;
float g_defaultMusicGain = 1.0f;
s32 g_controllerSetupSaved = 0;
char *g_profileRankTitles[PROFILE_RANK_COUNT] = {
    GAME_TEXT("NOVICE"), GAME_TEXT("NEWCOMER"), GAME_TEXT("GRUNT"), GAME_TEXT("SCOUT"),
    GAME_TEXT("BRAVE"), GAME_TEXT("TRACKER"), GAME_TEXT("HUNTER"), GAME_TEXT("WARRIOR"),
    GAME_TEXT("DARKLING"), GAME_TEXT("SEEKER"), GAME_TEXT("ASSASSIN"), GAME_TEXT("BANE"),
    GAME_TEXT("WARLORD"), GAME_TEXT("DEATHWIND"), GAME_TEXT("CONQUEROR"), GAME_TEXT("MASTER"),
    GAME_TEXT("TYRANT"), GAME_TEXT("WARSLAVE"), GAME_TEXT("GODHAND"), GAME_TEXT("CHIEFTAIN"),
};
void *g_toggleListClearLabel = GAME_TEXT("OFF");
void *g_toggleListSetLabel = GAME_TEXT("ON");
void *g_optionsFirstListPrimaryLabel = GAME_TEXT("RED");
void *g_optionsFirstListSecondaryLabel = GAME_TEXT("GREEN");
void *g_optionsPrimaryLocalizedLabels = GAME_TEXT("HORIZONTAL");
void *g_optionsSecondaryLocalizedLabels = GAME_TEXT("VERTICAL");
void *g_optionsResolutionFirstChoiceLabels = GAME_TEXT("LOREZ");
void *g_optionsResolutionSecondChoiceLabels = GAME_TEXT("HIREZ");
void *g_optionsResolutionThirdChoiceLabels = GAME_TEXT("LETTERBOX");
void *g_matchOptionsCursorLabelThird = GAME_TEXT("NORMAL");
void *g_playerSettingsPrimaryListLabels = GAME_TEXT("ARCADE");
void *g_playerSettingsSecondaryListLabels = GAME_TEXT("WHEEL");
void *g_playerSettingsFirstChoiceText = GAME_TEXT("TAP");
void *g_playerSettingsSecondChoiceText = GAME_TEXT("MIXED");
void *g_playerSettingsSlotNumberFormat = GAME_TEXT("CONTROLLER %d");
void *g_matchResult5001TextDe = GAME_TEXT("ACQUIRED EAGLE TALISMAN. 1 UP!");
void *g_matchResult5002PlayedTextDe = GAME_TEXT("ACQUIRED HALF EAGLE TALISMAN. ANoTHER GIVES 1 UP");
void *g_matchResult5002UnplayedTextDe = GAME_TEXT("ACQUIRED THE OTHER EAGLE TALISMAN, GAINED 1 UP!");
void *g_matchResult5016TextDe = GAME_TEXT("ACQUIRED BEAR TALISMAN. EXPLOSIVE AMMO UP 5");
void *g_matchResult5024TextDe = GAME_TEXT("ACQUIRED COYOTE TALISMAN. BULLET AMMO UP 50");
void *g_matchResult5023TextDe = GAME_TEXT("ACQUIRED COUGAR TALISMAN. ENERGY AMMO UP 50");
void *g_matchResult5057TextDe = GAME_TEXT("ACQUIRED VIPER TALISMAN. HEAlTH MAX UP 5");
void *g_matchResult5052TextDe = GAME_TEXT("ACQUIRED COOPERATIVE TALISMAN");
void *g_matchResult5053TextDe = GAME_TEXT("ACQUIRED MINIGAME ICON");
void *g_matchResult5031TextDe = GAME_TEXT("ACQUIRED ASSAULT RIFLE");
void *g_matchResult5009TextDe = GAME_TEXT("ACQUIRED ASSAULT RIFLE RAPID FIRE UPGRADE");
void *g_matchResult5004TextDe = GAME_TEXT("ACQUIRED TEK CROSS BOW SNIPER SCOPE");
void *g_matchResult5015TextDe = GAME_TEXT("ACQUIRED GRENADE LAUNCHER");
void *g_matchResult5021TextDe = GAME_TEXT("ACQUIRED GRENADE LAUNCHER UPGRADE");
void *g_matchResult5007TextDe = GAME_TEXT("ACQUIRED PLASMA RIFLE");
void *g_matchResult5029TextDe = GAME_TEXT("ACQUIRED PLASMA RIFLE SCOPE");
void *g_matchResult5010TextDe = GAME_TEXT("ACQUIRED ACID SPIT ATTACK");
void *g_matchResult5008TextDe = GAME_TEXT("ACQUIRED JUMP CLAW ATTACK");
void *g_matchResult5026TextDe = GAME_TEXT("ACQUIRED RADIOACTIVE FLARE GUN");
void *g_matchResult5028TextDe = GAME_TEXT("ACQUIRED RADIOACTIVE FLARE GUN UPGRADE");
void *g_matchResult5037TextDe = GAME_TEXT("ACQUIRED SCORPION LAUNCHER");
void *g_matchResult5020TextDe = GAME_TEXT("ACQUIRED SCORPION LAUNCHER MAGNET UPGRADE");
void *g_matchResult5018TextDe = GAME_TEXT("ACQUIRED FREEZE GUN");
void *g_matchResult5017TextDe = GAME_TEXT("ACQUIRED FREEZE GUN UPGRADE");
void *g_matchResult5014TextDe = GAME_TEXT("ACQUIRED NAPALM GEL");
void *g_matchResult5022TextDe = GAME_TEXT("ACQUIRED MAG 60 LASER SIGHT UPGRADE");
void *g_matchResult5019TextDe = GAME_TEXT("ACQUIRED CHESTBURSTER");
void *g_matchResult5005TextDe = GAME_TEXT("ACQUIRED INFLATOR");
void *g_matchResult5012TextDe = GAME_TEXT("ACQUIRED INFLATOR UPGRADE");
void *g_matchResult5033TextDe = GAME_TEXT("ACQUIRED BOOMERANG");
void *g_matchResult5027TextDe = GAME_TEXT("ACQUIRED BOOMERANG UPGRADE");
void *g_matchResult5011TextDe = GAME_TEXT("ACQUIRED MINIGUN");
void *g_matchResult5006TextDe = GAME_TEXT("ACQUIRED MINIGUN PERSONAL SHIELD UPGRADE");
void *g_matchResult5013TextDe = GAME_TEXT("ACQUIRED SHOTGUN STREETSWEEPER UPGRADE");
void *g_matchResult5025TextDe = GAME_TEXT("ACQUIRED EMACIATOR");
void *g_matchResult5030TextDe = GAME_TEXT("ACQUIRED EMACIATOR UPGRADE");
void *g_matchResult5034TextDe = GAME_TEXT("ACQUIRED WARHAMMER ROCKET UPGRADE");
void *g_resultUnavailableText = GAME_TEXT("MISSION FAILED");
void *g_resultFirstHeadingText = GAME_TEXT("TEAM");
void *g_resultModeHeadingText = GAME_TEXT("HIT%");
void *g_resultTrialModeText = GAME_TEXT("TAGS");
void *g_resultChallengeModeText = GAME_TEXT("FLAGS");
void *g_pakProfileGameNameFixed = GAME_TEXT("RAGE WARS");
void *g_pakCompanyCodeFixed = GAME_TEXT("51");
void *g_pakLegacySnapshotGameNameFixed = GAME_TEXT("NRWE");
void *g_pakDefaultNoteNameFixed = GAME_TEXT("OTHER GAME");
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
float g_scenarioPreviewPositionY = 3.0f;
f32 g_resultBadgeDrawParameters[2] = {
    -100.0f, 150.0f,
};
f32 g_resultBadgeDefaultAlpha = 255.0f;
char s_playerCountFormat[] = "%d";
char controller_pak_note_label_format[] = "%d.%s.%s";
float g_pakPanelPulsePhaseScale[2] = {
    0.00333333341f, 100.0f,
};
float g_pakPanelPulseUnsignedThreshold[2] = {
    150.0f, 2.14748365e+09f,
};
f32 g_resultTimeToSeconds = 0.0666666701f;
float g_resultPreviewLargeScale = 0.300000012f;
float g_resultPreviewRotationSpeedY[2] = {
    3.0f, -5.0f,
};
float g_resultPreviewLowerCameraScale = 0.300000012f;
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
void *g_optionsImageTransition;
void *g_optionsShortcutScreen;
void *g_playerCountScreen;
void *g_residentChoiceScreen;
void *g_resultsModelPreviewScreen;
void *g_soundOptionsScreen;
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
