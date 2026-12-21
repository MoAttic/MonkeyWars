/* Resident values from the US revision 1 data segment. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"
#include "RESMGR/STATEPAIR.H"

float g_jumpLinkStartDistance = 50.0f;
float g_jumpLinkNegativeAimTolerance = 0.261799425f;
float g_jumpLinkPositiveAimTolerance = 0.261799425f;
float g_platformLinkStartDistance = 50.0f;
float g_platformBoardingDistance = 50.0f;
float g_platformRiderHorizontalTolerance = 50.0f;
float g_platformExitEndpointDistance = 50.0f;
float g_routeIntermediateNodeReach = 100.0f;
float g_routeFinalNodeReach = 30.0f;
float g_playerSteeringFallDistance = 10.0f;
float g_playerSteeringNegativeFallAngle = 0.261799425f;
float g_playerSteeringPositiveFallAngle = 0.261799425f;
f32 g_playerSteeringFallForward = 0.5f;
f32 g_playerSteeringFirstAirForward = 1.0f;
float g_playerSteeringHeadingOffset = 3.14159274f;
f32 g_playerSteeringAirForward = 1.0f;
f32 g_playerSteeringDescendingPoseForward = -1.0f;
f32 g_playerSteeringAscendingPoseForward = 1.0f;
float g_targetSteeringFallDistance = 10.0f;
float g_targetSteeringNegativeFallAngle = 0.261799425f;
float g_targetSteeringPositiveFallAngle = 0.261799425f;
f32 g_targetSteeringFallForward = 0.5f;
f32 g_targetSteeringFirstAirForward = 1.0f;
float g_targetSteeringHeadingOffset = 3.14159274f;
f32 g_targetSteeringAirForward = 1.0f;
f32 g_targetSteeringDescendingPoseForward = -1.0f;
f32 g_targetSteeringAscendingPoseForward = 1.0f;
float g_difficultyAimAmountScale = 0.636619687f;
float g_difficultyAimHeightOffset = 102.399994f;
float g_difficultyEngagementScale = 0.00999999978f;
float g_difficultyEngagementFirstMultiplier = 0.899999976f;
float g_difficultyEngagementOtherMultiplier = 1.10000002f;
float g_aiAggressionBaseScale = 0.00999999978f;
float g_aiAggressionEasyScale = 0.899999976f;
float g_aiAggressionHardScale = 1.10000002f;
float g_aiCharacterSettingBaseScale = 0.00999999978f;
float g_aiCharacterSettingEasyScale = 0.899999976f;
float g_aiCharacterSettingHardScale = 1.10000002f;
float g_difficultyAimPositiveJitter = 0.261799425f;
float g_difficultyAimNegativeJitter = 0.261799425f;
float g_actionBurstRandomRange = 1.0f;
float g_actionBurstAlternateChance = 0.300000012f;
float g_actionBurstRestartRandomRange = 1.0f;
float g_actionBurstAlternateDelayRandomRange = 1.0f;
float g_actionBurstAlternateAngleLimit = 0.261799425f;
float g_actionBurstPrimaryDelayRandomRange = 1.0f;
float g_actionBurstPrimaryAngleLimit = 0.52359885f;
float g_timedActionWaitRandomScale = 1.0f;
float g_alternatingActionWaitRandomScale = 1.0f;
float g_alternatingActionTargetRange = 94371.8281f;
float g_meterActionEffectDistanceLimit = 41943.0352f;
float g_meterActionChanceRandomRange = 98.0f;
float g_meterActionChanceBase = 1.0f;
float g_actionPulseChanceRandomRange = 98.0f;
float g_actionPulseChanceBase = 1.0f;
float g_actionSettingsRandomRange = 1.0f;
float g_portalEngagementBase = 1.0f;
float g_portalEngagementScale = 0.52359885f;
float g_portalEstimateEmptyDistance = -1.0f;
float g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f;
float g_portalSearchInitialMinimum = -1.0f;
float g_portalFlaggedNodeCost = 51200.0f;
float g_teamMarkerAggressionScale = 0.600000024f;
float g_teamMarkerSeekBaseThreshold = 0.200000003f;
float g_teamMarkerSeekRandomRange = 1.0f;
float g_wheelNegativeAngleWrap = 0.392699093f;
float g_wheelPositiveAngleWrap = 6.28318548f;
float g_wheelSectorAngleOffset = 6.28318548f;
float g_wheelMaximumSectorAngle = 6.18318558f;
float g_wheelMinimumSectorAngle = 0.100000001f;
float g_wheelAngleToSectorScale = 0.159154937f;
float g_wheelSectorConversionLimits[2] = {
    8.0f, 7.0f,
};
f32 g_navigationFarthestDistanceAndArrivalLimits[2] = {
    -1.0f, 212336.625f,
};
f32 g_navigationRetreatDistanceLimit = 849346.5f;
float g_navigationNearbyGoalDistanceLimit = 1048576.0f;
float g_patrolGoalArrivalDistance = 102.399994f;
float g_objectChaseRouteDistanceLimit = 102.399994f;
float g_objectChaseArrivalDistance = 51.1999969f;
float g_timedJumpRouteArrivalDistance = 102.399994f;
float g_particleMaximumSearchDistance = 10000000.0f;
s32 g_actorBehaviorDispatchModes[40] = {
    0, 4, 0, 3, 1, 0, 5, 5,
    0, 3, 0, 2, 6, 6, 1, 0,
    1, 8, 0, 3, 0, 8, 0, 8,
    7, 7, 1, 4, 5, 5, 0, 3,
    0, 8, 0, 8, 0, 8, 0, 8,
};

void *g_ballisticParameterResource;
float g_aiAttackRangeBaseScale = 0.00999999978f;
float g_aiAttackRangeEasyScale = 0.899999976f;
float g_aiAttackRangeHardScale = 1.10000002f;
float g_portalResetSearchValue = -1.0f;
float g_portalRelatedGoalDefaultValue = -1.0f;
float g_pointCentroidUnitScale = 1.0f;
float g_ballisticInverseDistanceScale = 1.0f;
float g_ballisticArcSampleRate = 1.33333337f;
float g_ballisticAccelerationScale = 0.5f;
float g_linkedActorNodeDefaultCost = 51200.0f;
float g_navigationNodeTickCostScale = 10.2399998f;
float g_pickupCategoryNodeCost = -614.399963f;
float k_xmathTangentCosinePhaseOffset = 1.57079637f;
