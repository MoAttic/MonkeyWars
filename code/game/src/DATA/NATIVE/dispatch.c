#include <stddef.h>
#include <stdint.h>
#include "COMMON/GAMEPLAY_SOUND_ENTRY.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"

extern void Action_ActivateBreakableState();
extern void Action_ClearBreakableState();
extern void Action_DisableTriggerActor();
extern void Action_EnableTriggerActor();
extern void Action_RequestActiveState();
extern void Action_RequestInactiveState();
extern void Action_RequestStateOff();
extern void Action_RequestStateOn();
extern void Action_SetEnterHandler();
extern void Action_ToggleActorState();
extern void Actionai_DisableTrigger();
extern void Actionai_EnableTrigger();
extern void Actionai_InitBreakableMotion();
extern void DamageAI_InitializeDispatch();
extern void DamageAI_RequestCurrentActorState();
extern void Device_EnableTriggerActor();
extern void Device_RequestAndSetActiveState();
extern void Gsky_FloorSurfaceNoOp();
extern void Link_CaptureActorTransform();
extern void Link_ClearActorFlagMask();
extern void Link_ClearActorStateBit();
extern void Link_DeactivateActorState();
extern void Link_DispatchTriggerAudio();
extern void Link_PlayTriggerSound();
extern void Link_PlayTriggerSoundCallback();
extern void Link_RequestGlobalTrack();
extern void Link_RequestOwnerTrack();
extern void Link_SelectTriggerMusic();
extern void Link_SetActorFlagMask();
extern void Link_SetActorStateBit();
extern void Link_SetTriggerTrack();
extern void Link_SetTriggerTrackCallback();
extern void MovingAI_ClearActorStateActive();
extern void MovingAI_DisableTriggerActor();
extern void MovingAI_EnableTriggerActor();
extern void MovingAI_InitializeDeviceHealth();
extern void MovingAI_InitializeMotionDispatch();
extern void MovingAI_SetActorStateActive();
extern void PlayerMatrix_ActivateMotion();
extern void PlayerMatrix_ClearCollisionBit();
extern void PlayerMatrix_ClearUnsupportedOpenFlag();
extern void PlayerMatrix_DeactivateMotion();
extern void PlayerMatrix_DisableEventActor();
extern void PlayerMatrix_EnableCollisionFlags();
extern void PlayerMatrix_EnableEventActor();
extern void PlayerMatrix_MarkCloseRequested();
extern void PlayerMatrix_MarkOpenAndResetTimer();
extern void PlayerMatrix_RequestClose();
extern void PlayerMatrix_RequestOpen();
extern void Player_AimPreviousPositionAtReset();
extern void Player_BeginJump();
extern void Player_ClearGlobalFlagBit();
extern void Player_EmptyHandlerAfterAimPreviousPositionAtReset_de();
extern void Player_EmptyHandlerAfterResetObjectVelocity_de();
extern void Player_EmptyHandlerAfterResetStunFlags_de();
extern void Player_EmptyHandlerAfterStartMovingOnStickInput_de();
extern void Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de();
extern void Player_EmptyHandlerBeforeUpdateGroundMoveState_de();
extern void Player_ResetStunAndReleaseHandles();
extern void Player_ResetStunFlags();
extern void Player_StartMovingOnStickInput();
extern void Player_UpdateFloatPose();
extern void Player_UpdateFloatingState();
extern void Player_UpdateFlyMode();
extern void Player_UpdateGroundMoveState();
extern void Player_UpdateJumpAscent();
extern void Player_UpdateLateralLeap();
extern void Player_UpdateLeapMotion();
extern void Player_UpdateStandingState();
extern void Player_UpdateSwimmingState();
extern void Player_UpdateWadingState();
extern void Playerai_BeginRoundEndWait();
extern void Playerai_ClearPlayerWeaponLock();
extern void Playerai_EnterMovingSequenceState();
extern void Playerai_EnterStoppedSequenceState();
extern void Playerai_InitializeActorModelEffect();
extern void Playerai_NoopRoundEndWaitFirst_de();
extern void Playerai_NoopRoundEndWaitSecond_de();
extern void Playerai_NoopShortSequenceWaitFirst_de();
extern void Playerai_NoopShortSequenceWaitSecond_de();
extern void Playerai_OffsetActorForState15();
extern void Playerai_RequestTrackFifty();
extern void Playerai_ResetPlayerAfterDeath();
extern void Playerai_ResetPlayerWeaponLock();
extern void Playerai_SetRunEndFlag();
extern void Playerai_StartPlayerSequence60();
extern void Playerai_StartPlayerSequence71();
extern void Playerai_StartPlayerSequence72();
extern void Playerai_StartPlayerSequence73();
extern void Playerai_StartPlayerSequence74();
extern void Playerai_StartSequence11();
extern void Playerai_StartSequence12();
extern void Playerai_StartSequence13();
extern void Playerai_StartSequence14();
extern void Playerai_StartSequence15();
extern void Playerai_StartSequence20();
extern void Playerai_StartSequence30();
extern void Playerai_StartSequence40();
extern void Playerai_StartSequence50();
extern void Playerai_StartSequence70();
extern void Playerai_StartSequenceTen();
extern void Playerai_UpdateHazardDamage();
extern void Playerai_UpdateRoundEndViewAngles();
extern void Playerai_UpdateRoundEndWait();
extern void Playerai_UpdateRunEndTransition();
extern void Playerai_UpdateSequence11Wait();
extern void Playerai_UpdateSequence12Wait();
extern void Playerai_UpdateSequence13Wait();
extern void Playerai_UpdateSequence14Wait();
extern void Playerai_UpdateSequence15Wait();
extern void Playerai_UpdateSequence20Wait();
extern void Playerai_UpdateSequence30Wait();
extern void Playerai_UpdateSequence40Wait();
extern void Playerai_UpdateSequence50Wait();
extern void Playerai_UpdateSequence60RunEndPose();
extern void Playerai_UpdateSequence60Wait();
extern void Playerai_UpdateSequence70Wait();
extern void Playerai_UpdateSequence71RunEndPose();
extern void Playerai_UpdateSequence72RunEndPose();
extern void Playerai_UpdateSequence73RunEndPose();
extern void Playerai_UpdateSequence74RunEndPose();
extern void Playerai_UpdateTargetFacing();
extern void Playerai_UpdateTravelSequence();
extern void Playerai_UpdateWalkingMovement();
extern void Session_AdvanceIntroForMemorySize();
extern void Session_AdvanceToModeEight();
extern void Session_AdvanceToModeFive();
extern void Session_AdvanceToModeFour();
extern void Session_ClearSessionPlayerPools();
extern void Session_DrawCenteredIntroText();
extern void Session_DrawFullscreenBackdrop();
extern void Session_DrawIntroBackdrop();
extern void Session_DrawMode10Session();
extern void Session_DrawMode11Session();
extern void Session_DrawMode12Session();
extern void Session_DrawMode15Revision1();
extern void Session_DrawMode16Credits();
extern void Session_DrawMode17Credits();
extern void Session_DrawMode18();
extern void Session_DrawMode19();
extern void Session_DrawMode4Backdrop();
extern void Session_DrawMode5Session();
extern void Session_DrawMode6();
extern void Session_DrawMode8Session();
extern void Session_DrawMode9Session();
extern void Session_DrawRoundTimeoutSession();
extern void Session_DrawSessionWithRoundTimeout();
extern void Session_DrawTransitionMode();
extern void Session_EnterPendingSessionMode();
extern void Session_UpdateBootPakProbe();
extern void Session_HandleMode10Input();
extern void Session_HandleMode11Input();
extern void Session_HandleMode12Input();
extern void Session_HandleMode16CreditsInput();
extern void Session_HandleMode17CreditsInput();
extern void Session_HandleMode5Input();
extern void Session_HandleMode7Transition();
extern void Session_HandleMode9Input();
extern void Session_InitializeMode15Revision1();
extern void Session_InitializeMode16Credits();
extern void Session_InitializeMode17Credits();
extern void Session_InitializeMode18();
extern void Session_InitializeMode19();
extern void Session_InitializeMode2();
extern void Session_InitializeMode6();
extern void Session_InitializeMode8Scene();
extern void Session_InitializeTransitionMode();
extern void Session_ResetMode10Items();
extern void Session_ResetMode11Items();
extern void Session_ResetMode12Items();
extern void Session_ResetMode4Effects();
extern void Session_ResetMode5Items();
extern void Session_ResetMode9Items();
extern void Session_ResetSceneForIntro();
extern void Session_ResumeSelectedSession();
extern void Session_SetMode7AudioState();
extern void Session_SetupLoadingBackdropRev1();
extern void Session_StartRound();
extern void Session_UpdateActiveSession();
extern void Session_UpdateMode15Revision1();
extern void Session_UpdateMode18();
extern void Session_UpdateMode19();
extern void Session_UpdateMode6();
extern void Session_UpdateMode8();
extern void SpawnAI_InitializeActionDelay();
extern void SpawnAI_InitializeActorDispatch();
extern void Triggered_ClearCollisionAndActivate();
extern void Triggered_DeactivateForSequence();
extern void Triggered_DisableTriggeredActorState();
extern void Triggered_EnableTriggeredActorState();
extern void Triggered_InitializeMotionState();
extern void Triggered_ResetMotionState();
extern void Triggered_SetPairedDefinitionBytes();
extern void Triggered_StartTriggerAnimation();
extern void Turret_Construct();
extern void Turret_LinkEffect_Activate();
extern void Turret_LinkEffect_MakeVisible();
extern void Turret_Setup();
extern void Weapon_AdvanceSpinAndTriggerMode();
extern void Weapon_ApplyScaledSideYaw();
extern void Weapon_ApplySideDependentYaw();
extern void Weapon_ApproachSpinPhaseAndRelease();
extern void Weapon_EaseSpinForActionFive();
extern void Weapon_EmptyAlternateFireHook();
extern void Weapon_EmptyChargeStateHook();
extern void Weapon_EnterChargeStateWithCues();
extern void Weapon_InitializeChargeAndStartupCues();
extern void Weapon_InitializeChargeForWeaponEight();
extern void Weapon_InitializeChargeForWeaponFive();
extern void Weapon_InitializeFireStateCallbacks();
extern void Weapon_PlayStartupCue80C();
extern void Weapon_PlayStartupCue9E2();
extern void Weapon_ReleaseHandlesAndExitState39();
extern void Weapon_ReleaseLinkedActorHandles();
extern void Weapon_RequestReleaseOnEnabledEvent();
extern void Weapon_ResetControllerAndSpin();
extern void Weapon_SetDelayAndRequestStateEight();
extern void Weapon_TranslateEventSixByPitch();
extern void Weapon_UpdateAlternateTriggerCompletion();
extern void Weapon_UpdateHeldAlternateFire();
extern void Weapon_UpdateIdleWeaponSelection();
extern void Weapon_UpdateNormalFireAction();
extern void Weapon_UpdateSpecialFireAndAmmo();
extern void Weapon_UpdateTriggerReleaseState();
extern void Weaponai_DecaySpinAndActivateEffect();
extern void Weaponai_InitializeSwitchForSingleRound();
extern void Weaponai_SelectReleasedFireState();
extern void Weaponai_SettleSpinToThirdTurn();
extern void Weaponai_ToggleFiringModeWithAmmoCheck();
extern void Weaponai_TryEnterAlternateAmmoMode();
extern void Weaponai_TryEnterAlternateStateEight();
extern void Weaponai_TryEnterAmmoCostState();
extern void Weaponai_TryEnterChargedAlternateMode();
extern void Weaponai_UpdateAlternateFire();
extern void Weaponai_UpdateAnimatedFiringMode();
extern void Weaponai_UpdateChargeAndRepeatCue();
extern void Weaponai_UpdateForceMarkerTrigger();
extern void Weaponai_UpdateHeldFire();
extern void Weaponai_UpdateSpinAndAlternateFire();
extern void Weaponai_UpdateSpinAndRepeatCue();

#include "COMMON/SESSION_CALLBACKS.H"
struct SessionCallbacks g_sessionCallbacks[] = {
    {Session_InitializeFrontendScreenState, Session_UpdateBootPakProbe, Session_DrawRoundTimeoutSession},
    {Session_ResetSceneForIntro, Session_AdvanceIntroForMemorySize, Session_DrawIntroBackdrop},
    {Session_InitializeMode2, Session_AdvanceToModeFive, Session_DrawCenteredIntroText},
    {Session_ClearSessionPlayerPools, Session_AdvanceToModeFour, Session_SetupLoadingBackdropRev1},
    {Session_ResetMode4Effects, Session_AdvanceToModeEight, Session_DrawMode4Backdrop},
    {Session_ResetMode5Items, Session_HandleMode5Input, Session_DrawMode5Session},
    {Session_InitializeMode6, Session_UpdateMode6, Session_DrawMode6},
    {Session_SetMode7AudioState, Session_HandleMode7Transition, Session_DrawFullscreenBackdrop},
    {Session_InitializeMode8Scene, Session_UpdateMode8, Session_DrawMode8Session},
    {Session_ResetMode9Items, Session_HandleMode9Input, Session_DrawMode9Session},
    {Session_ResetMode10Items, Session_HandleMode10Input, Session_DrawMode10Session},
    {Session_ResetMode11Items, Session_HandleMode11Input, Session_DrawMode11Session},
    {Session_ResetMode12Items, Session_HandleMode12Input, Session_DrawMode12Session},
    {Session_StartRound, Session_UpdateActiveSession, Session_DrawSessionWithRoundTimeout},
    {Session_ResumeSelectedSession, Session_UpdateActiveSession, Session_DrawSessionWithRoundTimeout},
    {Session_InitializeMode15Revision1, Session_UpdateMode15Revision1, Session_DrawMode15Revision1},
    {Session_InitializeMode16Credits, Session_HandleMode16CreditsInput, Session_DrawMode16Credits},
    {Session_InitializeMode17Credits, Session_HandleMode17CreditsInput, Session_DrawMode17Credits},
    {Session_InitializeMode18, Session_UpdateMode18, Session_DrawMode18},
    {Session_InitializeMode19, Session_UpdateMode19, Session_DrawMode19},
    {Session_InitializeTransitionMode, Session_EnterPendingSessionMode, Session_DrawTransitionMode},
};

struct Operation { void *first, *second; };
struct Operation g_actorDefinitionTable = {Weapon_InitializeFireStateCallbacks, NULL};
static struct Operation actorOperations[] = {
    {NULL, NULL},
    {NULL, NULL},
    {Triggered_InitializeMotionState, Triggered_ResetMotionState},
    {SpawnAI_InitializeActorDispatch, SpawnAI_InitializeActionDelay},
    {Turret_Construct, Turret_Setup},
    {NULL, NULL},
    {Action_SetEnterHandler, Action_ToggleActorState},
    {DamageAI_InitializeDispatch, DamageAI_RequestCurrentActorState},
    {NULL, NULL},
    {MovingAI_InitializeMotionDispatch, MovingAI_InitializeDeviceHealth},
    {Actionai_InitBreakableMotion, Action_ActivateBreakableState},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
};

void * g_actorTypeOperations[] = {
    NULL, NULL, &actorOperations[2], &actorOperations[3],
    &actorOperations[4], NULL, &actorOperations[6], &actorOperations[7],
    NULL, &actorOperations[9], &actorOperations[10], NULL,
    NULL, NULL, NULL,
};

struct Operation g_cameraGameplayModeCallbacks[] = {
    {NULL, Gsky_FloorSurfaceNoOp},
};

struct Operation g_cameraModeCallbacks[] = {{Gsky_FloorSurfaceNoOp, NULL}};
static struct Operation emptyTrigger;
static struct Operation triggers2[] = {
    {NULL, NULL}, {PlayerMatrix_RequestOpen, NULL},
    {PlayerMatrix_RequestClose, NULL}, {PlayerMatrix_DeactivateMotion, PlayerMatrix_DisableEventActor},
    {PlayerMatrix_ActivateMotion, PlayerMatrix_EnableEventActor}, {PlayerMatrix_EnableCollisionFlags, NULL},
    {PlayerMatrix_MarkOpenAndResetTimer, NULL}, {PlayerMatrix_MarkCloseRequested, NULL},
    {PlayerMatrix_ClearCollisionBit, NULL}, {Link_CaptureActorTransform, NULL},
    {Link_DeactivateActorState, NULL},
};

static struct Operation triggers3[] = {
    {NULL, NULL}, {MovingAI_SetActorStateActive, MovingAI_EnableTriggerActor},
    {MovingAI_ClearActorStateActive, MovingAI_DisableTriggerActor},
};

static struct Operation triggers4[] = {
    {NULL, NULL}, {Turret_LinkEffect_Activate, NULL},
    {Turret_LinkEffect_MakeVisible, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {Action_ClearBreakableState, NULL},
};

static struct Operation triggers6[] = {
    {NULL, NULL}, {Action_RequestInactiveState, Action_EnableTriggerActor},
    {Action_RequestActiveState, Action_DisableTriggerActor}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
};

static struct Operation triggers7[] = {
    {NULL, NULL}, {Device_RequestAndSetActiveState, Device_EnableTriggerActor},
    {Link_ClearActorStateBit, NULL}, {Link_SetActorStateBit, NULL},
    {Link_ClearActorFlagMask, NULL}, {Link_SetActorFlagMask, NULL},
    {Link_CaptureActorTransform, NULL}, {Link_DeactivateActorState, NULL},
};

static struct Operation triggers9[] = {
    {NULL, NULL}, {Triggered_StartTriggerAnimation, NULL},
    {Triggered_ClearCollisionAndActivate, Triggered_EnableTriggeredActorState}, {Triggered_DeactivateForSequence, Triggered_DisableTriggeredActorState},
    {Link_RequestOwnerTrack, Link_RequestGlobalTrack}, {Link_PlayTriggerSoundCallback, Link_PlayTriggerSound},
    {Link_DispatchTriggerAudio, Link_SelectTriggerMusic}, {Link_SetTriggerTrackCallback, Link_SetTriggerTrack},
    {Triggered_SetPairedDefinitionBytes, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, PlayerMatrix_ClearUnsupportedOpenFlag},
};

static struct Operation triggers10[] = {
    {NULL, NULL}, {Action_RequestStateOn, Actionai_EnableTrigger},
    {Action_RequestStateOff, Actionai_DisableTrigger}, {Link_RequestOwnerTrack, Link_RequestGlobalTrack},
    {Link_ClearActorFlagMask, NULL}, {Link_PlayTriggerSoundCallback, Link_PlayTriggerSound},
    {Link_DispatchTriggerAudio, Link_SelectTriggerMusic}, {Link_SetTriggerTrackCallback, Link_SetTriggerTrack},
    {Link_ClearActorStateBit, NULL}, {Link_SetActorStateBit, NULL},
    {Link_SetActorFlagMask, NULL},
};

void * g_actorTriggerDispatchTables[] = {
    &emptyTrigger, &emptyTrigger, triggers2, triggers3,
    triggers4, &emptyTrigger, triggers6, triggers7,
    &emptyTrigger, triggers9, triggers10, &emptyTrigger,
    &emptyTrigger, &emptyTrigger, &emptyTrigger,
};

#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/COLLISION_PROFILES.H"
extern struct CCollisionInfo2_t g_globalGameplayFlags, g_defaultActorCollisionInfo;
struct ActionState g_playerActionStateHandlers[] = {
    {Player_ZeroBodyVelocity, Player_UpdateFlyMode, &g_collisionProfiles[COLLISION_PROFILE_FLY], {0, 1, 131072}},
    {NULL, Player_UpdateFlyMode, &g_collisionProfiles[COLLISION_PROFILE_FLY], {0, 1, 131072}},
    {Player_StartMovingOnStickInput, Player_UpdateStandingState, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 1, 131072}},
    {Player_EmptyHandlerAfterStartMovingOnStickInput_de, Playerai_UpdateWalkingMovement, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2010, 196608}},
    {Player_EmptyHandlerBeforeUpdateGroundMoveState_de, Player_UpdateGroundMoveState, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2660, 196608}},
    {Player_BeginJump, Player_UpdateJumpAscent, &g_collisionProfiles[COLLISION_PROFILE_JUMP], {2048, 2030, 131072}},
    {NULL, Player_UpdateJumpAirMotion, &g_collisionProfiles[COLLISION_PROFILE_JUMP], {2048, 2030, 131072}},
    {Player_BeginLateralLeap, Player_UpdateLateralLeap, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2030, 131072}},
    {NULL, Player_UpdateLeapMotion, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2030, 131072}},
    {Player_ClearGlobalFlagBit, Player_UpdateWadingState, &g_globalGameplayFlags, {128, 2210, 131072}},
    {Player_ClearGlobalFlagBit, Player_UpdateWadingState, &g_globalGameplayFlags, {128, 2210, 196608}},
    {Player_AbsorbImpact, Player_UpdateFloatingState, &g_collisionProfiles[COLLISION_PROFILE_FLOATING], {64, 2210, 131072}},
    {Player_AbsorbImpact, Player_UpdateFloatingState, &g_collisionProfiles[COLLISION_PROFILE_FLOATING], {64, 2210, 196608}},
    {Player_DampMotion, Player_UpdateFloatPose, &g_collisionProfiles[COLLISION_PROFILE_FLOAT_POSE], {0, 2010, 131072}},
    {Player_DampMotion, Player_UpdateFloatPose, &g_collisionProfiles[COLLISION_PROFILE_FLOAT_POSE], {0, 2010, 131072}},
    {Player_ResetMovementInput, Player_UpdateSwimmingState, &g_collisionProfiles[COLLISION_PROFILE_SWIM], {256, 2620, 131072}},
    {Player_ResetObjectVelocity, Player_EmptyHandlerAfterResetObjectVelocity_de, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {524288, 1, 131072}},
    {Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de, Player_AimPreviousPositionAtReset, &g_collisionProfiles[COLLISION_PROFILE_FLY], {1048576, 1, 131072}},
    {Playerai_ResetPlayerAfterDeath, Player_EmptyHandlerAfterAimPreviousPositionAtReset_de, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 0, 65536}},
    {Player_ResetStunAndReleaseHandles, NULL, &g_defaultActorCollisionInfo, {0, 0, 65536}},
    {Player_ResetStunFlags, Player_EmptyHandlerAfterResetStunFlags_de, &g_defaultActorCollisionInfo, {0, 0, 65536}},
    {Playerai_BeginRoundEndWait, Playerai_UpdateRoundEndWait, &g_defaultActorCollisionInfo, {0, 0, 65536}},
    {Playerai_StartSequenceTen, Playerai_UpdateSequence50Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7000, 65536}},
    {Playerai_StartSequence30, Playerai_UpdateSequence40Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7100, 65536}},
    {Playerai_StartSequence70, Playerai_UpdateSequence60Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7101, 65536}},
    {Playerai_StartSequence11, Playerai_UpdateSequence12Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7200, 65536}},
    {Playerai_StartPlayerSequence60, Playerai_UpdateSequence60RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7201, 65536}},
    {Playerai_StartSequence40, Playerai_UpdateSequence11Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7400, 65536}},
    {Playerai_StartSequence12, Playerai_UpdateSequence13Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7005, 65536}},
    {Playerai_StartSequence13, Playerai_UpdateSequence14Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7500, 65536}},
    {Playerai_StartSequence14, Playerai_UpdateSequence15Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7505, 65536}},
    {Playerai_StartSequence50, Playerai_UpdateSequence30Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE_WITHOUT_GRAVITY], {0, 7020, 65536}},
    {Playerai_StartSequence20, Playerai_UpdateSequence70Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE_WITHOUT_GRAVITY], {0, 7010, 65536}},
    {Playerai_StartSequence15, Playerai_UpdateSequence20Wait, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7004, 65536}},
    {Playerai_RequestTrackFifty, NULL, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 0, 65536}},
    {Playerai_InitializeActorModelEffect, Playerai_UpdateTravelSequence, &g_collisionProfiles[COLLISION_PROFILE_FLOAT_POSE], {0, 2030, 65536}},
    {Playerai_ClearPlayerWeaponLock, Playerai_EnterMovingSequenceState, &g_collisionProfiles[COLLISION_PROFILE_WEAPON_LOCKED], {32768, 2010, 131072}},
    {Playerai_ResetPlayerWeaponLock, Playerai_EnterStoppedSequenceState, &g_collisionProfiles[COLLISION_PROFILE_WEAPON_LOCKED], {32768, 2010, 196608}},
    {Playerai_OffsetActorForState15, Playerai_UpdateHazardDamage, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 9200, 131072}},
    {Playerai_NoopRoundEndWaitFirst_de, Playerai_UpdateTargetFacing, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 1, 131072}},
    {Playerai_NoopRoundEndWaitSecond_de, Playerai_UpdateRoundEndViewAngles, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 1, 131072}},
    {Playerai_StartPlayerSequence71, Playerai_UpdateSequence71RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7043, 65536}},
    {Playerai_StartPlayerSequence72, Playerai_UpdateSequence72RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7044, 65536}},
    {Playerai_StartPlayerSequence73, Playerai_UpdateSequence73RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7045, 65536}},
    {Playerai_StartPlayerSequence74, Playerai_UpdateSequence74RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7046, 65536}},
    {Playerai_NoopShortSequenceWaitFirst_de, Playerai_NoopShortSequenceWaitSecond_de, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 23300, 131072}},
    {Playerai_SetRunEndFlag, Playerai_UpdateRunEndTransition, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 23301, 131072}},
};

static void * credits[] = {
    "                           RAGE WARS TEAM", "", "PROJECT MANAGER",
    "MARK PACINI", "", "LEAD PROGRAMMER",
    "FRANCISCO JAVIER LAFUENTE", "", "",
    "LEAD ARTIST", "MICHAEL DAUBERT", "",
    "", "JASON BEHR - DESIGN", "BRUCE COONER - PROGRAMMING",
    "JIM COWLISHAW - PROGRAMMING", "MICHAEL FONG - DIGITAL PRODUCTIONS", "NEILL GLANCY - DESIGN",
    "MICHAEL HUEY - DESIGN", "MATT KYLE - PROGRAMMING", "TREVOR LEMOINE - DIGITAL PRODUCTIONS",
    "MARC MACKIN - DIGITAL PRODUCTIONS", "BRAD MARQUES - DIGITAL PRODUCTIONS", "PAUL MASTERS - PROGRAMMING",
    "ROBBIE MILLER - DIGITAL PRODUCTIONS", "JEFF SHELTON - DESIGN", "ROBERT WILSHER - DIGITAL PRODUCTIONS",
    "ROB WHITAKER - DIGITAL PRODUCTIONS", "", "",
    "                         ADDITIONAL ART", "", "SCOTT BROCKER",
    "PETER FRANCO", "ALEX OMLANSKY", "RYAN TRACY",
    "DIGITAL IMAGING GROUP", "", "",
    "                   ADDITIONAL PROGRAMMING", "", "STEVE BROUMLEY",
    "STEVAN HIRD", "ANDY ONEIL", "DAVID SMITH",
    "BRIAN WATSON", "", "",
    "                       ADDITIONAL DESIGN", "", "DAVID DIENSTBIER",
    "BEY BICKERTON", "", "",
    "                           SOUND DESIGN", "", "DARREN MITCHELL",
    "MARC SCHAEFGEN", "JOHN HENKE", "",
    "", "                           AUSTIN QA", "",
    "QA MANAGER", "TODD DOWD", "",
    "PROJECT LEAD", "RUSS BREWER", "",
    "", "                                   TESTERS", "",
    "JERREMY ARNSTON", "CHRIS KENDALL", "MARK RICHARDS",
    "BRANDON ROWLETT", "JIM STRONG", "SHANE TATE",
    "JUSTIN WITHERS", "", "",
    "                       CHARACTER VOICES", "", "TRAVIS DAVIS - TUROK",
    "BERNADETTE NASON - ADON", "TODD LOWE - PURLIN", "JESSICA ROBERTSON - SYRA",
    "DAVID KRAUSE - FIREBORN / DINOSOIDS", "DAVID DIENSTBIER - CAMPAIGNER", "JOSE BROWN - OBLIVION / GUARDIAN",
    "DOUG FORREST - BASTILLE", "TITOS MENCHACA - TAL SET", "MARC SCHAEFGEN - LORD OF THE DEAD",
    "", "", "        ACCLAIM STUDIOS AUSTIN DIRECTORS",
    "", "GM OF ACCLAIM STUDIOS AUSTIN", "RUSSELL BYRD",
    "", "TECHNICAL DIRECTOR", "STEVEN BROUMLEY",
    "", "DIRECTOR OF PRODUCT DEVELOPMENT", "MALCOLM CRUMMACK",
    "", "CREATIVE DIRECTOR", "DAVID DIENSTBIER",
    "", "AUDIO MANAGER", "DARREN MITCHELL",
    "", "DIRECTOR OF DIGITAL PRODUCTIONS", "ALAN JOHNSON",
    "", "", "                       GLOBAL DIRECTORS",
    "", "VP OF PRODUCT DEVELOPMENT AND DESIGN", "NIGEL COOK",
    "", "VP OF DIGITAL PRODUCTIONS", "CYRUS LUM",
    "", "VP OF TECHNOLOGY", "CRAIG GALLEY",
    "", "EXECUTIVE VP OF ACCLAIM STUDIOS", "DARREN STUBBINGTON",
    "", "", "                           PUBLISHER CREDITS",
    "", "                ACCLAIM ENTERTAINMENT INC.", "                  NY PRODUCT DEVELOPMENT",
    "", "", "PRODUCER",
    "JAMES DALY", "", "",
    "PROJECT TRACKING", "KATHLEEN BYRNE", "NICOLE RUISI",
    "", "", "MANUAL SUPPORT MANAGER",
    "BILL DICKSON", "", "",
    "QA MANAGER", "CAROL CARACCIOLO", "",
    "", "QA SUPERVISOR", "DALE TAYLOR",
    "JEFF ROSA", "", "",
    "SENIOR LEAD ANALYST", "BRIAN REGAN", "MIKE PATTERSON",
    "", "", "LEAD ANALYSTS",
    "MARK GARONE", "MATT CANONICO", "",
    "", "PROJECT LEADS", "CHRIS RAPPO",
    "JON NICOLAI", "", "",
    "                                   TESTERS", "PAUL DICARLO", "JOSHUA ROGERS",
    "DAN BADILLA", "BRHETT HOHWALD", "LUC ANGRAND II",
    "SCOTT SNOPOWSKI", "MAURICE PHILIPS", "JOE CARBONE",
    "PAUL JOHNSON", "DJ PELUSO", "JAY CAPOZELLO",
    "MARK BERKOWITZ", "LLOYD THOMPSON", "MAX IMAS",
    "", "TURNOVER COORDINATOR", "CHRIS MAHER",
    "", "TURNOVER TECHNICIAN", "ANTHONY GENTILE",
    "", "TECHNICIANS", "CHRIS ZINO",
    "MIKE STERZEL", "CHRIS FRISONE", "ULISES BATALLA",
    "", "MARKETING PRODUCT MANAGER", "DON JACKSON",
    "", "MARKETING GAME ANALYST", "JP CARNOVALE",
    "JACK SCALICI", "", "PR MANAGER",
    "MICHELLE SEEBACH", "", "SR. MANAGER ACCLAIM ONLINE",
    "BEN FISCHBACH", "", "INTERNET ARCHITECT",
    "BOBBY SAHA", "", "ONLINE EDITOR",
    "ED FORTUNE", "", "",
    "                      SPECIAL THANKS", "", "WE WOULD LIKE TO EXTEND A SPECIAL",
    "THANK YOU TO ALL OF THE", "FRIENDS AND FAMILY OF THE", "RAGE WARS TEAM FOR THEIR",
    "SUPPORT AND UNDERSTANDING", "OF WHY WE WERE NEVER HOME.", "",
    "           ADDITIONAL SPECIAL THANKS TO", "JENNY COWLISHAW", "DAMARIS (COCO AND SNIKERS TOO!)",
    "MARLENE AND RAYMOND PACINI - THANKS", "FOR LETTING ME DO WHAT I LOVE!", "DR. DON T. HUEY, JR., D.C. - MY BIG",
    "BROTHER. BE FREE. I MISS YOU.", "DAVID AND MATT AT SATELLITE STUDIO", "JEFF EVERETT FOR LETTING US BORROW",
    "HALF OF HIS TEAM", "SHEA MACKIN, CADE, KYLAN, AND FAMILY", "MIKE MARQUES",
    "DAN HILL AND FAMILY", "GREY THANKS KAS, TS BEHR, AND BEN", "LORRAINE, BRITTANY AND KATIE",
    "ANGELA FOR WAITING UP FOR ME AT NIGHT", "RAMI FOR TEACHING ME ABOUT MONKEYS", "ANNA LANGSTON, SIMON SKEDD,",
    "JIM DELBRIDGE, HAILEY, SEBASTIAN", "AND LILLY", "PAM, TRUMAN AND TUCKER FOR",
    "THEIR PATIENCE", "", "",
    "", "", "",
    "", "", "",
    "", "VISIT OUR WEBSITE AT WWW.ACCLAIM.NET", NULL,
};

void *g_creditsLocalizedLines[] = {credits};
static void * characterNames[] = {
    "TUROK", "MANTID DRONE", "CAMPAIGNER", "FIREBORN",
    "MANTID SOLDIER", "ADON", "LORD OF THE DEAD", "ELITE GUARD",
    "GUARDIAN", "JUGGERNAUT", "OBLIVION SPAWN", "BASTILLE",
    "SYRA", "SYMBIONT", "TAL SET", "RAPTOR",
    "MANTID MITES",
};

struct ResultsHeadingCharacter g_resultCharacterHeadings[] = {
    {&characterNames[0], {0, 0, 0, 134, 0, 0, 0, 1, 0, 0, 0, 22, 61, 225, 71, 174, 61, 225, 71, 174, 61, 225, 71, 174, 61, 225, 71, 174, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 82, 0, 0, 66, 36, 0, 0, 194, 20, 0, 0, 194, 200, 0, 0, 194, 24, 0, 0, 194, 20, 0, 0, 194, 200, 0, 0, 66, 8, 0, 0, 194, 148, 0, 0, 194, 160, 0, 0, 193, 240, 0, 0, 194, 148, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[1], {0, 0, 0, 145, 0, 0, 0, 2, 0, 0, 0, 29, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 67, 32, 0, 0, 67, 67, 0, 0, 67, 32, 0, 0, 67, 67, 0, 0, 66, 32, 0, 0, 194, 84, 0, 0, 194, 200, 0, 0, 194, 32, 0, 0, 194, 84, 0, 0, 194, 200, 0, 0, 66, 0, 0, 0, 194, 182, 0, 0, 194, 160, 0, 0, 194, 12, 0, 0, 194, 182, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[2], {0, 0, 0, 132, 0, 0, 0, 3, 0, 0, 0, 26, 61, 133, 30, 184, 61, 133, 30, 184, 61, 133, 30, 184, 61, 133, 30, 184, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 28, 0, 0, 194, 12, 0, 0, 194, 200, 0, 0, 194, 28, 0, 0, 194, 12, 0, 0, 194, 200, 0, 0, 66, 0, 0, 0, 194, 144, 0, 0, 194, 160, 0, 0, 194, 0, 0, 0, 194, 144, 0, 0, 194, 160, 0, 0, 0, 0, 0, 20, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0, 0}},
    {&characterNames[3], {0, 0, 0, 135, 0, 0, 0, 4, 0, 0, 0, 20, 61, 97, 71, 174, 61, 97, 71, 174, 61, 97, 71, 174, 61, 97, 71, 174, 67, 27, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 32, 0, 0, 194, 12, 0, 0, 194, 200, 0, 0, 194, 32, 0, 0, 194, 12, 0, 0, 194, 200, 0, 0, 65, 240, 0, 0, 194, 144, 0, 0, 194, 160, 0, 0, 194, 4, 0, 0, 194, 144, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[4], {0, 0, 0, 140, 0, 0, 0, 5, 0, 0, 0, 32, 62, 46, 20, 123, 62, 46, 20, 123, 62, 46, 20, 123, 62, 46, 20, 123, 67, 52, 0, 0, 67, 92, 0, 0, 67, 52, 0, 0, 67, 92, 0, 0, 66, 36, 0, 0, 194, 158, 0, 0, 194, 200, 0, 0, 194, 28, 0, 0, 194, 158, 0, 0, 194, 200, 0, 0, 66, 32, 0, 0, 194, 230, 0, 0, 194, 140, 0, 0, 193, 136, 0, 0, 194, 230, 0, 0, 194, 140, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[5], {0, 0, 0, 142, 0, 0, 0, 6, 0, 0, 0, 23, 61, 163, 215, 10, 61, 163, 215, 10, 61, 163, 215, 10, 61, 163, 215, 10, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 40, 0, 0, 194, 52, 0, 0, 194, 200, 0, 0, 194, 24, 0, 0, 194, 52, 0, 0, 194, 200, 0, 0, 66, 24, 0, 0, 194, 162, 0, 0, 194, 176, 0, 0, 194, 4, 0, 0, 194, 162, 0, 0, 194, 176, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[6], {0, 0, 0, 141, 0, 0, 0, 7, 0, 0, 0, 27, 61, 133, 30, 184, 61, 133, 30, 184, 61, 133, 30, 184, 61, 133, 30, 184, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 32, 0, 0, 194, 16, 0, 0, 194, 200, 0, 0, 194, 32, 0, 0, 194, 16, 0, 0, 194, 200, 0, 0, 66, 4, 0, 0, 194, 142, 0, 0, 194, 160, 0, 0, 194, 4, 0, 0, 194, 142, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[7], {0, 0, 0, 137, 0, 0, 0, 8, 0, 0, 0, 25, 62, 5, 30, 184, 62, 5, 30, 184, 62, 5, 30, 184, 62, 5, 30, 184, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 28, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 194, 36, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 66, 0, 0, 0, 194, 190, 0, 0, 194, 160, 0, 0, 194, 8, 0, 0, 194, 190, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[8], {0, 0, 0, 130, 0, 0, 0, 9, 0, 0, 0, 24, 61, 117, 194, 143, 61, 117, 194, 143, 61, 117, 194, 143, 61, 117, 194, 143, 67, 32, 0, 0, 67, 77, 0, 0, 67, 32, 0, 0, 67, 77, 0, 0, 66, 28, 0, 0, 193, 160, 0, 0, 194, 200, 0, 0, 194, 36, 0, 0, 193, 160, 0, 0, 194, 200, 0, 0, 65, 248, 0, 0, 194, 92, 0, 0, 194, 160, 0, 0, 194, 4, 0, 0, 194, 92, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[9], {0, 0, 0, 144, 0, 0, 0, 10, 0, 0, 0, 28, 62, 5, 30, 184, 62, 5, 30, 184, 62, 5, 30, 184, 62, 5, 30, 184, 67, 72, 0, 0, 67, 117, 0, 0, 67, 72, 0, 0, 67, 117, 0, 0, 66, 32, 0, 0, 194, 112, 0, 0, 194, 200, 0, 0, 194, 32, 0, 0, 194, 112, 0, 0, 194, 200, 0, 0, 66, 44, 0, 0, 194, 190, 0, 0, 194, 160, 0, 0, 193, 168, 0, 0, 194, 190, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 246, 255, 255, 255, 246}},
    {&characterNames[10], {0, 0, 0, 136, 0, 0, 0, 11, 0, 0, 0, 33, 62, 87, 10, 61, 62, 87, 10, 61, 62, 87, 10, 61, 62, 87, 10, 61, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 40, 0, 0, 194, 120, 0, 0, 194, 200, 0, 0, 194, 36, 0, 0, 194, 120, 0, 0, 194, 200, 0, 0, 66, 16, 0, 0, 194, 206, 0, 0, 194, 160, 0, 0, 194, 16, 0, 0, 194, 206, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[11], {0, 0, 0, 138, 0, 0, 0, 12, 0, 0, 0, 34, 62, 66, 143, 92, 62, 66, 143, 92, 62, 66, 143, 92, 62, 66, 143, 92, 67, 92, 0, 0, 67, 130, 0, 0, 67, 92, 0, 0, 67, 130, 0, 0, 66, 52, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 194, 8, 0, 0, 194, 112, 0, 0, 194, 200, 0, 0, 66, 84, 0, 0, 194, 194, 0, 0, 194, 160, 0, 0, 193, 80, 0, 0, 194, 194, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 246, 255, 255, 255, 246}},
    {&characterNames[12], {0, 0, 0, 143, 0, 0, 0, 13, 0, 0, 0, 31, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 67, 92, 0, 0, 67, 135, 0, 0, 67, 92, 0, 0, 67, 137, 128, 0, 66, 64, 0, 0, 194, 92, 0, 0, 194, 200, 0, 0, 194, 4, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 66, 88, 0, 0, 194, 184, 0, 0, 194, 160, 0, 0, 193, 48, 0, 0, 194, 182, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 246, 255, 255, 255, 246}},
    {&characterNames[13], {0, 0, 0, 128, 0, 0, 0, 14, 0, 0, 0, 21, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 62, 15, 92, 41, 67, 32, 0, 0, 67, 72, 0, 0, 67, 32, 0, 0, 67, 72, 0, 0, 66, 32, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 194, 36, 0, 0, 194, 104, 0, 0, 194, 200, 0, 0, 66, 0, 0, 0, 194, 192, 0, 0, 194, 160, 0, 0, 194, 4, 0, 0, 194, 192, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[14], {0, 0, 0, 139, 0, 0, 0, 17, 0, 0, 0, 30, 61, 174, 20, 123, 61, 174, 20, 123, 61, 174, 20, 123, 61, 174, 20, 123, 67, 15, 0, 0, 67, 87, 0, 0, 67, 15, 0, 0, 67, 87, 0, 0, 66, 52, 0, 0, 194, 16, 0, 0, 194, 200, 0, 0, 194, 96, 0, 0, 194, 8, 0, 0, 194, 200, 0, 0, 66, 20, 0, 0, 194, 142, 0, 0, 194, 180, 0, 0, 194, 64, 0, 0, 194, 142, 0, 0, 194, 180, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[15], {0, 0, 0, 133, 0, 0, 0, 18, 0, 0, 0, 36, 61, 184, 81, 236, 61, 184, 81, 236, 61, 184, 81, 236, 61, 184, 81, 236, 67, 42, 0, 0, 67, 82, 0, 0, 67, 42, 0, 0, 67, 82, 0, 0, 66, 32, 0, 0, 64, 0, 0, 0, 194, 200, 0, 0, 194, 32, 0, 0, 64, 0, 0, 0, 194, 200, 0, 0, 66, 0, 0, 0, 194, 4, 0, 0, 194, 160, 0, 0, 193, 248, 0, 0, 194, 4, 0, 0, 194, 160, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 241, 255, 255, 255, 241}},
    {&characterNames[16], {0, 0, 0, 18, 0, 0, 0, 15, 0, 0, 0, 52, 0, 0, 0, 94, 0, 0, 0, 232, 0, 0, 0, 15, 0, 0, 1, 11, 0, 0, 0, 94, 0, 0, 0, 18, 0, 0, 0, 128, 0, 0, 0, 52, 0, 0, 0, 206, 0, 0, 0, 232, 0, 0, 0, 128, 0, 0, 1, 11, 0, 0, 0, 206, 0, 0, 0, 107, 0, 0, 0, 108, 0, 0, 0, 109, 0, 0, 0, 110, 0, 0, 0, 102, 0, 0, 0, 112, 0, 0, 0, 113, 0, 0, 0, 114, 0, 0, 0, 115, 0, 0, 0, 116, 0, 0, 0, 117}},
};

struct ArenaCatalogueEntry { int key, other, reserved, value; };
struct ArenaCatalogueEntry g_scenarioCatalogueWidgetPairs[] = {
    {813, 815, 2, 0}, {786, 816, 2, 1},
    {785, 860, 2, 2}, {787, 835, 2, 3},
    {799, 801, 2, 4}, {804, 788, 2, 5},
    {844, 841, 1, 6}, {853, 858, 0, 7},
    {824, 827, 3, 8}, {800, 817, 2, 9},
    {831, 829, 3, 10}, {803, 859, 2, 11},
    {793, 798, 2, 12}, {820, 834, 3, 13},
    {802, 805, 2, 14}, {843, 846, 1, 15},
    {852, 855, 0, 16}, {794, 796, 2, 17},
    {809, 806, 2, 18}, {808, 811, 2, 19},
    {830, 832, 3, 20}, {836, 839, 1, 21},
    {795, 797, 2, 22}, {851, 854, 0, 23},
    {807, 810, 2, 24}, {819, 822, 3, 25},
    {837, 840, 1, 26}, {814, 812, 2, 27},
    {818, 821, 3, 28}, {842, 845, 1, 29},
    {848, 833, 3, 30}, {847, 849, 3, 31},
    {826, 823, 3, 32}, {857, 856, 0, 33},
    {838, 850, 1, 34}, {825, 828, 3, 35},
    {790, -1, 2, 0}, {792, -1, 3, 0},
    {791, -1, 1, 0}, {789, -1, 0, 0},
};

static const char *screenMessageTextSlot = "none";
GameplaySoundEntry g_gameplaySoundTable[GAMEPLAY_SOUND_TABLE_COUNT] = {
    {(void *)&screenMessageTextSlot, 0},
    {NULL, 0},
};
struct EffectOffset { int offset; int reserved; };
struct EffectOffset g_animationEventEffectDescriptors[] = {
    {0, 0}, {0, 0}, {4, 0}, {6, 0}, {6, 0}, {10, 0},
    {16, 0}, {16, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    {0, 0}, {0, 0}, {0, 0}, {6, 0}, {6, 0}, {7, 0},
    {7, 0}, {6, 0}, {6, 0}, {0, 0}, {0, 0}, {0, 0},
    {0, 0}, {7, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
    {0, 0}, {0, 0}, {0, 0}, {2, 0}, {0, 0}, {0, 0},
    {0, 0},
};

unsigned char g_playerModelLighting[24] = {56, 56, 56, 0, 56, 56, 56, 0, 255, 255, 255, 0, 255, 255, 255, 0, 214, 30, 220, 0, 0, 0, 0, 0};
struct AmmoClass { short kind, capacity, resource, cost; };
static struct AmmoClass ammo[] = {
    {1, 100, 1044, 10}, {1, 100, 1069, 20}, {1, 100, 1000, 10}, {1, 100, 1003, 25},
    {0, 200, 1009, 1}, {0, 200, 1073, 25}, {0, 200, 7, 1}, {0, 200, 1081, 12},
    {0, 200, 1075, 1}, {0, 200, 1079, 1}, {0, 200, 1017, 2}, {1, 100, 1013, 10},
    {1, 100, 1046, 5}, {1, 100, 1029, 3}, {1, 100, 1051, 50}, {1, 100, 1025, 10},
    {1, 100, 1027, 50}, {2, 75, 1015, 1}, {2, 75, 1061, 1}, {2, 75, 1004, 1},
    {2, 75, 1007, 1}, {1, 100, 1019, 10}, {1, 100, 1022, 100}, {1, 100, 1032, 10},
    {1, 100, 1074, 50}, {1, 100, 1023, 5}, {1, 100, 1049, 50}, {3, 20, 297, 1},
    {4, 20, 1034, 1}, {5, 1, 1036, 1}, {6, 20, 1038, 1}, {1, 100, 1200, 10},
    {1, 100, 1201, 25}, {0, 200, 1211, 1}, {0, 200, 1212, 25}, {0, 200, 7, 1},
    {0, 200, 1220, 12}, {0, 200, 1217, 1}, {0, 200, 1218, 1}, {0, 200, 1227, 2},
    {1, 100, 1221, 10}, {1, 100, 1046, 5}, {1, 100, 1242, 3}, {1, 100, 1245, 50},
    {1, 100, 1025, 10}, {1, 100, 1027, 50}, {2, 75, 1225, 1}, {2, 75, 1226, 1},
    {2, 75, 1204, 1}, {2, 75, 1007, 1}, {1, 100, 1229, 10}, {1, 100, 1232, 100},
    {1, 100, 1248, 10}, {1, 100, 1251, 50}, {1, 100, 1233, 5}, {1, 100, 1235, 50},
    {3, 20, 297, 1}, {4, 20, 1034, 1}, {5, 1, 1036, 1}, {6, 20, 1038, 1},
};

static uintptr_t weaponStates[] = {
    0x4ef2000a, 0x4efc000a, 0x4f06000a, 0x4f10000a, 0xffff0000,
    0x5046000a, 0x5047000a, 0x5048000a, 0x5049000a, 0xffff0000,
    0x501e000a, 0x5028000a, 0x5032000a, 0x503c000a, 0xffff0000,
    0, 0, 0, 0, 0,
    0xc0400000, 0, 0, 0, 0,
    0, 0, 0, 0, 0,
    (uintptr_t)Weaponai_InitializeSwitchForSingleRound, (uintptr_t)Weapon_ResetControllerAndSpin, 0, 0x4e20, 0x3f800000,
    0, 0, 0x1, (uintptr_t)Weapon_ReleaseHandlesAndExitState39, (uintptr_t)Weapon_UpdateIdleWeaponSelection,
    0, 0x4e2a, 0x3f800000, 0x2, 0,
    0x2, (uintptr_t)Weapon_ReleaseLinkedActorHandles, (uintptr_t)Weaponai_UpdateAlternateFire, 0, 0x4e84,
    0x3f800000, 0, 0, 0x3, 0,
    (uintptr_t)Weaponai_UpdateAlternateFire, 0, 0x4e8e, 0x3f800000, 0,
    0, 0x4, (uintptr_t)Weapon_InitializeChargeForWeaponEight, (uintptr_t)Weapon_UpdateTriggerReleaseState, 0,
    (uintptr_t)&weaponStates[0], 0x3f800000, 0x3, 0, 0x8,
    (uintptr_t)Weapon_InitializeChargeForWeaponFive, (uintptr_t)Weaponai_UpdateHeldFire, 0, (uintptr_t)&weaponStates[5], 0x3f800000,
    0x3, 0, 0x7, 0, (uintptr_t)Weapon_UpdateIdleWeaponSelection,
    0, 0x4f19, 0x3f800000, 0x3, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, 0, (uintptr_t)Weaponai_UpdateSpinAndAlternateFire, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_UpdateSpinAndAlternateFire, 0, 0x4e8e, 0x3f800000,
    0, 0, 0x5, (uintptr_t)Weapon_PlayStartupCue9E2, (uintptr_t)Weapon_AdvanceSpinAndTriggerMode,
    0, 0x4ee8, 0x3f800000, 0x3, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x4, 0, (uintptr_t)Weaponai_SelectReleasedFireState, 0,
    0x4ee8, 0x3f800000, 0x3, 0, 0x8,
    0, (uintptr_t)Weaponai_SelectReleasedFireState, 0, 0x4ee8, 0x3f800000,
    0x3, 0x20, 0x5, 0, (uintptr_t)Weapon_UpdateTriggerReleaseState,
    0, 0x4ef2, 0x3f800000, 0x3, 0x20,
    0x9, 0, (uintptr_t)Weapon_UpdateTriggerReleaseState, 0, 0x5046,
    0x3f800000, 0x3, 0x20, 0xffffffff, 0,
    0, 0, 0, 0, 0,
    0, 0x14, (uintptr_t)&weaponStates[21], 0, 0,
    0, 0, 0, 0, 0,
    0x2, (uintptr_t)Weapon_ReleaseLinkedActorHandles, (uintptr_t)Weapon_UpdateNormalFireAction, 0, 0x4e84,
    0x3f800000, 0, 0, 0x3, 0,
    (uintptr_t)Weapon_UpdateNormalFireAction, 0, 0x4e84, 0x3f800000, 0,
    0, 0x4, (uintptr_t)Weapon_InitializeChargeAndStartupCues, (uintptr_t)Weaponai_UpdateChargeAndRepeatCue, 0,
    0x4ee8, 0x3f800000, 0x3, 0, 0xffffffff,
    0, 0, 0, 0, 0,
    0, 0, 0x8, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, (uintptr_t)Weapon_ReleaseLinkedActorHandles, (uintptr_t)Weaponai_ToggleFiringModeWithAmmoCheck, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_ToggleFiringModeWithAmmoCheck, 0, 0x4e84, 0x3f800000,
    0, 0, 0x4, (uintptr_t)Weapon_EnterChargeStateWithCues, (uintptr_t)Weaponai_UpdateSpinAndRepeatCue,
    0, 0x4ee8, 0x3f800000, 0x3, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, 0, (uintptr_t)Weaponai_UpdateAnimatedFiringMode, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_UpdateAnimatedFiringMode, 0, 0x4e8e, 0x3f800000,
    0, 0, 0xffffffff, 0, 0,
    0, 0, 0, 0, 0,
    (uintptr_t)&weaponStates[21], 0, 0, 0, 0,
    0, 0, 0, 0x8, (uintptr_t)Weapon_SetDelayAndRequestStateEight,
    (uintptr_t)Weaponai_UpdateHeldFire, 0, (uintptr_t)&weaponStates[5], 0x3f800000, 0x3,
    0, 0xffffffff, 0, 0, 0,
    0, 0, 0, 0, (uintptr_t)&weaponStates[21],
    0, 0, 0, 0, 0,
    0, 0, 0x2, 0, (uintptr_t)Weaponai_TryEnterAmmoCostState,
    0, 0x4e84, 0x3f800000, 0, 0,
    0x3, 0, (uintptr_t)Weaponai_TryEnterAmmoCostState, 0, 0x4e84,
    0x3f800000, 0, 0, 0xb, (uintptr_t)Weapon_EmptyAlternateFireHook,
    (uintptr_t)Weapon_UpdateHeldAlternateFire, 0, 0x4ee8, 0x3f800000, 0,
    0, 0xffffffff, 0, 0, 0,
    0, 0, 0, 0, (uintptr_t)&weaponStates[21],
    0, 0, 0, 0, 0,
    0, 0, 0x2, 0, (uintptr_t)Weaponai_TryEnterAlternateStateEight,
    0, 0x4e84, 0x3f800000, 0, 0,
    0x3, 0, (uintptr_t)Weaponai_TryEnterAlternateStateEight, 0, 0x4e84,
    0x3f800000, 0, 0, 0xffffffff, 0,
    0, 0, 0, 0, 0,
    0, (uintptr_t)&weaponStates[21], 0, 0, 0,
    0, 0, 0, 0, 0x2,
    0, (uintptr_t)Weapon_UpdateSpecialFireAndAmmo, 0, 0x4e84, 0x3f800000,
    0, 0, 0x3, 0, (uintptr_t)Weapon_UpdateSpecialFireAndAmmo,
    0, 0x4e8e, 0x3f800000, 0, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, (uintptr_t)Weapon_ReleaseLinkedActorHandles, (uintptr_t)Weaponai_TryEnterAlternateAmmoMode, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_TryEnterAlternateAmmoMode, 0, 0x4e8e, 0x3f800000,
    0, 0, 0x5, 0, (uintptr_t)Weapon_RequestReleaseOnEnabledEvent,
    0, 0x4ee8, 0x3f800000, 0x3, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[423], 0,
    0, 0, 0, 0, 0,
    0, 0x5, (uintptr_t)Weapon_PlayStartupCue80C, (uintptr_t)Weapon_UpdateAlternateTriggerCompletion, 0,
    0x4ee8, 0x3f800000, 0x3, 0, 0xffffffff,
    0, 0, 0, 0, 0,
    0, 0, 0x41f00000, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, 0, (uintptr_t)Weaponai_TryEnterChargedAlternateMode, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_TryEnterChargedAlternateMode, 0, 0x4e8e, 0x3f800000,
    0, 0, 0x5, 0, (uintptr_t)Weapon_ApproachSpinPhaseAndRelease,
    0, 0x4e84, 0x3f800000, 0x3, 0,
    0xffffffff, 0, 0, 0, 0,
    0, 0, 0, (uintptr_t)&weaponStates[21], 0,
    0, 0, 0, 0, 0,
    0, 0x2, 0, (uintptr_t)Weaponai_UpdateForceMarkerTrigger, 0,
    0x4e84, 0x3f800000, 0, 0, 0x3,
    0, (uintptr_t)Weaponai_UpdateForceMarkerTrigger, 0, 0x4e8e, 0x3f800000,
    0, 0, 0xffffffff, 0, 0,
    0, 0, 0, 0, 0,
};

static void * weaponNames[] = {
    "WARHAMMER", "BOOMERANG", "TEK CROSSBOW", "MAG 60",
    "SHOTGUN", "ASSAUlT RIFLE", "MINIGUN", "PLASMA RIFLE",
    "FREEZE GUN", "FLARE GUN", "GRENADES", "SCORPION",
    "NAPALM GEL", "EMACIATOR", "INFLATOR", "CHEST BURSTER",
    "RAPTOR CLAW", "MITE BITE", "CEREBRAL BORE", "PFM MINE",
    "IRON CLAW", "SENTRY TURRET",
};

static WeaponRecord weapons[] = {
    {&weaponNames[0], {1219, 3000, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {NULL, NULL, NULL, NULL, NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[463], NULL, Weapon_EaseSpinForActionFive},
    {&weaponNames[1], {1220, 3001, 0, -1, -1, 760, 761, 0}, 3, 0.0f, 0.87266469f,
     {&ammo[0], &ammo[1], NULL, &ammo[0], &ammo[1], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[263], NULL, Weapon_EmptyChargeStateHook},
    {&weaponNames[2], {1221, 3002, 3203, -1, -1, 730, 730, 0}, 35, 0.0f, 0,
     {&ammo[2], &ammo[3], NULL, &ammo[31], &ammo[32], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[3], {1222, 3003, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 1.0471977f,
     {&ammo[4], &ammo[5], NULL, &ammo[33], &ammo[34], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[319], NULL, NULL},
    {&weaponNames[4], {1223, 3004, 0, -1, -1, 730, 730, 0}, 7, 0.0f, 0,
     {&ammo[6], &ammo[7], NULL, &ammo[35], &ammo[36], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[423], NULL, NULL},
    {&weaponNames[5], {1224, 3005, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[8], &ammo[9], NULL, &ammo[37], &ammo[38], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[6], {1225, 3006, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[10], NULL, NULL, &ammo[39], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[182], Weapon_ApplyScaledSideYaw, Weaponai_DecaySpinAndActivateEffect},
    {&weaponNames[7], {1226, 3007, 3203, -1, -1, 730, 730, 0}, 39, 0.0f, 0,
     {&ammo[11], &ammo[12], NULL, &ammo[40], &ammo[41], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[8], {1227, 3008, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[13], &ammo[14], NULL, &ammo[42], &ammo[43], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[9], {1228, 3009, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[15], &ammo[16], NULL, &ammo[44], &ammo[45], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[295], NULL, NULL},
    {&weaponNames[10], {1229, 3010, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {&ammo[17], &ammo[18], NULL, &ammo[46], &ammo[47], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[359], NULL, NULL},
    {&weaponNames[11], {1230, 3011, 0, -1, -1, 730, 730, 0}, 7, 0.0f, 0,
     {&ammo[19], NULL, NULL, &ammo[48], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[528], NULL, NULL},
    {&weaponNames[12], {1231, 3012, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {&ammo[20], NULL, NULL, &ammo[49], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[391], NULL, NULL},
    {&weaponNames[13], {1232, 3013, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[21], &ammo[22], NULL, &ammo[50], &ammo[51], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[223], Weapon_ApplySideDependentYaw, Weaponai_SettleSpinToThirdTurn},
    {&weaponNames[14], {1233, 3014, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[23], &ammo[24], NULL, &ammo[52], &ammo[53], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[93], NULL, Weapon_EaseSpinForActionFive},
    {&weaponNames[15], {1234, 3015, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[25], &ammo[26], NULL, &ammo[54], &ammo[55], NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[488], Weapon_TranslateEventSixByPitch, NULL},
    {&weaponNames[16], {1235, -1, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {NULL, NULL, NULL, NULL, NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[17], {1236, -1, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {NULL, NULL, NULL, NULL, NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[18], {1237, 3016, 0, -1, -1, 710, 711, 0}, 3, 4.0f, 0.785398245f,
     {&ammo[27], NULL, NULL, &ammo[56], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[19], {1238, 3017, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[57], NULL, NULL, &ammo[28], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[20], {1239, 3018, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[30], NULL, NULL, &ammo[59], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
    {&weaponNames[21], {1241, 3020, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {&ammo[29], NULL, NULL, &ammo[58], NULL, NULL}, {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, &weaponStates[21], NULL, NULL},
};

WeaponRecord *g_weaponInfoByType[] = {
    &weapons[0], &weapons[1], &weapons[2], &weapons[3],
    &weapons[4], &weapons[5], &weapons[6], &weapons[7],
    &weapons[8], &weapons[9], &weapons[10], &weapons[11],
    &weapons[12], &weapons[13], &weapons[14], &weapons[15],
    &weapons[16], &weapons[17], &weapons[18], &weapons[19],
    &weapons[20], &weapons[21],
};
