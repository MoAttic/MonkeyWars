/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "DATA/GAME_TEXT.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/STATEPAIR.H"

float k_turretQuaternionAngleScale = 0.5f;
float k_turretHeadingSineScale = 0.5f;
float k_turretHeadingCosineScale = 0.5f;
float k_turretAimHeightScale = 0.5f;
float k_turretTurnLimitThreshold = 6.28318596f;
float k_turretMaximumTurnScale = 0.5f;
float k_turretNegativeAimTolerance = 0.00999999978f;
float k_turretPositiveAimTolerance = 0.00999999978f;
float k_turretStateTimeout = 675.0f;
float k_actionMotionThreshold = 30.0f;
float k_breakableDamageScale = 0.00787401572f;
float k_triggerDelayPercentScale = 0.00999999978f;
float k_motionOpenCompletionSpeed = 1.0f;
f32 g_actorApproachRadiusMargin = 51.1999969f;
f32 k_barrelTargetAimOffsets[2] = {
    51.1999969f, 3.14159274f,
};
float g_barrelInitialBestTargetDistance = 3.40282347e+38f;
float k_barrelPrimarySoundRandomMaximum = 600.0f;
f32 k_barrelSecondarySoundRandomMinimum = 450.0f;
float k_barrelSecondarySoundRandomMaximum = 600.0f;
float g_playerNearestLiveDistanceLimit = 3.40282347e+38f;
f32 g_playerSourceEffectDuration = 105.0f;
float g_playerShortSequenceWaitLimit = 7.5f;
float g_playerStateFifteenPitchOffset = 1.57079649f;
double g_sampleTrackUnsignedConversionBias = 4294967296.0;
double g_trackSectionUnsignedConversionBias = 4294967296.0;
double g_packedArrayUnsignedBias = 4294967296.0;
float g_dynamicLightFalloffUnit = 1.0f;
float g_dynamicLightDirectionScale = 0.400000006f;
char s_litVerticesAllocationTag[] = "Lit Vertices";
float k_pickupBonusSelectionConstants[2] = {
    0.0150000006f, 2.14748365e+09f,
};
s32 g_barrelPrimaryFlagSoundTable[66] = {
    1, 1701, 2, 1702, 4, 1703, 8, 1704,
    16, 1705, 32, 1706, 64, 2200, 128, 2200,
    256, 2200, 512, 2200, 1024, 2200, 2048, 2200,
    4096, 2200, 8192, 2200, 16384, 2200, 32768, 2200,
    65536, 2200, 131072, 2200, 262144, 2200, 524288, 2200,
    1048576, 2200, 2097152, 2200, 4194304, 2200, 8388608, 2200,
    16777216, 2200, 33554432, 2200, 67108864, 2200, 134217728, 2200,
    268435456, 2200, 536870912, 2200, 1073741824, 2200, -2147483648, 2200,
    0, 0,
};
s32 g_barrelSecondaryFlagSoundTable[16] = {
    1, 2200, 0, 0, 8, 2304200, 65536, 327680,
    262144, 786432, 524288, 655360, 131072, 196608, 1106247680, 1111490560,
};
void *g_breakableNotificationText = GAME_TEXT("Flag was captured");
void *g_playerStatusMessage0 = GAME_TEXT("You fragged yourself.");
void *g_playerStatusMessage1 = GAME_TEXT("Mangled by %s.");
void *g_playerStatusMessage2 = GAME_TEXT("Fragged by %s.");
void *g_playerStatusMessage3 = GAME_TEXT("Smacked  by %s.");
void *g_playerStatusMessage4 = GAME_TEXT("%s obliterated you.");
void *g_playerStatusMessage5 = GAME_TEXT("%s butchered you.");
void *g_playerStatusMessage6 = GAME_TEXT("%s crushed you.");
void *g_playerStatusMessage7 = GAME_TEXT("Pounded by %s.");
void *g_playerStatusMessage8 = GAME_TEXT("your other left.");
void *g_playerStatusMessage9 = GAME_TEXT("Oops...");
void *g_playerStatusMessage10 = GAME_TEXT("Bad move...");
void *g_playerStatusMessage11 = GAME_TEXT("Um...  Watch your step?");
void *g_playerStatusMessage12 = GAME_TEXT("Munch.");
void *g_playerStatusMessage13 = GAME_TEXT("Oops...");
void *g_playerStatusMessage14 = GAME_TEXT("You were bested.");
void *g_playerSourceEffectStartMessage = GAME_TEXT("Embryo Implanted");
void *g_playerSourceEffectOwnerFormat = GAME_TEXT("Smack %s");
void * g_playerSourceEffectFinalMessage[16] = {
    GAME_TEXT("or find Power Core"), GAME_TEXT("Energy rounds"), GAME_TEXT("Energy rounds"),
    GAME_TEXT("Bullet rounds"), GAME_TEXT("Bullet rounds"), GAME_TEXT("Explosive rounds"),
    GAME_TEXT("Explosive rounds"), GAME_TEXT("Ammo pack"), GAME_TEXT("bullet"),
    GAME_TEXT("energy round"), GAME_TEXT("explosive round"), GAME_TEXT("cerebral bore"),
    GAME_TEXT("pfm mine"), GAME_TEXT("sentry turret"), GAME_TEXT("iron claw"),
    GAME_TEXT("teleport mine"),
};
float g_fadeProgressTarget = 1.0f;
f32 g_fadeProgressRetreatStep = 0.00999999978f;
float g_fadeProgressMinimum = 1.20000005f;
float g_fadeProgressAlternateTarget = 0.0500000007f;
f32 g_fadeProgressHorizontalMaximum = 1.0f;
float g_fadeProgressAdvanceStep = 0.00999999978f;
float g_fadeProgressMaximum = 1.0f;
f32 g_fadeProgressHorizontalAdvanceStep = 0.00999999978f;
float g_menuTextDefaultScale = 1.0f;
f32 g_menuTextScreenHeightScale = 0.108108111f;
f32 g_menuTextFontHeightPadding = 0.5f;
f32 g_menuTextFontHeightScale = 0.00450450461f;
f32 g_menuTextAlternateFontHeightScale = 0.00450450461f;
f32 g_menuTextScreenWidthScale = 0.00352112669f;
f32 g_menuTextAlternateScreenHeightScale = 0.00450450461f;
f32 g_menuSpriteAlphaScale = 255.0f;
s32 g_multiplayerItemRenderState = -1;
