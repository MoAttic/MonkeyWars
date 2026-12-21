#include "RESMGR/resmgr_stream_callbacks.H"
/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/STATEPAIR.H"

CVector3 k_turretUpDirection = {0.0f, 1.0f, 0.0f};
float k_turretVerticalAimUpperLimit = 0.999989986f;
float k_turretIdentityQuaternionW = 1.0f;
float k_turretVerticalAimLowerLimit = -0.999989986f;
f32 k_turretInvertedAimAngle = 1.57079649f;
float k_turretTurnAngleScale = 0.5f;
f32 k_gameplaySoundWeight_de = 4.0f;
float g_portalNodeInitialValue = -1.0f;
f32 g_portalNodeWaitAndHeightOffset[2] = {
    15.0f, 61.4399986f,
};
float g_behaviorInitialPlayerDistance = 100.0f;
float g_behaviorInitialPlayerLevel = 307.200012f;
double g_actorAnimationUnsignedConversionBias = 4294967296.0;
float g_weaponWheelResetAngleStep = 0.17453295f;
float g_teamWheelResetAngleStep = 1.57079649f;
float g_playerInitialMotionScale = 1.0f;
float g_playerInitialAimScale = 1.0f;
float g_respawnPlayerInitialFade = 1.0f;
float g_respawnPlayerInitialBob = 60.0f;
float g_playerAimDefaultRotationW = 1.0f;
float g_playerAimConeAngleScale = 0.5f;
float g_playerAimForwardDistance = 1.0f;
float g_playerAimPrimaryTurnScale = 0.75f;
float g_playerAimSecondaryTurnScale = 0.75f;
float g_playerAimFallbackTurnScale = 0.5f;
float g_playerAimTurnRootBase = 1.0f;
const f32 g_playerAimSpringAcceleration = 0.0800000057f;
const f32 g_playerAimSpringDamping = 0.519999981f;
const float g_playerAimProbeDistance = -5120.0f;
const float g_playerAimLockProbeDistance = -1024.0f;
const float g_playerAimLockDelay = 11.25f;
const float g_playerAimProbeRadius = 20.4799995f;
const float g_playerAimTargetSpringScale = 1.25f;
const float g_playerAimTargetHeightScale = 0.75f;
float g_playerDefaultOwnerHeight = 82.9439926f;
float g_playerOwnerHeightScale = 0.899999976f;
float g_playerImpulseScale = 15.0f;
f32 g_playerMotionResetAndProbeScales[2] = {
    1.0f, 0.5f,
};
float g_weaponShakeInitialAngle = 90.0f;
float g_weaponShakeAngleRate = 3.0f;
float g_weaponShakeActiveDecay = 6.0f;
float g_weaponShakeIdleDecay = 6.0f;
float g_cameraShakeDistanceComplement = 1.0f;
float g_cameraShakeXAngleScale = 0.0174532942f;
float g_cameraShakeYAngleScale = 0.0174532942f;
float g_cameraShakeZAngleScale = 0.0174532942f;
float g_cameraGameplayAngleScale = 0.5f;
float g_cameraSequenceAngleScale = 0.5f;
const f32 g_cameraFrustumAngleConstants[2] = {
    0.00872664712f, 0.5f,
};
const f32 g_cameraFrustumHeightScale = 1.5f;
char g_camerasText[] = "Cameras";
s32 g_screenMessageAllocationLabel = 1130458469;
float k_menuInitialCounterValue = 1.0f;
float g_cameraViewportHalfScale = 0.5f;
float k_cameraInputSurfaceDistanceScale = 0.09765625f;
float k_cameraInputSurfaceUpperDistance = 11.0f;
float k_cameraInputSurfaceLowerDistance = 5.0f;
float k_cameraFadeResetValue = 1.0f;
float k_floorShakeTargetHorizontal = 0.5f;
float k_floorShakeTargetVertical = 0.25f;
ScalarFloatView k_floorShakeHorizontalBlend = {0.200000003f};
ScalarFloatView k_floorShakeHorizontalScale = {0.0174532942f};
ScalarFloatView k_floorShakeVerticalBlend = {0.100000001f};
ScalarFloatView k_floorShakeVerticalScale = {10.2399998f};
char s_virtualRegionText[] = "Virtual Region";
float k_pagerRequestStatisticScale = 9.99999997e-07f;
float k_pagerRequestStatisticLimit = 2.0f;
float k_pagerMissStatisticScale = 9.99999997e-07f;
float k_pagerMissStatisticLimit = 2.0f;
float g_collisionMotionTimeScale = 0.0666666701f;
float g_collisionMotionDragScale = 15.0f;
float g_collisionMotionMaximumDrag = 1.0f;
float g_collisionMotionHalfStepScale = 0.5f;
float g_collisionMotionRetreatDistance = 1.0f;
float g_collisionRetreatStepScale = 10.2399998f;
float g_collisionMaximumStepHeight = 30.7199993f;
float g_collisionStepHeightClearance = 0.204799995f;
float g_collisionMinimumBounceEnergy = 1.0f;
float g_collisionMinimumBounceDistance = 4.09600019f;
float g_collisionMinimumSlideSpeedSquared = 1.04857612f;
f32 g_collisionBounceOrientationDampingBase = 1.0f;
f32 g_collisionBounceRemainingFractionBase = 1.0f;
f32 g_collisionSlideOrientationDampingBase = 1.0f;
f32 g_collisionSlideRemainingFractionBase = 1.0f;
f32 g_collisionPreservedSlideFractionBase = 1.0f;
f32 g_collisionBlendedSlideDampingBase = 1.0f;
f32 g_collisionBlendedSlideFractionBase = 1.0f;
f32 g_collisionSurfaceGravityScale = 10.2399998f;
f32 g_collisionSlackThresholdFactors_de = 10.2399998f;
float g_collisionCylinderRangeMargin = 1.02400005f;
float g_collisionSegmentPolygonSlackFactor = 10.2399998f;
float g_collisionSegmentDiskSlackFactor = 10.2399998f;
float g_planeInitialContactDistance = 1.0f;
float g_frontPlaneIntersectionInitialFraction = 1.0f;
f32 g_platformCollisionHeightOffsets[2] = {
    0.40959999f, 0.40959999f,
};
float g_collisionDownwardNormalThreshold = 0.699999988f;
float g_collisionUpwardNormalThreshold = 0.699999988f;
float k_collisionHeightMarginScale_de = -0.449999988f;
float k_collisionWallFacingDotLimit_de = -0.707099974f;
float k_collisionFloorProbeDrop_de = 204.799988f;
float k_collisionUpNormalY_de = 1.0f;
float k_collisionGroundSnapDistance_de = 51.1999969f;
float k_collisionGroundContactDistance_de = 1.02400005f;
float k_collisionWallProbeReach_de = 51.1999969f;
float g_cinemaSequenceTimeScale = 0.0666666701f;
f32 k_cinemaFadeRequestValue_de = 1.0f;
float k_cinemaInactiveResponse_de = 47.5f;
float k_cinemaResponseThreshold_de = 1.0f;
float g_cinemaTrackScalarScale = 10.2399998f;
char g_gameObjectResetAnimInfoText[] = "CGameObjectInstance__Reset: anim object info";
char s_actorModelAllocationTag[] = "CGameObjectInstance__Advance: anim object info";
float g_actorGroundRotationUnitW = 1.0f;
f32 g_actorGroundRotationBlendRates[2] = {
    0.125f, 0.0375000015f,
};
char g_actorRotationBlendAndResourceTuning[8] = {
    63, -128, 0, 0, 97, 110, 105, 109,
};
float g_actorRootMotionBlendCoefficients[2] = {
    -2.0f, 3.0f,
};
char s_animModelIndexText[] = "anim model index";
char s_animatedModelText[] = "animated model";
f32 g_activePlayerActorRadius = 122.879997f;
f32 g_collisionShapeRadiusScale = 1.41999996f;
float g_actorBoneAimSourceY = 1.0f;
float g_actorBoneAimUpY = 1.0f;
float g_actorBoneAimAngleScale = 0.5f;
float g_soundContextVolumePercentScale = 0.00392156886f;
float g_soundContextInitialPlaybackScale = 1.0f;
f32 g_initialVoiceUnitScale = 1.0f;
float g_voiceAttenuationInputScale = 0.0111111114f;
float g_voiceAttenuationOutputScale = 32000.0f;
float g_voicePoolInitialUnitScale = 1.0f;
float g_dialogPlaybackTimingConstants[2] = {
    2.14748365e+09f, 32767.0f,
};
float k_musicPlayerInitialUnitValue_de = 1.0f;
float k_musicPlayerInitialSecondValue_de = 125.0f;
double g_rotationTrackFirstSpanTestBias = 4294967296.0;
double g_rotationTrackFirstSpanIndexBias = 4294967296.0;
double g_rotationTrackFirstWrappedIntegerSpanBias = 4294967296.0;
double g_rotationTrackFirstWrappedValueSpanBias = 4294967296.0;
double g_rotationTrackFirstWrappedSpanBias = 4294967296.0;
double g_rotationTrackSecondSpanTestBias = 4294967296.0;
double g_rotationTrackSecondSpanIndexBias = 4294967296.0;
double g_rotationTrackSecondWrappedIntegerSpanBias = 4294967296.0;
double g_rotationTrackSecondWrappedValueSpanBias = 4294967296.0;
double g_rotationTrackSecondWrappedSpanBias = 4294967296.0;
float g_rotationTrackInterpolationUnit = 1.0f;
float g_rootMotionAngleScale = 9.58767268e-05f;
float g_rootMotionFrameAdvanceScale = 0.0666666701f;
float g_rootMotionWrappedAngleScale = 9.58767268e-05f;
float g_rootMotionCurrentAngleScale = 9.58767268e-05f;
char g_resourceWordRequestLabel[] = "ROMLookupTable";
float g_cosineEaseUpperBound = 1.0f;
float g_cosineEaseAngleScale = 3.14159298f;
float g_cosineEaseOutputConstants[2] = {
    1.0f, 0.5f,
};
float g_geometryInitialScale = 2.0f;
unsigned char g_directionMatrixUnitConstants_de[8] = {
    63, 128, 0, 0, 0, 0, 0, 0,
};
float g_matrixUnpackHomogeneousScale = 1.0f;
float g_quaternionInterpolationUnitScale = 1.52587891e-05f;
float g_matrixAndSlerpUnitConstants[2] = {
    1.0f, 1.0f,
};
float g_quaternionInterpolationThresholdConstants[2] = {
    0.707106769f, 1.0f,
};
float g_quaternionSlerpUnitScale = 1.0f;
float g_quaternionIdentityW = 1.0f;
float g_quaternionDirectionUnitScale = 1.0f;
float g_quaternionOppositeDirectionThreshold = 0.999989986f;
float g_quaternionParallelDirectionThreshold = 0.999989986f;
float g_quaternionAxisNormalizeScale = 1.0f;
float g_quaternionHalfAngleScale = 0.5f;
float g_vectorVerticalAngleLowerConstants[2] = {
    1.0f, -1.0f,
};
float g_vectorVerticalAngleUpperConstants[2] = {
    1.0f, 1.57079637f,
};
f32 g_identityAndFixedMatrixConstants[2] = {
    1.0f, 32767.0f,
};
f32 g_matrixClampAndProjectionConstants[2] = {
    -32767.0f, 1.0f,
};
f32 g_translationAndScaleMatrixUnitConstants[2] = {
    1.0f, 1.0f,
};
float g_eulerMatrixHomogeneousScale = 1.0f;
float g_planeProjectionAndDirectionConstants[2] = {
    1.0f, 0.999998987f,
};
ScalarFloatView g_directionVerticalThreshold = {0.999998987f};
float g_directionFallbackAxisScale = 1.0f;
float g_directionMatrixHomogeneousScale = 1.0f;
f32 g_pitchAndRollMatrixUnitConstants[2] = {
    1.0f, 1.0f,
};
const f32 g_swappedCoordinatesAndWrapConstants[2] = {
    1.0f, 6.28318548f,
};
float g_wrappedInterpolationPeriod = 6.28318548f;
float g_wrappedDifferenceUpperPeriod = 6.28318548f;
f32 g_wrappedDifferenceAndApproachConstants[2] = {
    6.28318548f, -3.14159274f,
};
float g_boundedApproachStepConstants[2] = {
    6.28318548f, 3.14159274f,
};
f32 g_wrappedApproachStep = 6.28318548f;
float g_axisAngleMatrixHomogeneousScale = 1.0f;
f32 g_boundedIntegrationAndEaseConstants[2] = {
    1.5f, 1.0f,
};
float g_cachedSurfaceCeilingAverageScale = 0.333333343f;
float g_regionUpQuaternionHalfAngleScale[2] = {
    0.5f, 1.0f,
};
float g_regionWallSlopeThreshold = 0.5f;
float g_regionNormalDefaultUp = 1.0f;
float g_regionMissingPolygonHeight = -14336.0f;
float g_regionVerticalPolygonMeanScale = 0.333333343f;
f32 k_triggerSoundWeight_de = 4.0f;
char g_sceneDirectoryResourceTag[] = "levels index";
char g_objectTypesText[] = "object types";
char g_sceneGeometryResourceTag[] = "intelligence";
char g_sceneSectionTwelveResourceTag[] = "dynamic lights";
char g_sceneSectionFifteenResourceTag[] = "rumble types";
char g_sceneIndexResourceTag[] = "grid sections index";
char g_visibilityHeaderResourceTag[] = "temp vis";
char g_navigationLinksResourceName[] = "level nav links";
float k_initialMinimumCollisionY = 3.40282347e+38f;
s32 s_graphicsetText = 1735549296;
char s_gridSectionText[] = "grid section";
char g_sceneLevelNameRequestTagDe[4] = {
    66, -2, 0, 0,
};
char g_sceneResourceRequestSpareDe[] = "CScene__GetBLLevelData: bllevel data index";
char g_sceneUnpackRequestSpare[] = "CScene__GetBLLevelData: bllevel data";
char g_resultsNameFormat_de[] = "%s";
float g_triggerTimerFrameScale = 15.0f;
f32 g_sceneTransitionCinemaResponseDe = 75.0f;
float g_effectDefinitionDefaultBounds = 122.879997f;
const f32 g_defaultEffectDirectionX = -0.667424023f;
const f32 g_defaultEffectDirectionY = 0.953462005f;
const f32 g_defaultEffectDirectionZ = -0.57207799f;
float g_sessionFrameFadeLimit = 1.0f;
float g_sessionFrameFadeAlphaScale = 255.0f;
float g_frameBuildTickScale = 9.99999997e-07f;
float g_sessionFrameFadeRate = 0.100000001f;
float g_sessionFrameFastFadeRate = 0.5f;
float g_sessionFrameFadeHoldStep = 1.0f;
float g_sessionFrameFadeTransitionThreshold = -4.0f;
float g_sessionFrameMinimumFadeStep = 0.5f;
f32 g_sessionFrameFadeMaximum = 1.0f;
float g_systemTimeFrameScale = 9.99999997e-07f;
float g_systemTimeFrameRate[2] = {
    15.0f, 1.0f,
};
f32 g_snapshotModeTransitionTimer = 1.0f;
float g_gameClockTicksPerSecond = 15.0f;
float g_gameClockUnitIncrement = 1.0f;
float g_gameClockSecondsPerMinute = 60.0f;
double g_primaryScreenEventTickScale = 1000.0;
double g_screenManagerFrameScale = 1000.0;
const f64 k_xmathCeilIntegralLimit = 4503599627370496.0;
const f64 k_xmathCeilSignBoundary = 0.0;
const f64 k_xmathCeilIntegralBias = 1.0;
const f64 k_xmathCeilRoundUpUnit = 1.0;
const f64 k_xmathFractionIntegralLimit = 4503599627370496.0;
const f64 k_xmathFractionSignBoundary = 0.0;
const f64 k_xmathFractionIntegralBias = 1.0;
f32 g_frameHeapHighAllocationStatLowerLimit[2] = {
    -100000000.0f, 100000000.0f,
};
char s_frontendResourceArchiveNameEuX[] = "..\\DATA\\TScredData.exp";
f32 g_ribbonNodeTransformDecayConstants[2] = {
    2.14748365e+09f, 1.0f,
};
f32 g_ribbonNodeTransformCutoffConstants[2] = {
    -3.0f, 1.0f,
};
float g_onscreenDefaultTextScale = 1.0f;
float g_maskedImageTextureCoordinateScale = 4.0f;
float g_maskedImageRectangleCoordinateScale = 4.0f;

float g_weaponWheelInitialSlotScale = 0.25f;
float g_teamWheelInitialSlotScale = 0.25f;
int g_baseAmmoCapacities[8] = {
    50, 50, 5, 1, 3, 1, 1, 5415,
};
s32 g_pickupSavedMusicPlaybackEnabled = 0;
int g_characterModelIds[17] = {
    1120, 1120, 1120, 1120, 1120, 1120, 1120, 1120,
    1120, 1120, 1120, 1120, 1120, 1120, 1120, 1120,
    1120,
};
s32 g_playerSpecialModelIds[1] = {
    1121,
};
int g_fragTagModelId = 1123;
u32 g_hudStatusWidgetMoverScriptFour[15] = {
    0x00000003, 0x0000001c, 0xffffffe0, 0x00000002, 0x00000000, 0x00000001, 0x00000078, 0x00000060,
    0x00000000, 0x00000003, 0x00000078, 0x00000044, 0x00000002, 0x00000006, 0x00000000,
};
u32 g_hudStatusWidgetMoverScriptOne[4] = {
    0x00000001, 0x00000078, 0x00000060, 0x00000000,
};
u32 g_hudStatusWidgetMoverScriptTwo[16] = {
    0x00000001, 0x000000be, 0x00000060, 0x00000000, 0x00000003, 0x000000be, 0xffffffe0, 0x00000002,
    0x00000002, 0x00000060, 0x00000004, 0x0004cccc, 0x00000002, 0x00000060, 0x00000006, 0x00000000,
};
u32 g_hudStatusWidgetMoverScriptThree[4] = {
    0x00000001, 0x00000104, 0x00000060, 0x00000000,
};
u32 g_hudLivesInitialMoverScript[4] = {
    0x00000001, 0x00000010, 0x00000010, 0x00000000,
};
u32 g_hudScoreInitialMoverScript[4] = {
    0x00000001, 0xffffffae, 0x00000010, 0x00000000,
};
u32 g_hudCountInitialMoverScript[4] = {
    0x00000001, 0xffffffae, 0x00000044, 0x00000000,
};
u32 g_hudSquadInitialMoverScript[4] = {
    0x00000001, 0xffffffae, 0x00000044, 0x00000000,
};
short g_playerStateDialogGroups[8] = {
    0, 299, 299, 299, 299, 299, 299, 299,
};
f32 g_playerAimMarkerDepth = 3.0f;
float g_playerDebugThrowHeadingOffset = 0.0f;
float g_playerDebugThrowDistance = 102.399994f;
float g_cameraViewportBottomInset = 3.0f;
float g_cameraViewportTopInset = 0.0f;
f32 g_cameraViewportLeftInset = 0.0f;
float g_cameraViewportRightInset = 0.0f;
int g_pagerLastMappedSlot = -2054;
f32 k_collisionSurfaceOffsetScales[2] = {
    0.0199999996f, 0.0199999996f,
};
float k_collisionRetreatStepBase_de = 0.0199999996f;
float g_collisionSlackThreshold = 0.100000001f;
int g_collisionMovementCount = 0;
int g_collisionPeakMovementCount = 0;
int g_collisionSweepCount = 0;
int g_collisionPeakSweepCount = 0;
int g_cinemaLastUpdatedFrame = -1;
int g_actorRootMotionSampleCount = 0;
int g_resourceCacheNodeCapacity = 1024;
s32 g_resourceHashBucketCount = 0;
u32 g_resourceHashSlotCount = 0;
u32 g_audioFxConfigParams[50] = {
    0x00000006, 0x000012c0, 0x000000a0, 0x000003b0, 0x00002666, 0xffffd99a, 0x00000aff, 0x00000000,
    0x00000000, 0x00003fff, 0x000001a0, 0x00000300, 0x00003333, 0xffffcccd, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000310, 0x00000390, 0x00004ccc, 0xffffb334, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000680, 0x00000b30, 0x00003333, 0xffffcccd, 0x00000a9f, 0x00000000,
    0x00000000, 0x00003fff, 0x000007c0, 0x000009c0, 0x0000371b, 0xffffc8e5, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000040, 0x000011f0, 0x00004bb8, 0x00000000, 0x00004fff, 0x00000000,
    0x00000000, 0x000054ff,
};
int g_lastStoppedPoolSoundHandle = 0;
u8 g_controllerPresenceBits[4] = {
    0, 0, 0, 0,
};
u8 g_connectedControllerProfileCount[2] = {
    0, 0,
};
int g_frontendTransitionCountdown = 0;
s32 g_pointLightSavedBufferOffset = 0;
u8 g_savedPlayerModelLighting[4] = {
    56, 56, 56, 0,
};
u8 g_savedSecondaryMenuByteOptions[2] = {
    255, 255,
};
u8 g_sceneLightDirection[8] = {
    214, 30, 220, 0, 0, 0, 0, 0,
};
extern unsigned char g_playerModelLighting[];
uintptr_t g_cameraViewDisplayListFirst[12] = {
    0xd9000000, 0x00000000, 0xd9ffffff, 0x00000001, 0xdb020000, 0x00000018, 0xdc08060a, (uintptr_t)(g_playerModelLighting + 8),
    0xdc08090a, (uintptr_t)g_playerModelLighting, 0xdf000000, 0x00000000,
};
uintptr_t g_cameraViewDisplayListSecond_de[24] = {
    0xe3000a01, 0x00000000, 0xe3000800, 0x00000000, 0xe3000f00, 0x00000000, 0xe3001001, 0x00000000,
    0xe3000d01, 0x00000000, 0xe3000c00, 0x00080000, 0xe3001201, 0x00002000, 0xe3001402, 0x00000c00,
    0xe3001700, 0x00000000, 0xe2001e01, 0x00000000, 0xe7000000, 0x00000000, 0xdf000000, 0x00000000,
};
u32 g_geometryPreviousModePreset = 4294967295;
int g_geometryPreviousCombineMode = -1;
s32 g_geometryFogEffectEnabled = 1;
int g_geometryOpaqueRenderMode = -1006632960;
int g_geometryTranslucentRenderMode = -939524096;
int g_cachedCeilingCrossProductNode = 0;
void *g_regionCachedEdgePolygon;
void *g_regionCachedNormalPolygon;
s32 g_sessionUpdateResetFlag = 1;
u32 g_gameFrameCounter = 0;
s32 g_lightingBufferIndex = 0;
u32 g_gameLoopFrameCount = 0;
int g_sessionUpdateCount = 0;
f32 literals_Scene_GetPlatformRoutePoint = 1.0f;
f32 g_roundTimerStep = 1.0f;
float g_particleSimulationTimeScale = 1.0f;
float g_skyRotorSpinScale = 1.0f;
f32 rwFrameBuildSeconds = 0.0f;
s32 g_screenImageResourcesEnabled = 0;
s32 g_expansionMemoryIntroEnabled = 1;
s32 g_introExitPending = 1;
u32 g_maximumDisplayListBytes = 0;
s32 g_textureVariationBypassEnabled = 0;
int g_textureCacheResource = 0;
unsigned int g_texturePaletteOverrideEnabled = 1;
s32 g_resourceCompletionWorkerPriority = 15;
s32 g_audioWorkerThreadPriority = 16;
int g_cartridgeReadWorkerPriority = 17;
int g_defaultCameraSurfaceType = -1;
int g_xplusRandomState = 1;
int g_stdioResourceOpenCount = 0;
int g_stdioResourceReadyCookie = 305419896;
int g_stdioFormattedLength = 0;
ResourceOpenCallback g_stdioOpenCallback;
void (*g_stdioCloseCallback)(void);
ResourceReadCallback g_stdioReadCallback;
int (*g_stdioWriteCallback)(void);
ResourceSeekCallback g_stdioSeekCallback;
unsigned int (*g_stdioTellCallback)(void);
int (*g_stdioEndCallback)(void);
MemoryStreamBuffer g_stdioResourceStream;
s32 g_frameHeapsAllocated = 0;
uintptr_t g_frameHeapBuffers[2] = {
    0, 0,
};
f32 g_frameHeapFreeByteStats[3] = {
    0.0f, 100000000.0f, -100000000.0f,
};
f32 g_frameHeapLowUsageStats[3] = {
    0.0f, 100000000.0f, -100000000.0f,
};
f32 g_frameHeapHighUsageStats[3] = {
    0.0f, 100000000.0f, -100000000.0f,
};
int g_frontendModeOneState = 1;
struct StatePair g_frontendTimerState = {0.0f, 1};
u32 g_particleQuadDisplayListState[2] = {
    0x00000000, 0x00000000,
};
unsigned char g_hudSecondaryByteLookupSource[236] = {
    95, 0, 65, 1, 66, 2, 67, 3,
    68, 4, 69, 5, 70, 6, 71, 7,
    72, 8, 73, 9, 74, 10, 75, 11,
    76, 12, 77, 13, 78, 14, 79, 15,
    80, 16, 81, 17, 82, 18, 83, 19,
    84, 20, 85, 21, 86, 22, 87, 23,
    88, 24, 89, 25, 90, 26, 97, 1,
    98, 2, 99, 3, 100, 4, 101, 5,
    102, 6, 103, 7, 104, 8, 105, 9,
    106, 10, 107, 11, 108, 12, 109, 13,
    110, 14, 111, 15, 112, 16, 113, 17,
    114, 18, 115, 19, 116, 20, 117, 21,
    118, 22, 119, 23, 120, 24, 121, 25,
    122, 26, 48, 27, 49, 28, 50, 29,
    51, 30, 52, 31, 53, 32, 54, 33,
    55, 34, 56, 35, 57, 36, 44, 37,
    126, 38, 94, 39, 46, 40, 91, 41,
    93, 42, 95, 43, 36, 44, 5, 45,
    6, 46, 7, 47, 33, 48, 64, 49,
    40, 50, 41, 51, 58, 52, 61, 53,
    35, 54, 45, 55, 43, 56, 63, 57,
    39, 58, 59, 59, 47, 60, 42, 61,
    38, 62, 2, 63, 3, 64, 223, 65,
    224, 66, 225, 67, 226, 68, 228, 69,
    232, 70, 233, 71, 234, 72, 235, 73,
    236, 74, 237, 75, 238, 76, 239, 77,
    242, 78, 243, 79, 244, 80, 246, 81,
    249, 82, 250, 83, 251, 84, 252, 85,
    241, 86, 231, 87, 230, 88, 191, 89,
    161, 90, 0, 0,
};
unsigned char g_hudPrimaryByteLookupSource[236] = {
    95, 0, 65, 1, 66, 2, 67, 3,
    68, 4, 69, 5, 70, 6, 71, 7,
    72, 8, 73, 9, 74, 10, 75, 11,
    76, 12, 77, 13, 78, 14, 79, 15,
    80, 16, 81, 17, 82, 18, 83, 19,
    84, 20, 85, 21, 86, 22, 87, 23,
    88, 24, 89, 25, 90, 26, 97, 1,
    98, 2, 99, 3, 100, 4, 101, 5,
    102, 6, 103, 7, 104, 8, 105, 9,
    106, 10, 107, 11, 108, 12, 109, 13,
    110, 14, 111, 15, 112, 16, 113, 17,
    114, 18, 115, 19, 116, 20, 117, 21,
    118, 22, 119, 23, 120, 24, 121, 25,
    122, 26, 48, 27, 49, 28, 50, 29,
    51, 30, 52, 31, 53, 32, 54, 33,
    55, 34, 56, 35, 57, 36, 44, 37,
    126, 38, 94, 39, 46, 40, 91, 41,
    93, 42, 95, 43, 36, 44, 5, 45,
    6, 46, 7, 47, 33, 48, 64, 49,
    40, 50, 41, 51, 58, 52, 61, 53,
    35, 54, 45, 55, 43, 56, 63, 57,
    39, 58, 59, 59, 47, 60, 42, 61,
    38, 62, 2, 63, 3, 64, 223, 65,
    224, 66, 225, 67, 226, 68, 228, 69,
    232, 70, 233, 71, 234, 72, 235, 73,
    236, 74, 237, 75, 238, 76, 239, 77,
    242, 78, 243, 79, 244, 80, 246, 81,
    249, 82, 250, 83, 251, 84, 252, 85,
    241, 86, 231, 87, 230, 88, 191, 89,
    161, 90, 0, 0,
};
u32 g_hudFirstPanelMoverScript[4] = {
    0x00000001, 0x00000000, 0xffffffd8, 0x00000000,
};
u32 g_hudSecondPanelMoverScript[4] = {
    0x00000001, 0x00000000, 0xffffffec, 0x00000000,
};
u32 g_firstStatusBarMoverScript[5] = {
    0x00000003, 0x00000000, 0x00000000, 0x00000002, 0x00000000,
};
u32 g_secondStatusBarMoverScript[12] = {
    0x00000003, 0x00000000, 0x00000000, 0x00000002, 0x00000000, 0x00000003, 0x00000000, 0xffffffd8,
    0x00000002, 0x00000000, 0x454e5420, 0x4f4e2053,
};
char g_screenMessageSubstitutionReplacement[] = "";
char g_screenMessageSubstitutionSource[] = "<use this to fade out cinema text>";
void *g_pickupFlagCarriedText = "Flag was claimed";
void *g_pickupReactionOneText = "Slow Time...";
void *g_pickupReactionTwoText = "Blast Shield...";
void *g_pickupReactionFourText = "Regeneration...";
void *g_pickupReactionEightText = "Petrify...";
void *g_pickupReactionSixteenText = "Damage Reversal...";
void *g_pickupReactionThirtyTwoText = "Invisibility...";
void *g_pickupReactionSixtyFourText = "Life Force Vampire...";
void *g_pickupReactionOneTwentyEightText = "Speed Burst...";
void *g_pickupReactionTwoFiftySixText = "Teleportation...";
void *g_pickupReactionFiveTwelveText = "Massive Damage...";
void *g_pickupReactionOneThousandTwentyFourText = "Invunerability...";
void *g_pickupReactionTwoThousandFortyEightText = "Bullet Shield...";
void *g_pickupReactionFourThousandNinetySixText = "Energy Absorption...";
void *g_pickupReactionDefaultText = "Something Else...";
void *g_firstStatusBarTarget = "Shield";
void *g_pickupEffectClearedText = "Embryo Destroyed";
void * g_slotSelectionTextReferenceShared1[29] = {
    "<EMPTY>", "<NEW PLAYER>", "TUROK",
    "WARRIOR", "MASTER", "ADON",
    "SEEKER", "HUNTRESS", "CAMPAIN",
    "SLAVER", "TYRANT", "FIREBORN",
    "ICELORD", "ENTRAIL", "MITES",
    "COMPIES", "TEDDIES", "JUGGNAUT",
    "SLOTH", "MAULER", "DRONE",
    "GRUNT", "SLAVE", "SOLDIER",
    "CAPTAIN", "KING", "BASTILLE",
    "TAL SET", "SYRA",
};
void * g_slotSelectionTextReferenceShared3[16] = {
    "SYMBIONT", "GUARDIAN", "RAVAGE",
    "CYCLOPS", "LORDDEAD", "MAGGOT",
    "VILE", "ELITE", "BIOBOT",
    "KILLBOT", "DEATH", "REAPER",
    "MAW", "RAPTOR", "SLAG",
    "CLAW",
};
void * g_characterPreviewTextReferenceShared1[12] = {
    "WARCLUBS", "TUROK", "MANTID DRONE",
    "CAMPAIGNER", "FIREBORN", "MANTID SOLDIER",
    "ADON", "LORD OF THE DEAD", "ELITE GUARD",
    "GUARDIAN", "JUGGERNAUT", "OBLIVION SPAWN",
};
void *g_characterPreviewTextReferenceShared2 = "BASTILLE";
void *g_characterPreviewTextReferenceShared3 = "SYRA";
void *g_characterPreviewTextReferenceShared4 = "SYMBIONT";
void *g_characterPreviewTextReferenceShared5 = "TAL SET";
void *g_resultsRoundsOneFormat = "capture the flag %d time";
void *g_resultsRoundsTwoFormat = "capture the flag %d times";
void *g_resultsRoundsThreeFormat = "acquire %d team captures";
void *g_resultsLapsOneFormat = "tag the monkey %d time";
void *g_resultsLapsTwoFormat = "tag the monkey %d times";
void *g_resultsLapsThreeFormat = "acquire %d creature tags";
void *g_resultsLapsFourFormat = "acquire %d frag";
void *g_resultsLapsFiveFormat = "acquire %d frags";
void *g_resultsGoalOneFormat = "acquire %d team frag";
void *g_resultsGoalTwoFormat = "acquire %d team frags";
void *g_resultsTimeLimitFormat = "in %02d seconds or less";
void *g_resultsMinutesSecondsOneFormat = "in %d minute and %02d seconds or less";
void *g_resultsMinutesSecondsTwoFormat = "in %d minutes and %02d seconds or less";
void *g_resultsMinutesTwoFormat = "in %d minutes or less";
void *g_resultsPlayerOrLivesOneFormat = "with %d life";
void *g_pakDialogTextReferenceShared1 = "with %d lives";
void *g_resultsGoalLabelFormat = "defeat %s";
void *g_resultsGoalValueFormat = "defeat both %s and %s";
void *g_slotSelectionTextReferenceShared4 = "every man for themselves";
void *g_defaultPlayerNameOne = "player 1";
void *g_defaultPlayerNameTwo = "player 2";
void *g_defaultPlayerNameThree = "player 3";
void *g_defaultPlayerNameFour = "player 4";
void *g_graphicsMicrocodeData;
void *g_alternateGraphicsMicrocodeData;
char s_cinemaText[] = "Cinema";
float g_trackInitialYawOffset = 1.57079637f;
f32 g_trackSplineOutputBounds[2] = {
    1.0f, 47.5f,
};
float g_trackSmoothInterpolationConstants[2] = {
    3.0f, 1.0f,
};
f32 g_trackCameraScaleAndYawOffset[2] = {
    10.2399998f, 1.57079637f,
};
char s_displayBufferText[] = "Display Buffer";
char s_colorFramesAndZBufferText[] = "color frame buffers + z buffer";
char s_displayListsText[] = "display lists";
char s_audioHeapText[] = "audio heap";
char s_frontendResourceOpenMode[] = "rb";
f64 g_formatNegativeThreshold = 0.0;
double g_formatDefaultPrecisionScale = 1000000.0;
double g_formatPositivePrecisionBase = 10.0;
f64 g_formatZeroPrecisionScale = 1.0;
double g_formatNegativePrecisionBase = 0.1;
double g_formatPrecisionPowerIdentity = 1.0;
f64 g_formatRoundingNumerator = 0.5;
double g_formatFixedZero = 0.0;
double g_formatFixedMinimum = 9.999999747378752e-05;
double g_formatFractionCarryUnit = 1.0;
double g_formatFractionDecimalBase = 10.0;
double g_formatIntegerZero = 0.0;
double g_formatDirectIntegerLimit = 2147483647.0;
double g_formatLargeIntegerLimit = 0.5;
double g_formatLargeIntegerReciprocalBase = 0.1;
double g_formatLargeIntegerRoundingBias = 0.05000000074505805;
double g_formatLargeIntegerDecimalBase = 10.0;
double g_formatNormalizationDecimalBase = 10.0;
double g_formatScientificReciprocalBase = 0.10000000149011612;
double g_formatScientificDigitLimit = 0.0;
double g_formatScientificRoundingBase = 1.0;
double g_formatScientificValueScale = 10.0;
double g_formatScientificPrecisionScale = 0.1;
double g_formatScientificRoundingNumerator = 0.5;
double g_formatScientificFractionCarryUnit = 1.0;
double g_formatMantissaCarryLimit = 10.0;
double g_formatMantissaDecimalScale = 0.1;
f64 g_formatScientificFractionDecimalBase = 10.0;
char g_printfLowercaseHexDigits[] = "0123456789abcdef";
char g_formatUppercaseHexDigits[] = "0123456789ABCDEF";
const u8 g_formatPercentText[2] = {
    0, 0,
};
const f32 g_pakMenuAnimationLimits[4] = {
    1.0f, 0.400000006f, 1.0f, 0.400000006f,
};
float g_menuPanelOpenRate = 0.400000006f;
float g_menuPanelOpenLimit = 1.0f;
float g_menuPanelCloseRate = 0.400000006f;
s32 g_cinemaPlaybackFlag = 1;
s32 g_controllerPakProbeActive = 0;
void *g_controllerPakNoteLists;
void *g_controllerPakProbeResource;
u32 g_displayListCapacityUsRev1 = 11264;
int g_secondaryDisplayListCapacity = 512;
int g_frontendVideoModeCounts[2] = {
    3, 3,
};
s32 g_frontendViewportWidth = 1;
s32 g_frontendViewportHeight = 1;
s32 g_frontendWidgetStateChanged = 0;
s32 g_frontendArchiveResident = 0;
u8 g_formatSpacePadding[16] = {
    32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 32,
};
u8 g_formatZeroPadding[16] = {
    48, 48, 48, 48, 48, 48, 48, 48,
    48, 48, 48, 48, 48, 48, 48, 48,
};
unsigned char g_frontendKeyUnlockEntries[104] = {
    0, 0, 0, 0, 0, 0, 0, 35,
    62, 15, 92, 41, 62, 15, 92, 41,
    62, 15, 92, 41, 62, 15, 92, 41,
    67, 32, 0, 0, 67, 72, 0, 0,
    67, 32, 0, 0, 67, 72, 0, 0,
    66, 32, 0, 0, 194, 112, 0, 0,
    194, 200, 0, 0, 194, 32, 0, 0,
    194, 112, 0, 0, 194, 200, 0, 0,
    65, 232, 0, 0, 194, 190, 0, 0,
    194, 140, 0, 0, 193, 232, 0, 0,
    194, 190, 0, 0, 194, 140, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    255, 255, 255, 236, 255, 255, 255, 236,
};
void *g_currentStagePreset;
s32 g_scenarioArenaSelectionTable[157] = {
    0, 786, 816, 2, 1, 785, 860, 2,
    2, 787, 835, 2, 3, 799, 801, 2,
    4, 804, 788, 2, 5, 844, 841, 1,
    6, 853, 858, 0, 7, 824, 827, 3,
    8, 800, 817, 2, 9, 831, 829, 3,
    10, 803, 859, 2, 11, 793, 798, 2,
    12, 820, 834, 3, 13, 802, 805, 2,
    14, 843, 846, 1, 15, 852, 855, 0,
    16, 794, 796, 2, 17, 809, 806, 2,
    18, 808, 811, 2, 19, 830, 832, 3,
    20, 836, 839, 1, 21, 795, 797, 2,
    22, 851, 854, 0, 23, 807, 810, 2,
    24, 819, 822, 3, 25, 837, 840, 1,
    26, 814, 812, 2, 27, 818, 821, 3,
    28, 842, 845, 1, 29, 848, 833, 3,
    30, 847, 849, 3, 31, 826, 823, 3,
    32, 857, 856, 0, 33, 838, 850, 1,
    34, 825, 828, 3, 35, 790, -1, 2,
    0, 792, -1, 3, 0, 791, -1, 1,
    0, 789, -1, 0, 0,
};
int g_pakProfileRequestedPhase = 0;

s32 (*g_stdioScratchCallback)(s32 *);
s32 (*g_stdioArgumentWriteCallback)(s32 *, s32, s32);
