/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/STATEPAIR.H"

float k_turretInitialRange = 1.0f;
f32 k_turretInitialSpeeds[2] = {
    -1.57079649f, -1.57079649f,
};
f32 k_spawnActionMinimumDelay = 45.0f;
float k_spawnActionMaximumDelay = 60.0f;
float k_deviceInitialCharge = 1.0f;
float k_triggeredInitialMotionScale = 6.28318596f;
float g_targetPitchHeightScale = 0.899999976f;
float g_fragTagTargetHeightScale = 0.699999988f;
f32 g_targetPitchDownAngle = -90.0f;
f32 g_targetPitchUpAngle = 90.0f;
float g_targetPitchRadiansToDegrees = 57.2957764f;
float g_actorDefaultLevelPair[2] = {
    100.0f, 128.0f,
};
double g_actorKindOneUnsignedHealthBias = 4294967296.0;
double g_actorKindFourUnsignedHealthBias = 4294967296.0;
float g_actorSceneMaskEightHealthLimits[2] = {
    0.5f, 1.0f,
};
float g_actorSceneMaskTwentyHealthScale = 1.25f;
float g_actorSceneMaskTwentySecondaryLevel = 255.0f;
f32 k_barrelEffectQuaternionValues[2] = {
    0.5f, 1.0f,
};
float g_teamWheelChoiceScale = 1.57079649f;
float g_playerAnimatedSpriteScaleYZ = 1.0f;
const float g_playerDamageStunIncrement[4] = {
    0.0500000007f, 0.300000012f, -0.707099974f, 0.707099974f,
};
float g_playerMinimumAccumulatedStun = 0.300000012f;
float g_playerDamageRearProjectionThreshold = -0.707099974f;
float g_playerDamageFrontProjectionThreshold = 0.707099974f;
f32 g_respawnPlayerInitialPartScale = 0.5f;
float g_playerWeaponFire1004Duration = 13.0f;
float g_playerWeaponFireFA0Duration = 21.0f;
float g_playerWeaponFire1130Duration = 7.0f;
float g_playerWeaponFire1135Duration = 3.0f;
float g_playerWeaponFire1144Duration = 3.0f;
float g_playerWeaponFire5E5EDuration = 23.0f;
float g_playerWeaponFire5E5ADuration = 7.0f;
float g_playerWeaponFireDefaultDuration = 8.0f;
float k_spawnNearestPlayerInitialDistance = 9999999.0f;
float g_playerDamageRumbleScale = 0.0666666701f;
float g_playerDamageRumbleMaximum = 1.0f;
float g_playerHeightScalePair_us[2] = {
    51.1999969f, 0.5f,
};
float g_playerFirstLightForwardOffset = 204.799988f;
float g_playerFirstLightHeight = 0.5f;
float g_playerFirstLightRadius = 1.0f;
float g_playerSecondLightForwardOffset = 614.399963f;
float g_playerSecondLightHeight = 0.5f;
float g_playerSecondLightRadius = 1.0f;
float g_playerRangeLightFirstInterval = 70.0f;
float g_playerRangeLightSecondInterval = 20.0f;
float g_playerRangeLightHeight = 0.5f;
float g_playerRangeLightRadius = 1.0f;
float g_playerAmmoNumberScaleStandard = 0.899999976f;
float g_playerAmmoNumberOffsetStandard = -9.0f;
float g_playerAmmoNumberScaleAlternate = 1.0f;
float g_playerAmmoNumberOffsetAlternate = 10.0f;
float g_playerAmmoIconHalfWidth = 32.0f;
float g_playerAmmoFirstIconYOffset = 8.0f;
float g_playerAmmoFirstNumberXOffset = 6.0f;
float g_playerAmmoFirstNumberYOffset = 4.0f;
float g_playerAmmoSecondIconYOffset = 8.0f;
float g_playerAmmoSecondNumberXOffset = 6.0f;
float g_playerAmmoSecondNumberYOffset = 4.0f;
float g_playerAmmoThirdIconYOffset = 8.0f;
float g_playerAmmoThirdNumberXOffset = 6.0f;
float g_playerAmmoThirdNumberYOffset = 4.0f;
char s_hudPlayerNameFormat[] = "%s";
float g_movementHealthRegenerationSpeedThreshold = 0.100000001f;
float g_movementHealthRegenerationSpeedScale = 256.0f;
float g_playerMovementTimeScale = 0.25f;
float g_playerAlternateMovementTimeScale = 1.33333337f;
f32 g_playerBaseAndEasyMovementFactors[2] = {
    1.0f, 0.833000004f,
};
f32 g_playerMediumAndHardMovementFactors[2] = {
    0.916999996f, 0.833000004f,
};
f32 g_playerGroundMovementSpeedLimits[2] = {
    0.916999996f, -20.4799995f,
};
float g_playerThrowHeightOffset = 3.14159274f;
float g_playerThrowForwardScale = 20.0f;
float g_playerThrowVerticalSpeedScale = 30.0f;
float g_playerHeavyThrowShakeDuration = 1.0f;
f32 g_playerHeavyThrowShakeStrength = 50.0f;
float g_playerLightThrowShakeDuration = 1.0f;
f32 g_playerLightThrowShakeStrength = 30.0f;
f32 g_playerOwnerHeightEffectTuning[2] = {
    0.899999976f, 82.9439926f,
};
float g_playerFlyYawInputScale[2] = {
    0.00436332356f, 0.899999976f,
};
float g_playerFlyPitchInputScale[2] = {
    0.00218166178f, 8.53333282f,
};
float g_playerFlyReverseSpeedScale = 102.399994f;
float g_playerFlyForwardSpeedScale = 102.399994f;
float g_playerFlyForwardSpeedDecay = 17.0666656f;
float g_playerFlyStrafeAcceleration = 8.53333282f;
float g_playerFlyLeftSpeedScale = 102.399994f;
float g_playerFlyRightSpeedScale = 102.399994f;
float g_playerFlyStrafeSpeedDecay = 17.0666656f;
float g_playerFlyRiseAcceleration = 5.97333336f;
float g_playerFlyFallAcceleration = -5.97333336f;
float g_playerFlyVerticalSpeedDecay = 11.9466667f;
float g_playerFlyPositiveYawPeriod = 3.14159274f;
float g_playerFlyNegativeYawPeriod = 1.57079637f;
float g_playerWalkingCrouchThreshold = 5.11999989f;
float g_playerWalkingCrouchReleaseThreshold = 5.11999989f;
float g_playerWalkingJumpDelayLimit = 11.25f;
float g_playerWalkingStepSpeedThreshold = 5.11999989f;
float g_playerWalkingStepInterval = 6.0f;
float g_playerWalkAnimationSwapTime = 10.0f;
float g_playerWalkFireFA0Duration = 8.0f;
float g_playerWalkFire1004Duration = 12.0f;
float g_playerWalkFire5E5BDuration = 8.0f;
float g_playerWalkFire5E56Duration = 23.0f;
float g_playerWalkFire5E5CDuration = 8.0f;
float g_playerWalkFire5E57Duration = 23.0f;
float g_playerWalkFire5E59Duration = 8.0f;
float g_playerWalkFire5E5ADuration = 7.0f;
float g_playerWalkFire5E55Duration = 23.0f;
float g_playerClimbTurnZero = 0.100000001f;
float g_playerClimbTurnInputScale = 0.0625f;
const f32 g_playerClimbTurnMaximum = 1.0f;
const f32 g_playerClimbTurnMinimum = -1.0f;
float g_playerClimbYawSwayScale = 0.785398245f;
float g_playerClimbPitchInputScale = 100.0f;
float g_playerClimbPitchMinimum = -90.0f;
float g_playerClimbPitchMaximum = 90.0f;
float g_playerClimbPitchScale = 0.0174532942f;
float g_playerClimbJumpDelayLimit = 11.25f;
float g_playerClimbJumpPositiveWrapThreshold = 1.57079649f;
float g_playerClimbJumpPositiveYawPeriod = 3.14159298f;
float g_playerClimbJumpNegativeWrapThreshold = -1.57079649f;
float g_playerClimbJumpNegativeYawPeriod = 3.14159298f;
float g_playerClimbJumpHeadingOffset = 6.28318548f;
float g_playerClimbJumpDisplacementScale = 384.0f;
float g_playerClimbReleasePositiveWrapThreshold = 1.57079649f;
float g_playerClimbReleasePositiveYawPeriod = 3.14159298f;
float g_playerClimbReleaseNegativeWrapThreshold = -1.57079649f;
float g_playerClimbReleaseNegativeYawPeriod = 3.14159298f;
float g_playerClimbStrideFrequency = 0.069813177f;
float g_playerClimbAcceleration = 6.14400005f;
float g_playerClimbReverseSpeedScale = 20.4799995f;
float g_playerClimbForwardSpeedScale = 20.4799995f;
float g_playerClimbForwardSpeedDecay = 4.09600019f;
float g_playerClimbStrafeAcceleration = 6.14400005f;
float g_playerClimbLeftSpeedScale = 20.4799995f;
float g_playerClimbRightSpeedScale = 20.4799995f;
float g_playerClimbStrafeSpeedDecay = 4.09600019f;
float g_playerClimbStridePeriod = 8.4375f;
float g_playerClimbSpeedDamping = 0.100000001f;
float g_playerClimbStrafeHeadingOffset = 1.57079637f;
float k_playerSwimmingVerticalMotionScale = 1.5f;
float g_playerTravelPositiveYawPeriod = 6.28318548f;
float g_playerTravelNegativeYawPeriod = 6.28318548f;
float g_playerTravelYawRiseScale = 0.200000003f;
float g_playerTravelYawFallScale = 0.200000003f;
float g_playerTravelArcHeightScale = 4.0f;
float g_playerRideWaveFrequency = 0.279252708f;
float g_playerRideWaveInputOffset = 1.0f;
float g_playerRideWaveInputScale = 0.00999999978f;
float g_playerRideWaveOutputOffset = 0.0599999987f;
float g_playerRideWaveOutputScale = 80.0f;
float g_playerRideYawScale = 0.0174532942f;
float g_playerRideSteeringScale = 8.0f;
float g_playerRideDefaultLift = 90.0f;
float g_playerRideSpeedDamping = 0.5f;
float g_playerRideReverseShakeScale = 2.5f;
float g_playerRideForwardShakeScale = 2.5f;
float g_playerRideShakeMaximum = 50.0f;
float g_playerRideShakeDuration = 1.0f;
float g_playerRideReverseLiftThreshold = 10.2399998f;
float g_playerRideForwardLiftThreshold = 10.2399998f;
float g_playerRideRaisedLift = 15.0f;
f32 g_playerTargetFacingDistanceLimits[2] = {
    1.43492963e-42f, 1024.0f,
};
float g_playerTargetFacingPositiveWrapThreshold = 1.57079637f;
float g_playerTargetFacingNegativeWrapThreshold = -1.57079637f;
float g_playerTargetFacingYawPeriod = 6.28318548f;
float g_playerTargetFacingTurnThreshold = 1.57079637f;
float g_playerTargetFacingBodyYawThreshold = -1.57079637f;
float g_playerTargetFacingBodyYawPeriod = 6.28318548f;
f32 g_fragTagRotatingBannerHalfWidth = 0.5f;
f32 g_fragTagRotatingBannerSize = 32.0f;
f32 g_fragTagRotatingViewCenterScale = 0.5f;
f32 g_fragTagRotatingViewIconOffset = 32.0f;
f32 g_fragTagChosenViewCenterScale = 0.5f;
f32 g_fragTagChosenViewIconOffset = 32.0f;
f32 g_fragTagChosenBannerHalfWidth = 0.5f;
f32 g_fragTagChosenBannerSize = 32.0f;
char g_playerModelResourceTag[] = "player anim object info";
s32 g_playerMatchCountdownText = 973078528;
float g_playerMatchCountdownTimeScale = 0.0666666701f;
float g_playerMatchCountdownDigitScales[2] = {
    0.0166666675f, 60.0f,
};
float g_playerMatchCountdownDigitLimit = 1.0f;
float g_playerMatchCountdownFractionLimit = 30.0f;
float g_playerMatchCountdownCenterXScale = 0.5f;
float g_playerMatchCountdownSpriteScale = 0.800000012f;
f32 g_playerMatchCountdownStandardPosition[2] = {
    10.0f, 0.5f,
};
f32 g_playerMatchCountdownAlternatePosition[2] = {
    20.0f, 0.5f,
};
float g_playerMatchCountdownDigitOffsets[2] = {
    7.0f, 6.0f,
};
f32 g_playerMatchCountdownSpriteOffsets[1] = {
    12.0f,
};
float g_playerForceMarkerUnit = 1.0f;
float g_playerForceMarkerMaximumDistance = 9.99999975e-06f;
float g_playerForceMarkerStrength = 100000000.0f;
float g_playerForceMarkerProjectionScale = 0.5f;
f32 g_playerDamageTimerConstants[2] = {
    0.425000012f, 256.0f,
};
ScalarFloatView g_playerDamageTimerFrameScale = {11.0f};
ScalarFloatView g_playerDamageTimerFrameDefault = {255744.0f};
char s_ammoPickupMessageSeparator[] = " ";
char s_ammoPickupPluralSuffix[] = "s";
float g_playerDamageFixedPointScale = 0.00390625f;
float g_playerDamageBaseScale = 0.25f;
float g_playerDamageDifficultyScale = 256.0f;
float g_playerDamagePrimaryFixedPointScale = 0.00390625f;
float g_playerDamagePrimaryModeScale = 0.600000024f;
float g_playerDamageSecondaryFixedPointScale = 0.00390625f;
float g_playerDamageSecondaryModeScale = 0.800000012f;
f32 g_playerDamageAndDistanceConstants = 256.0f;
f32 g_playerDamageTimerDurationScale = 15.0f;
float g_playerReactionReserveTarget = 1.0f;
float g_playerModelBlendRate = 0.200000003f;
float g_playerHudSprite1FCOffset = -50.0f;
float g_playerHudSprite201Offset = -50.0f;
float g_playerHudSprite201HeightScale = 1.5f;
float g_playerEyeMarkerYawAndHeight = 0.0174532942f;
float g_playerJumpInitialSpeedScale = 389.119995f;
float g_playerJumpInitialSpeedScaleSpecial = 481.279999f;
float g_playerJumpAscentSpeedScale = 389.119995f;
float g_playerJumpAscentSpeedScaleSpecial = 481.279999f;
float g_playerBotJumpAscentLimit = 3.0f;
float g_playerHumanJumpAscentLimit = 3.0f;
f32 g_playerJumpLandingHeightLimits[2] = {
    61.4399986f, 61.4399986f,
};
float g_playerLateralLeapNegativeInputSpeed = -30.7199993f;
float g_playerLateralLeapPositiveInputSpeed = 30.7199993f;
float g_playerLateralLeapInitialVerticalSpeed = 307.199982f;
float g_playerLateralLeapDuration = 1.5f;
float g_playerLateralLeapVerticalSpeed = 307.199982f;
const f32 g_playerImpactHorizontalDamping = 0.5f;
const f32 g_playerImpactVerticalDamping = 0.75f;
float g_playerImpactMinimumVerticalSpeed = -51.1999969f;
float g_playerMotionDamping = 0.5f;
float g_playerFloatForwardAnimationThreshold = 1.02400005f;
float g_playerFloatReverseAnimationThreshold = -1.02400005f;
float g_playerFloatPoseMinimumDuration = 2.0f;
f32 g_playerRoundEndWaitConstants[2] = {
    0.0170442332f, 75.0f,
};
float g_playerRunEndTransitionDelay = 60.0f;
float g_playerRunEndModelScale = 0.0199999996f;
float g_playerSequenceWaitLimit = 7.5f;
float k_playerState15EffectValue = 18.75f;
float g_playerForceMarkerTilt = 6.28318548f;
float g_playerForceMarkerBasisScale = 384.0f;
float g_weaponTriggerCooldownLimit = 0.100000001f;
float g_alternateFireMessageDuration = 1.0f;
float g_weaponAlternateFireDelayLimit = 30.0f;
float g_weaponAlternateStunLimit = 0.100000001f;
float g_weaponFirstAlternateChargeScale = 0.0174532942f;
float g_weaponSecondAlternateChargeScale = 0.0174532942f;
float g_weaponAlternateChargeCueInterval = 1.125f;
float g_weaponChargeCooldownLimit = 0.100000001f;
float g_weaponChargeSpinScale = 0.0174532942f;
float g_weaponChargeCueInterval = 2.5f;
float g_weaponThirdTurnSpinDecay = 0.0136135686f;
float g_weaponThirdTurnSpinPeriod = 6.28318548f;
float g_weaponFirstThirdTurnLimit = 1.04719758f;
float g_weaponSecondThirdTurnLimit = 3.14159274f;
float g_weaponFinalThirdTurnLimit = 5.23598766f;
float g_weaponNegativeSpinSpeedScale = 1.79049289f;
float g_weaponNegativeSpinSpeedLimit = 1.0f;
float g_weaponPositiveSpinSpeedScale = 1.79049289f;
float g_weaponPositiveSpinSpeedLimit = 1.0f;
float g_weaponReverseAnimationSpinScale = 1.79049289f;
float g_weaponForwardAnimationSpinScale = 1.79049289f;
float g_weaponStoppedAnimationSpeed = 1.0f;
float g_ammoCostFirstMessageDuration = 1.0f;
float g_ammoCostSecondMessageDuration = 1.0f;
float g_alternateStateEightMessageDuration = 1.0f;
float g_alternateAmmoFirstMessageDuration = 1.0f;
float g_alternateAmmoSecondMessageDuration = 1.0f;
float g_chargedAlternateFirstMessageDuration = 1.0f;
float g_chargedAlternateSecondMessageDuration = 1.0f;
float k_forceMarkerLockedNoticeScale = 1.0f;
float k_heldFireLockedNoticeScale = 1.0f;
float g_weaponFiveChargeRateScale = 15.0f;
float g_weaponFireInitialValue = 1.0f;
float g_weaponEightChargeRateScale[2] = {
    15.0f, 1.79049289f,
};
float g_weaponSpinNegativeFeedbackLimit = 1.0f;
float g_weaponSpinPositiveFeedbackScale = 1.79049289f;
f32 g_weaponSpinFeedbackConstants[2] = {
    1.0f, 1.79049289f,
};
float g_weaponSpinPositiveOutputScale = 1.79049289f;
float g_weaponSpinClampedFeedback = 1.0f;
float g_weaponSideYawSpeedScale = 1.5f;
float g_weaponStartupChargeRateScale = 15.0f;
f32 g_weaponChargeEntryCueAndRate[2] = {
    2.5f, 15.0f,
};
float g_weaponStateEightDelay = 300.0f;
float g_weaponAlternateFireAnimationThreshold = 4.0f;
float g_weaponActionFiveSpinTargetScale = 0.0174532942f;
float g_weaponActionFiveNegativeFeedbackScale = 1.79049289f;
float g_weaponActionFiveNegativeFeedbackLimit = 1.0f;
float g_weaponActionFivePositiveFeedbackScale = 1.79049289f;
f32 g_weaponActionFiveFeedbackConstants[2] = {
    1.0f, 1.79049289f,
};
float g_weaponActionFivePositiveOutputScale = 1.79049289f;
float g_weaponActionFiveClampedFeedback = 1.0f;
float g_weaponReleaseSpinTarget = 600.0f;
float g_cameraMessageResolutionScale = 1.0f;
float g_cameraMessageHorizontalOffsetScale = 0.5f;
float g_cameraMessageDropScale = 18.0f;
float g_cameraMessageVerticalOffsetScale = 0.800000012f;
float g_cameraMessageLargeTextScale = 0.600000024f;
float g_cameraMessageSmallTextScale = 0.5f;
float g_cameraMessageDefaultScale = 0.400000006f;
float g_cameraMessageFadeInAngleScale = 0.0061599859f;
float g_cameraMessageFullAlpha = 1.0f;
float g_cameraMessageFadeOutAngleScale = 0.0123199718f;
float g_cameraMessageFadeOutPhase = 255.0f;
float g_cameraMessageFadeOutAmplitude = 0.333333343f;
float g_cameraMessageLineOffsetScale = 9.0f;
float k_cameraInitialBobAmplitudeX = 0.200000003f;
float k_cameraInitialBobAmplitudeY = 0.100000001f;
float k_cameraInitialBobRateX = 1.57079649f;
f32 k_cameraInitialBobRateY = 1.30899704f;
float g_cinemaHighResolutionMessageScale = 0.5f;
float g_cinemaLowResolutionMessageScale = 0.5f;
float g_cinemaFirstMessageScale = 1.0f;
float g_cinemaFollowingMessageScale = 0.349999994f;
float g_resetActorFloorDirectionY = 1.0f;
char g_actorAnimatedModelResourceTuning[] = "?";
char s_actorModelVariantResourceTag[] = "CGameObjectInstance__Draw: anim object info";
f32 g_actorOffsetTransformConstants[3] = {
    6.96549056e+22f, 9.58767268e-05f, 0.5f,
};
float g_defaultModelParticleScale = 1.0f;
f32 g_inactiveCollisionShapeShadowRadius = 256.0f;
f32 g_hiddenStaticObjectShadowRadius = 81.9199982f;
float g_defaultActorShadowRadius = 61.4399986f;
f32 g_simpleObjectViewEffectRotationAndHeight[2] = {
    1.0f, 0.5f,
};
float g_simpleObjectViewEffectScale = 0.100000001f;
char g_simpleObjectModelResourceTagData[4] = {
    61, -52, -52, -51,
};
char s_litVerticesText[] = "lit vertices";
float g_simpleObjectScaleTransitionTiming[2] = {
    0.0666666701f, 0.75f,
};
ScalarFloatView g_simpleObjectScaleTransitionFactor = {0.466666669f};
ScalarFloatView g_simpleObjectScaleTransitionTarget = {0.349999994f};
char s_staticLitGeometryResourceTag[] = "lit vertices";
f32 g_staticObjectFadeThresholdAndAlpha[2] = {
    2.14748365e+09f, 255.0f,
};
f32 g_staticObjectOpaqueAlpha = 255.0f;
char s_staticPropResourceTag[] = "static events";
char s_statModelsIndexText[] = "stat models index";
float g_audioLevelMaximum = 1.0f;
float g_audioLevelIntegerScale = 40.0f;
float g_expandedAnimationInitialFrameStep = 1.0f;
float g_expandedTranslationRangeStart = -2000.0f;
float g_expandedTranslationRangeEnd = 2000.0f;
float g_expandedRotationRangeStart = -1.0f;
float g_expandedRotationRangeEnd = 1.0f;
float k_damagePrimaryShakeScale = 1.0f;
float k_damagePrimaryShakeLevel = 20.0f;
float k_damageSecondaryShakeScale = 1.0f;
float k_damageSecondaryShakeLevel = 10.0f;
float k_damageEffectHeightOffset = 12.0f;
float k_damageEffectSecondScale = 1.0f;
float k_damageTurnScale = 0.5f;
float k_damageEventScaleConstants = 0.5f;
float k_damageDefaultScale = 1.0f;
float k_clipEventDefaultScale = 1.0f;
float k_clipEventFlagFortyScale = 2.5f;
float k_clipEventFlagTwentyScale = 0.349999994f;
float k_playerEventClipScale = 1.0f;
float k_eventEmitterAngleConstants[2] = {
    10.2399998f, 10.2399998f,
};
f32 k_eventEmitterAndClipScaleConstants[2] = {
    0.00392156886f, 1.0f,
};
float k_teamClipFlagFortyScale = 2.5f;
float k_teamClipFlagTwentyScale = 0.349999994f;
float k_eventLowerHeightRange = 76.7999954f;
float k_eventUpperHeightRange = 76.7999954f;
float k_positionedSoundDefaultGain = 1.0f;
float k_positionedSoundAlternateGain = 2.5f;
f32 k_nearbyPlayerBlastConstants[4] = {
    0.349999994f, 10.2399998f, -4.0f, 0.5f,
};
float g_geometryLightDirectionScale = 127.0f;
float g_attachmentParticleEmissionThreshold = 15.0f;
float g_attachmentParticleLifetimeBase = 5.0f;
float g_attachmentParticleLifetimeScale = 256.0f;
float g_quaternionMatrixUnitScale = 1.52587891e-05f;
float g_inverseAffineHomogeneousScale = 1.0f;
const f32 g_translationAndSwappedBasisUnitConstants[2] = {
    1.0f, 1.0f,
};
float g_planeProjectionNormalScale = 1.0f;
float g_cachedSurfaceDefaultNormalY = -1.0f;
float g_regionUpQuaternionConstants[2] = {
    0.5f, 1.0f,
};
float g_regionWordToFloatScaleDe = 0.029296875f;
float g_regionHueFirstWeightScale = 0.0117647061f;
float g_regionHueSecondWeightScale = 0.0117647061f;
float g_regionHueThirdWeightScale = 0.0117647061f;
float g_lightVolumePositiveBound = 1.0f;
float g_lightVolumeNegativeBound = -1.0f;
float g_lightVolumeSphereLookupScale = 64.0f;
float g_lightVolumeConeLookupScale = 64.0f;
float g_lightVolumeUnitIntensity = 1.0f;
f32 g_lightVolumeDefaultDirectionX = 1.0f;
float g_particleSineMotionAmplitude = 1.0f;
float g_particleSineMotionOffsetY = 1.0f;
float g_particleSineMotionTargetY = 1.0f;
float g_particleAttractionDelay = 7.0f;
float g_particleAttractionMinimumDistance = 102.399994f;
float g_particleAttractionBasisZ = 1.0f;
float g_particleAttractionFarDistance = 153.599991f;
float g_particleAttractionNearDistance = 1024.0f;
float g_particleAttractionDistanceOffset = 204.799988f;
float g_particleAttractionDistanceScale = 0.00122070312f;
float g_particleAttractionFalloffScale = 0.859999955f;
float g_particleAttractionFalloffBase = 1.0f;
float g_particleAttractionMaximumStrength = 0.0399999991f;
float g_particleAttractionDirectionZ = 1.0f;
float g_homingParticleSteeringStartTime = 30.0f;
float g_homingParticleForwardZ = -40.9599991f;
float g_homingParticleNearTargetDistance = 51.1999969f;
float g_homingParticleNearTargetDelay = 5.0f;
float g_homingParticleTargetHeightScale = 0.5f;
float g_homingParticleTrackingDelay = 10.0f;
float g_homingParticleSteeringAngleThreshold = 90.0f;
float g_homingParticleAcquiredTurnRate = 0.100000001f;
float g_homingParticleAcquisitionDelay = 5.0f;
float g_homingParticleDefaultTurnRate = 0.300000012f;
float g_homingParticleSteeringBasisZ = 1.0f;
float g_homingParticleMotionStartTime = 30.0f;
f32 g_particleNeighborScale = 0.5f;
float g_particleNeighborRandomMaximum = 2.0f;
float g_particleNeighborInfluenceThreshold = 512.0f;
float g_particleNeighborInfluenceScale = 0.001953125f;
float g_particleNeighborInfluenceBase = 1.0f;
f32 g_particleTrackingMinimum = 0.300000012f;
float g_particleTrackingMaximum = 0.699999988f;
float g_particleTrackingTargetHeightScale = 0.5f;
float g_particleBallisticParameterScale = 0.0174532942f;
float g_particleBallisticDefaultValue = 1.0f;
float g_particleBallisticBasisZ = 1.0f;
char s_particleModelResourceTag[] = "simp part object index";
char g_simpPartModelsIndexText[] = "simp part models index";
const float g_particleAngularVelocityScale = 6.28318548f;
float g_particleLightColorFadeScale = 0.00392156886f;
float g_particleLightMovementDistanceSquared = 65536.0f;
float g_particleRibbonHeightScale = 1.41421354f;
f32 g_particleOwnerImpactRadiusAndStrength[2] = {
    0.5f, 10.2399998f,
};
float g_particleOwnerImpactDuration[2] = {
    1.0f, 45.0f,
};
float g_particleAveragePositionConstants[2] = {
    0.0210526325f, 1.0f,
};
float g_packedFloatRandomScale = 3.05185094e-05f;
float g_sceneElapsedTimeScaleDe = 0.087266475f;
float g_sceneActorVisibilityDistance = 3000.0f;
f32 g_transitionAlphaScaleTable[4] = {
    3.40282347e+38f, 255.0f, 2.14748365e+09f, 3.40282347e+38f,
};
float g_nearestRouteFrameAbsentIndex = -1.0f;
float k_sceneDefinitionFieldScale_de = 1.0f;
float g_effectDefaultRadius = 81.9199982f;
float g_effectDefaultUpperBound = 7.5f;
float g_effectDefaultScale = 34.0f;
f32 g_backdropModelFillValue = 255.0f;
f32 g_backdropYawRate = 0.17453295f;
f32 g_backdropTextScalePair[2] = {
    0.400000006f, 0.699999988f,
};
float g_creditsNormalScrollStep = 1.0f;
float g_creditsFastScrollStep = 0.5f;
float g_creditsViewportHeightScale = 0.045045048f;
float g_creditsNextLineDelay = 67.5f;
float g_sessionFadeAlphaScale = 255.0f;
float g_timedTransitionDurationScale = 15.0f;
float g_attractTimeoutBegin = 30.0f;
float g_attractTimeoutFinish = 675.0f;
float g_roundTimeoutBegin = 30.0f;
float g_roundTimeoutFinish = 675.0f;
float g_introInitialFadeTimer = 1.0f;
float g_introTransitionDelay = 45.0f;
f32 g_roundTransitionTimerUsRev1 = 1.0f;
float g_creditsInitialLineTimer = 15.0f;
f32 g_artsendTextureTitleScale = 1.0f;
float g_planeParallelSegmentFraction = 1.0f;
float g_menuDefaultEventWord = 1.0f;
double g_menuTimeTickScale = 1000.0;
float k_xmathIdentityMatrixUnit = 1.0f;
char g_numericWidgetValueFormat[] = "%d";
float g_ribbonDistancePhaseScale = 0.00499999989f;
float g_ribbonPositiveLayerScale = 0.00999999978f;
float g_ribbonNegativeLayerScale = 0.292571425f;
float g_texturedRibbonTextureCoordinateScale = 3.125f;
float g_ribbonTextureCoordinateOffset = 32.0f;
float g_ribbonInterpolationUnit = 1.0f;
float g_ribbonTexturePeriod = 1.0f;
float g_coloredRibbonTextureCoordinateScale = 3.125f;
f32 g_detachedRibbonActorScale = 0.00999999978f;
f32 g_detachedRibbonSpecialActorScale = 0.292571425f;
f32 g_detachedRibbonEntityScale = 0.00999999978f;
f32 g_detachedRibbonSpecialEntityScale = 0.292571425f;
float g_particleQuadMatrixScale = 1.52587887e-07f;
float g_particleRibbonActorScale = 0.00999999978f;
float g_particleRibbonSpecialActorScale = 0.292571425f;
float g_impactMarkScaleConstants[2] = {
    6.14400005f, 3.125f,
};
float g_hudStatusBarTextScale = 0.699999988f;
s32 g_actionStateTransitionPending = 0;
f32 g_weaponWheelScalePoolPrefix[2] = {
    130.0f, 0.25f,
};
f32 g_teamWheelScalePoolPrefix[2] = {
    130.0f, 0.25f,
};
f32 g_playerReserveBounds_de[2] = {
    4.5f, 0.5f,
};
f32 gReactionReserveMaximum = 4.5f;
char g_playerSecondaryLightPattern[8] = {
    1, -1, 0, -128, -1, -1, -128, -1,
};
char g_playerAlternateModeLightPattern[8] = {
    3, -1, 0, 64, 0, 0, 0, -1,
};
int g_playerDeathEffectModelIds = 1122;
u32 g_playerAmmoFirstMoverScript[24] = {
    0x00000003, 0x00000078, 0xffffffe0, 0x00000002, 0x00000002, 0x00000060, 0x00000004, 0x0004cccc,
    0x00000002, 0x00000060, 0x00000006, 0x00000000, 0x00000003, 0x00000078, 0xffffffd2, 0x00000002,
    0x00000002, 0x00000060, 0x00000004, 0x0004cccc, 0x00000002, 0x00000060, 0x00000006, 0x00000000,
};
u32 g_playerAmmoSecondMoverScript[12] = {
    0x00000003, 0x000000be, 0xffffffd2, 0x00000002, 0x00000002, 0x00000060, 0x00000004, 0x0004cccc,
    0x00000002, 0x00000060, 0x00000006, 0x00000000,
};
u32 g_playerAmmoThirdMoverScriptStandard[12] = {
    0x00000003, 0x00000104, 0xffffffe0, 0x00000002, 0x00000002, 0x00000060, 0x00000004, 0x0004cccc,
    0x00000002, 0x00000060, 0x00000006, 0x00000000,
};
u32 g_playerAmmoThirdMoverScriptAlternate[12] = {
    0x00000003, 0x00000104, 0xffffffd2, 0x00000002, 0x00000002, 0x00000060, 0x00000004, 0x0004cccc,
    0x00000002, 0x00000060, 0x00000006, 0x00000000,
};
u32 g_hudLivesMoverScript[5] = {
    0x00000003, 0x00000010, 0x00000010, 0x00000002, 0x00000000,
};
u32 g_hudScoreMoverScript[7] = {
    0x00000003, 0xffffffae, 0x00000010, 0x00000001, 0x00000002, 0x00000060, 0x00000000,
};
u32 g_hudCountMoverScript[11] = {
    0x00000003, 0xffffffae, 0x00000044, 0x00000001, 0x00000002, 0x00000060, 0x00000003, 0xffffffae,
    0x00000044, 0x00000001, 0x00000000,
};
u32 g_hudSquadMoverScript[11] = {
    0x00000003, 0xffffffae, 0x00000044, 0x00000001, 0x00000002, 0x00000060, 0x00000003, 0xffffffae,
    0x00000044, 0x00000001, 0x00000000,
};
CVector3 g_playerRideOffset = {0.0f, 16.0f, 0.0f};
s32 g_playerAnimatedSpriteScaleX = 1073741824;
f32 g_playerRideInitialSpeedHalf = 34.5599976f;
f32 g_hudSpriteVerticalOffsets[3] = {
    3.14085777e-38f, 3.14077397e-38f, -0.25f,
};
f32 g_hudSpriteHorizontalOffsets[8] = {
    -118.0f, 74.0f, 74.0f, -118.0f, -132.0f, -132.0f, 64.0f, 64.0f,
};
float g_hudPlayerMarkerHorizontalOffsets[3] = {
    24.0f, -12.0f, -48.0f,
};
s16 g_strideSoundHalfwords_us_rev1[29] = {
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, -1, -1, 0, 1, 0,
    1, 0, 1, 0, 1,
};
s32 g_playerSequenceCompletionPending = 0;
float g_playerRideBumpThreshold = 400.0f;
s32 g_weaponActionFiveSpinTarget = 20;
s32 g_weaponChargeSpinTarget = 8;
s32 g_weaponReleaseSpinApproachRate = 1106247680;
short g_ammoClassIconIds[8] = {
    3050, 3051, 3052, -1, 3053, 3054, 3055, 3056,
};
float g_materialCurrentStrengthScales = 0.300000012f;
float g_boneTwistImpulseCurve[24] = {
    0.800000012f, 0.899999976f, 0.914583981f, 0.844434977f, 0.711762011f, 0.538774014f, 0.347678989f, 0.160684004f,
    0.0f, -0.117057003f, -0.192728996f, -0.234150007f, -0.248454005f, -0.242773995f, -0.224244997f, -0.200000003f,
    -0.175960004f, -0.153194994f, -0.131565005f, -0.110927001f, -0.091140002f, -0.0720610023f, -0.0535500012f, -0.035464f,
};
int g_staticObjectResourceSerial = 3670016;
int g_lastStartedPoolSoundHandle = 0;
s32 g_playerViewRenderingEnabled = 1;
unsigned char g_materialIntensityMaskTexture[256] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 7, 17, 21,
    21, 17, 7, 0, 0, 0, 0, 0,
    0, 0, 0, 3, 21, 41, 54, 62,
    62, 54, 40, 21, 3, 0, 0, 0,
    0, 0, 3, 28, 53, 80, 98, 110,
    110, 98, 80, 56, 28, 1, 0, 0,
    0, 0, 23, 56, 88, 121, 145, 159,
    158, 146, 121, 89, 54, 23, 0, 0,
    0, 8, 40, 80, 121, 159, 189, 206,
    206, 190, 159, 121, 78, 41, 8, 0,
    0, 17, 54, 98, 145, 190, 223, 242,
    242, 224, 189, 146, 98, 54, 16, 0,
    0, 23, 62, 110, 159, 206, 242, 255,
    255, 243, 206, 159, 109, 62, 21, 0,
    0, 23, 61, 110, 161, 205, 242, 255,
    255, 243, 206, 159, 109, 64, 23, 0,
    0, 16, 54, 98, 146, 190, 223, 243,
    242, 224, 190, 146, 98, 54, 17, 0,
    0, 7, 40, 80, 121, 159, 189, 207,
    206, 190, 159, 120, 78, 41, 7, 0,
    0, 0, 23, 54, 89, 122, 146, 161,
    159, 146, 121, 88, 54, 21, 0, 0,
    0, 0, 3, 28, 54, 80, 100, 110,
    110, 100, 78, 54, 28, 1, 0, 0,
    0, 0, 0, 3, 21, 40, 54, 62,
    61, 54, 40, 21, 3, 0, 0, 0,
    0, 0, 0, 0, 0, 7, 16, 21,
    21, 17, 7, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
s32 g_geometryEffectGeometryMode = 65536;
s32 g_menuModelFillEnabled = 0;
f32 g_menuModelFillColor[5] = {
    255.0f, 255.0f, 255.0f, 255.0f, 255.0f,
};
unsigned char g_primitiveColorOverrideEnabled = 0;
unsigned char g_primitiveColorOverrideRed = 0;
unsigned char g_primitiveColorOverrideGreen = 0;
unsigned char g_primitiveColorOverrideBlue = 0;
unsigned char g_primitiveAlphaOverrideEnabled = 0;
int g_cachedSurfaceNormalNode = 0;
s32 g_litGeometryResourceKeyFlags = 0;
s32 g_litGeometryResourceKeysChanged = 0;
float g_lightVolumeSphereDistanceLookup[65] = {
    0.0f, 0.353552997f, 0.420448005f, 0.465301991f, 0.5f, 0.528685987f, 0.553340971f, 0.575082004f,
    0.594604015f, 0.612371981f, 0.628717005f, 0.643877029f, 0.658037007f, 0.671337008f, 0.683890998f, 0.69578898f,
    0.707107008f, 0.717904985f, 0.728237987f, 0.738147974f, 0.747673988f, 0.756850004f, 0.765703976f, 0.774259984f,
    0.78254199f, 0.790569007f, 0.798358977f, 0.805926979f, 0.813287973f, 0.820455015f, 0.827437997f, 0.834248006f,
    0.84089601f, 0.847389996f, 0.85373801f, 0.859947979f, 0.866024971f, 0.871977985f, 0.877811015f, 0.883530021f,
    0.88914001f, 0.894644976f, 0.900050998f, 0.90536201f, 0.910579979f, 0.915709972f, 0.920755982f, 0.925719976f,
    0.930604994f, 0.935414016f, 0.940150976f, 0.944817007f, 0.949414015f, 0.953945994f, 0.958414972f, 0.962821007f,
    0.967167974f, 0.971457005f, 0.975690007f, 0.979869008f, 0.98399502f, 0.988068998f, 0.99209398f, 0.996070981f,
    1.0f,
};
float g_lightVolumeConeDistanceLookup[65] = {
    0.0f, 0.125f, 0.176777005f, 0.216506004f, 0.25f, 0.279509008f, 0.306185991f, 0.330718994f,
    0.353552997f, 0.375f, 0.39528501f, 0.414577991f, 0.433012992f, 0.450693995f, 0.467707008f, 0.484122992f,
    0.5f, 0.515388012f, 0.530330002f, 0.544861972f, 0.559017003f, 0.572821975f, 0.586301982f, 0.59947902f,
    0.612371981f, 0.625f, 0.637377024f, 0.649519026f, 0.661437988f, 0.673146009f, 0.684652984f, 0.695971012f,
    0.707107008f, 0.718069971f, 0.728869021f, 0.73951f, 0.75f, 0.760344982f, 0.77055198f, 0.780624986f,
    0.790569007f, 0.800391018f, 0.810092986f, 0.819679976f, 0.829155982f, 0.838524997f, 0.847791016f, 0.856957018f,
    0.866024971f, 0.875f, 0.883882999f, 0.892678976f, 0.90138799f, 0.910013974f, 0.918559015f, 0.92702502f,
    0.935414016f, 0.943728983f, 0.951972008f, 0.96014303f, 0.968245983f, 0.976280987f, 0.984251022f, 0.992156982f,
    1.0f,
};
int g_vertexLightingMode = 1;
s8 g_lightAnimationOffsetTable[100] = {
    -9, -7, -8, -11, 8, 14, 25, 12,
    18, 23, 26, 14, -4, -18, -14, -29,
    -41, -30, -27, -25, -27, -35, -30, -22,
    -31, -27, -17, -14, 0, 2, -2, -13,
    -13, -9, 5, 2, -2, 9, 24, 31,
    34, 29, 21, 24, 10, 13, -3, -6,
    1, 19, 31, 39, 29, 30, 20, 20,
    -1, -15, -26, -20, -24, -31, -29, -24,
    -26, -15, -15, 2, 17, 8, 7, 17,
    14, 9, 12, 12, 4, 12, 5, 10,
    13, 5, -3, -2, -10, -9, -8, -21,
    -21, -24, 87, 0, 0, 0, 0, 0,
    0, 0, 0, 0,
};
f32 g_particleInitialVelocityScale = 1.0f;
float g_particleInitialMotionValue = 1.0f;
u8 g_imageLowBoostNibbleRemap[16] = {
    0, 3, 4, 5, 6, 8, 9, 10,
    11, 12, 14, 15, 15, 15, 15, 15,
};
u8 g_imageHighBoostNibbleRemap[16] = {
    0, 5, 7, 8, 10, 11, 13, 14,
    15, 15, 15, 15, 15, 15, 15, 15,
};
s32 g_playerSequenceWindowEnabled = 1;
s32 g_roundExtraStateUsRev1 = 0;
int g_modeFourFrameCounter = 0;
int g_frontendScreenInitialized = 0;
s32 g_creditsReturnToFrontend = 0;
s32 g_creditsSelectSpawnOnExit = 0;
s32 g_artsendPreviousTextureHoldCount = 0;
s32 g_artsendNextTextureHoldCount = 0;
s32 g_artsendPreviousFrameHoldCount = 0;
s32 g_artsendNextFrameHoldCount = 0;
s32 g_artsendPreviousPageHoldCount = 0;
s32 g_artsendNextPageHoldCount = 0;
s32 g_artsendToggleButtonHeld = 0;
f32 k_xmathAtanQuadrantOffsets[4] = {
    0.0f, 3.14159274f, 0.0f, -3.14159274f,
};
u32 g_numericWidgetClipLeft = 0;
u32 g_numericWidgetClipTop = 0;
u32 g_numericWidgetClipRight = 480;
u32 g_numericWidgetClipBottom = 360;
int g_uiFrameCounter = 0;
int g_ribbonBlendResourceTable[6] = {
    -2146620240, -2146620200, -2146620160, -2146620040, -2146619920, -2146619880,
};
void *g_introTextLines = "";
void *g_gameplayResetMessage = "Flag returned";
void *g_weaponLockedNoticeText = "Function Not Available";
void *g_forceMarkerRemovedText = "ATTRACT REMOVED";
void *g_forceMarkerAttractText = "ATTRACT MARKED";
void *g_forceMarkerRepulseText = "REPULSE MARKED";
void *g_team0SelectedNotice = "Joined Team Coyote";
void *g_team1SelectedNotice = "Joined Team Bear";
void *g_team2SelectedNotice = "Joined Team Cougar";
void *g_team3SelectedNotice = "Joined Team Viper";
void *g_resultsFourPlayerHeadingText = "FRAG FEST";
void *g_resultsThreePlayerHeadingText = "TIME TRIAL";
void *g_tagKillerMessage = "tagged by ";
void *g_tagVictimMessage = "you tagged ";
void * g_captureFlagKillerMessage[3] = {
    "killed by ", "you killed ", "you killed yourself",
};
void *g_captureFlagKillerFollowupMessage = "you lost the flag!!!";
void *g_captureFlagVictimFollowupMessage = "He dropped the flag!!!";
void * g_optionFlagsChangedMessageText[28] = {
    "new cheat enabled", "invincibility activated", "infinite lives activated",
    "all weapons activated", "unlimited ammo activated", "all keys activated",
    "big head mode activated", "tiny mode activated", "stick mode activated",
    "big hands and feet mode activated", "pen and ink mode activated", "gouraud mode activated",
    "juans cheat activated", "zach attack cheat activated", "all map activated",
    "blackout mode activated", "mmmm... tasty frooty stripes", "warp level 1 activated",
    "warp level 2 activated", "warp level 3 activated", "warp level 4 activated",
    "warp level 5 activated", "warp level 6 activated", "warp queen boss activated",
    "warp blind one boss activated", "warp mother boss activated", "warp primagen boss activated",
    "warp credits activated",
};
void *g_playerHealthDropMessage = "low health";
float g_trackLinearInterpolationConstants[2] = {
    1.0f, 1.0f,
};
double g_trackOverlayWidthUnsignedBias = 4294967296.0;
double g_trackOverlayHeightUnsignedBias = 4294967296.0;
float g_trackOverlayAlphaAndColorScales = 1.0f;
float g_trackOverlayGreenScale = 255.0f;
float g_trackOverlayBlueAndAlphaScales = 255.0f;
float g_gradientQuadProjectionDepth = -100.0f;
float g_textureRectangleInclusivePixelOffset = 1.0f;
float g_textureRectangleDerivativeScale = 1024.0f;
float g_textureRectangleCoordinateScales[2] = {
    1024.0f, 1024.0f,
};
float g_fullImageTextureCoordinate = 1.0f;
char g_characterAndTimeFormatText[] = "[CHARACTER]";
char g_resultsBestTimeFormat[] = "%d:%02d";
char g_resultsBestTimePlaceholder[] = "[TIME]";
void *g_cinemaLetterboxEnabled;
f32 g_trackSplineRangeScale = 0.200000003f;
s32 g_introSelectedItem = -1;
int g_pakStartButtonLatched = 0;
s32 g_frontendRenderStateInitialized = 0;
int g_widgetTextBatchMode = -1;
s32 g_combineRenderStateEnabled = 0;
void *g_combineBoundImage;
s32 g_combineBoundImageWidth = 0;
s32 g_combineBoundImageHeight = 0;
s32 g_combineImageRequiresChunks = 0;
s32 g_combineImageChunkState = 0;
int g_combineBoundImagePixelType = 0;
s32 g_combineBoundImageMaskComponent = 0;
int g_combineCachedCombineMode = 0;
s32 g_combineTextureTileMode = 0;
s32 g_combineCachedPrimitiveMode = 0;
s32 g_combineCachedRenderMode = 0;
s32 g_combineTextureRenderMode = 0;
int g_combineCachedStateWord = 0;
void *g_combineLoadedPalette;
s32 g_combineRectangleColor = 0;
s32 g_combineTexturedRectangleState = 0;
s32 g_combinePipelineSyncPending = 0;
int g_imageSwizzleEnabled = 1;
void *g_profileStatisticsScreen;
void *g_courseOptionsScreen;
void *g_characterSelectionMenu;
void *g_trialCatalogueScreen;

void *g_setupScreen;
void *g_pakProfileScreenState;
void *g_equipmentAndResultsScreen;
unsigned char g_loadoutColumnFourItems[8] = {
    0, 0, 0, 152, 0, 0, 19, 151,
};
int g_trialSpecialWeaponIds[10] = {
    10, -2146602724, 173, 5014, 12, -2146602716, 175, 5037,
    11, -2146602720,
};
int g_loadoutWeaponIds[30] = {
    1, -2146602760, 162, 5019, 15, -2146602704, 154, 5025,
    13, -2146602712, 155, 5026, 9, -2146602728, 153, 5018,
    8, -2146602732, 170, 5005, 14, -2146602708, 174, 5007,
    7, -2146602736, 176, 5004, 2, -2146602756,
};
unsigned char g_loadoutColumnOneItems[8] = {
    0, 0, 0, 169, 0, 0, 19, 167,
};
int g_trialBonusWeaponIds[14] = {
    5, -2146602744, 171, 5022, 3, -2146602752, 172, 5011,
    6, -2146602740, 177, 5003, 4, -2146602748,
};
u8 g_encodedCheatCode[100] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    128, 14, 92, 172, 98, 105, 103, 32,
    99, 104, 101, 97, 116, 32, 97, 99,
    116, 105, 118, 97, 116, 101, 100, 0,
    128, 14, 92, 200, 106, 97, 110, 101,
    115, 32, 99, 104, 101, 97, 116, 32,
    97, 99, 116, 105, 118, 97, 116, 101,
    100, 0, 0, 0, 128, 14, 92, 224,
    0, 0, 0, 0, 128, 20, 100, 28,
    128, 20, 100, 178, 128, 20, 101, 72,
    128, 20, 101, 222,
};
