#include <stddef.h>
#include <stdint.h>
#include "COMMON/GAMEPLAY_SOUND_ENTRY.H"
#include "DATA/GAME_TEXT.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/ACTOR_STATE_TABLE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "PORT/PACK_ARMS.H"
#include "assets/pack_attack.h"

extern ActorStateCallback Action_ActivateBreakableState;
extern ActorStateCallback Action_SetEnterHandler;
extern ActorStateCallback Action_ToggleActorState;
extern ActorStateCallback Actionai_InitBreakableMotion;
extern ActorStateCallback DamageAI_InitializeDispatch;
extern ActorStateCallback DamageAI_RequestCurrentActorState;
extern ActorStateCallback MovingAI_InitializeDeviceHealth;
extern ActorStateCallback MovingAI_InitializeMotionDispatch;
extern ActorStateCallback SpawnAI_InitializeActionDelay;
extern ActorStateCallback SpawnAI_InitializeActorDispatch;
extern ActorStateCallback Triggered_InitializeMotionState;
extern ActorStateCallback Triggered_ResetMotionState;
extern ActorStateCallback Turret_Construct;
extern ActorStateCallback Turret_Setup;
extern ActorStateCallback Weapon_AdvanceSpinAndTriggerMode;
extern ActorStateCallback Weapon_ApproachSpinPhaseAndRelease;
extern ActorStateCallback Weapon_EaseSpinForActionFive;
extern ActorStateCallback Weapon_EnterChargeStateWithCues;
extern ActorStateCallback Weapon_InitializeChargeAndStartupCues;
extern ActorStateCallback Weapon_InitializeChargeForWeaponEight;
extern ActorStateCallback Weapon_InitializeChargeForWeaponFive;
extern ActorStateCallback Weapon_InitializeFireStateCallbacks;
extern ActorStateCallback Weapon_PlayStartupCue80C;
extern ActorStateCallback Weapon_PlayStartupCue9E2;
extern ActorStateCallback Weapon_ReleaseHandlesAndExitState39;
extern ActorStateCallback Weapon_ReleaseLinkedActorHandles;
extern ActorStateCallback Weapon_RequestReleaseOnEnabledEvent;
extern ActorStateCallback Weapon_ResetControllerAndSpin;
extern ActorStateCallback Weapon_SetDelayAndRequestStateEight;
extern ActorStateCallback Weapon_UpdateAlternateTriggerCompletion;
extern ActorStateCallback Weapon_UpdateHeldAlternateFire;
extern ActorStateCallback Weapon_UpdateIdleWeaponSelection;
extern ActorStateCallback Weapon_UpdateNormalFireAction;
extern ActorStateCallback Weapon_UpdateSpecialFireAndAmmo;
extern ActorStateCallback Weapon_UpdateTriggerReleaseState;
extern ActorStateCallback Weaponai_DecaySpinAndActivateEffect;
extern ActorStateCallback Weaponai_InitializeSwitchForSingleRound;
extern ActorStateCallback Weaponai_SelectReleasedFireState;
extern ActorStateCallback Weaponai_SettleSpinToThirdTurn;
extern ActorStateCallback Weaponai_ToggleFiringModeWithAmmoCheck;
extern ActorStateCallback Weaponai_TryEnterAlternateAmmoMode;
extern ActorStateCallback Weaponai_TryEnterAlternateStateEight;
extern ActorStateCallback Weaponai_TryEnterAmmoCostState;
extern ActorStateCallback Weaponai_TryEnterChargedAlternateMode;
extern ActorStateCallback Weaponai_UpdateAlternateFire;
extern ActorStateCallback Weaponai_UpdateAnimatedFiringMode;
extern ActorStateCallback Weaponai_UpdateChargeAndRepeatCue;
extern ActorStateCallback Weaponai_UpdateForceMarkerTrigger;
extern ActorStateCallback Weaponai_UpdateHeldFire;
extern ActorStateCallback Weaponai_UpdateSpinAndAlternateFire;
extern ActorStateCallback Weaponai_UpdateSpinAndRepeatCue;
extern ActorPoseCallback Weapon_ApplyScaledSideYaw;
extern ActorPoseCallback Weapon_ApplySideDependentYaw;
extern ActorPoseCallback Weapon_TranslateEventSixByPitch;
extern ActorTriggerCallback Action_RequestActiveState;
extern ActorTriggerCallback Action_RequestInactiveState;
extern ActorTriggerCallback Action_RequestStateOff;
extern ActorTriggerCallback Action_RequestStateOn;
extern ActorTriggerCallback Device_RequestAndSetActiveState;
extern ActorTriggerCallback Link_CaptureActorTransform;
extern ActorTriggerCallback Link_ClearActorFlagMask;
extern ActorTriggerCallback Link_ClearActorStateBit;
extern ActorTriggerCallback Link_DeactivateActorState;
extern ActorTriggerCallback Link_DispatchTriggerAudio;
extern ActorTriggerCallback Link_PlayTriggerSoundCallback;
extern ActorTriggerCallback Link_RequestOwnerTrack;
extern ActorTriggerCallback Link_SetActorFlagMask;
extern ActorTriggerCallback Link_SetActorStateBit;
extern ActorTriggerCallback Link_SetTriggerTrackCallback;
extern ActorTriggerCallback MovingAI_ClearActorStateActive;
extern ActorTriggerCallback MovingAI_SetActorStateActive;
extern ActorTriggerCallback PlayerMatrix_ActivateMotion;
extern ActorTriggerCallback PlayerMatrix_ClearCollisionBit;
extern ActorTriggerCallback PlayerMatrix_DeactivateMotion;
extern ActorTriggerCallback PlayerMatrix_EnableCollisionFlags;
extern ActorTriggerCallback PlayerMatrix_MarkCloseRequested;
extern ActorTriggerCallback PlayerMatrix_MarkOpenAndResetTimer;
extern ActorTriggerCallback PlayerMatrix_RequestClose;
extern ActorTriggerCallback PlayerMatrix_RequestOpen;
extern ActorTriggerCallback Triggered_ClearCollisionAndActivate;
extern ActorTriggerCallback Triggered_DeactivateForSequence;
extern ActorTriggerCallback Triggered_SetPairedDefinitionBytes;
extern ActorTriggerCallback Triggered_StartTriggerAnimation;
extern ActorTriggerCallback Turret_LinkEffect_Activate;
extern ActorTriggerCallback Turret_LinkEffect_MakeVisible;
extern LevelTriggerCallback Action_DisableTriggerActor;
extern LevelTriggerCallback Action_EnableTriggerActor;
extern LevelTriggerCallback Actionai_DisableTrigger;
extern LevelTriggerCallback Actionai_EnableTrigger;
extern LevelTriggerCallback Device_EnableTriggerActor;
extern LevelTriggerCallback Link_PlayTriggerSound;
extern LevelTriggerCallback Link_RequestGlobalTrack;
extern LevelTriggerCallback Link_SelectTriggerMusic;
extern LevelTriggerCallback Link_SetTriggerTrack;
extern LevelTriggerCallback MovingAI_DisableTriggerActor;
extern LevelTriggerCallback MovingAI_EnableTriggerActor;
extern LevelTriggerCallback PlayerMatrix_DisableEventActor;
extern LevelTriggerCallback PlayerMatrix_EnableEventActor;
extern LevelTriggerCallback Triggered_DisableTriggeredActorState;
extern LevelTriggerCallback Triggered_EnableTriggeredActorState;
extern PlayerStateCallback Player_AbsorbImpact;
extern PlayerStateUpdate Player_AimPreviousPositionAtReset;
extern PlayerStateCallback Player_BeginJump;
extern PlayerStateCallback Player_BeginLateralLeap;
extern PlayerStateCallback Player_ClearGlobalFlagBit;
extern PlayerStateCallback Player_DampMotion;
extern PlayerStateCallback Player_ResetMovementInput;
extern PlayerStateCallback Player_ResetObjectVelocity;
extern PlayerStateCallback Player_ResetStunAndReleaseHandles;
extern PlayerStateCallback Player_ResetStunFlags;
extern PlayerStateCallback Player_StartMovingOnStickInput;
extern PlayerStateUpdate Player_UpdateFloatPose;
extern PlayerStateUpdate Player_UpdateFloatingState;
extern PlayerStateUpdate Player_UpdateFlyMode;
extern PlayerStateUpdate Player_UpdateGroundMoveState;
extern PlayerStateUpdate Player_UpdateJumpAirMotion;
extern PlayerStateUpdate Player_UpdateJumpAscent;
extern PlayerStateUpdate Player_UpdateLateralLeap;
extern PlayerStateUpdate Player_UpdateLeapMotion;
extern PlayerStateUpdate Player_UpdateStandingState;
extern PlayerStateUpdate Player_UpdateSwimmingState;
extern PlayerStateUpdate Player_UpdateWadingState;
extern PlayerStateCallback Player_ZeroBodyVelocity;
extern PlayerStateCallback Playerai_BeginRoundEndWait;
extern PlayerStateCallback Playerai_ClearPlayerWeaponLock;
extern PlayerStateUpdate Playerai_EnterMovingSequenceState;
extern PlayerStateUpdate Playerai_EnterStoppedSequenceState;
extern PlayerStateCallback Playerai_InitializeActorModelEffect;
extern PlayerStateCallback Playerai_OffsetActorForState15;
extern PlayerStateCallback Playerai_RequestTrackFifty;
extern PlayerStateCallback Playerai_ResetPlayerAfterDeath;
extern PlayerStateCallback Playerai_ResetPlayerWeaponLock;
extern PlayerStateCallback Playerai_SetRunEndFlag;
extern PlayerStateCallback Playerai_StartPlayerSequence60;
extern PlayerStateCallback Playerai_StartPlayerSequence71;
extern PlayerStateCallback Playerai_StartPlayerSequence72;
extern PlayerStateCallback Playerai_StartPlayerSequence73;
extern PlayerStateCallback Playerai_StartPlayerSequence74;
extern PlayerStateCallback Playerai_StartSequence11;
extern PlayerStateCallback Playerai_StartSequence12;
extern PlayerStateCallback Playerai_StartSequence13;
extern PlayerStateCallback Playerai_StartSequence14;
extern PlayerStateCallback Playerai_StartSequence15;
extern PlayerStateCallback Playerai_StartSequence20;
extern PlayerStateCallback Playerai_StartSequence30;
extern PlayerStateCallback Playerai_StartSequence40;
extern PlayerStateCallback Playerai_StartSequence50;
extern PlayerStateCallback Playerai_StartSequence70;
extern PlayerStateCallback Playerai_StartSequenceTen;
extern PlayerStateUpdate Playerai_UpdateHazardDamage;
extern PlayerStateUpdate Playerai_UpdateRoundEndViewAngles;
extern PlayerStateUpdate Playerai_UpdateRoundEndWait;
extern PlayerStateUpdate Playerai_UpdateRunEndTransition;
extern PlayerStateUpdate Playerai_UpdateSequence11Wait;
extern PlayerStateUpdate Playerai_UpdateSequence12Wait;
extern PlayerStateUpdate Playerai_UpdateSequence13Wait;
extern PlayerStateUpdate Playerai_UpdateSequence14Wait;
extern PlayerStateUpdate Playerai_UpdateSequence15Wait;
extern PlayerStateUpdate Playerai_UpdateSequence20Wait;
extern PlayerStateUpdate Playerai_UpdateSequence30Wait;
extern PlayerStateUpdate Playerai_UpdateSequence40Wait;
extern PlayerStateUpdate Playerai_UpdateSequence50Wait;
extern PlayerStateUpdate Playerai_UpdateSequence60RunEndPose;
extern PlayerStateUpdate Playerai_UpdateSequence60Wait;
extern PlayerStateUpdate Playerai_UpdateSequence70Wait;
extern PlayerStateUpdate Playerai_UpdateSequence71RunEndPose;
extern PlayerStateUpdate Playerai_UpdateSequence72RunEndPose;
extern PlayerStateUpdate Playerai_UpdateSequence73RunEndPose;
extern PlayerStateUpdate Playerai_UpdateSequence74RunEndPose;
extern PlayerStateUpdate Playerai_UpdateTargetFacing;
extern PlayerStateUpdate Playerai_UpdateTravelSequence;
extern PlayerStateUpdate Playerai_UpdateWalkingMovement;
extern SessionCallback Session_AdvanceIntroForMemorySize;
extern SessionCallback Session_AdvanceToModeEight;
extern SessionCallback Session_AdvanceToModeFive;
extern SessionCallback Session_AdvanceToModeFour;
extern SessionCallback Session_ClearSessionPlayerPools;
extern SessionCallback Session_DrawCenteredIntroText;
extern SessionCallback Session_DrawFullscreenBackdrop;
extern SessionCallback Session_DrawIntroBackdrop;
extern SessionCallback Session_DrawMode10Session;
extern SessionCallback Session_DrawMode11Session;
extern SessionCallback Session_DrawMode12Session;
extern SessionCallback Session_DrawMode16Credits;
extern SessionCallback Session_DrawMode17Credits;
extern SessionCallback Session_DrawMode4Backdrop;
extern SessionCallback Session_DrawMode5Session;
extern SessionCallback Session_DrawMode8Session;
extern SessionCallback Session_DrawMode9Session;
extern SessionCallback Session_DrawRoundTimeoutSession;
extern SessionCallback Session_DrawSessionWithRoundTimeout;
extern SessionCallback Session_EnterPendingSessionMode;
extern SessionCallback Session_HandleMode10Input;
extern SessionCallback Session_HandleMode11Input;
extern SessionCallback Session_HandleMode12Input;
extern SessionCallback Session_HandleMode16CreditsInput;
extern SessionCallback Session_HandleMode17CreditsInput;
extern SessionCallback Session_HandleMode5Input;
extern SessionCallback Session_HandleMode7Transition;
extern SessionCallback Session_HandleMode9Input;
extern SessionCallback Session_InitializeFrontendScreenState;
extern SessionCallback Session_InitializeMode16Credits;
extern SessionCallback Session_InitializeMode17Credits;
extern SessionCallback Session_InitializeMode8Scene;
extern SessionCallback Session_ResetMode10Items;
extern SessionCallback Session_ResetMode11Items;
extern SessionCallback Session_ResetMode12Items;
extern SessionCallback Session_ResetMode4Effects;
extern SessionCallback Session_ResetMode5Items;
extern SessionCallback Session_ResetMode9Items;
extern SessionCallback Session_ResetSceneForIntro;
extern SessionCallback Session_ResumeSelectedSession;
extern SessionCallback Session_SetMode7AudioState;
extern SessionCallback Session_SetupLoadingBackdropRev1;
extern SessionCallback Session_StartRound;
extern SessionCallback Session_UpdateBootPakProbe;
extern SessionCallback Session_UpdateMode6;


#include "COMMON/SESSION_CALLBACKS.H"
struct SessionCallbacks g_sessionCallbacks[] = {
    {Session_InitializeFrontendScreenState, Session_UpdateBootPakProbe, Session_DrawRoundTimeoutSession},
    {Session_ResetSceneForIntro, Session_AdvanceIntroForMemorySize, Session_DrawIntroBackdrop},
    {NULL, Session_AdvanceToModeFive, Session_DrawCenteredIntroText},
    {Session_ClearSessionPlayerPools, Session_AdvanceToModeFour, Session_SetupLoadingBackdropRev1},
    {Session_ResetMode4Effects, Session_AdvanceToModeEight, Session_DrawMode4Backdrop},
    {Session_ResetMode5Items, Session_HandleMode5Input, Session_DrawMode5Session},
    {NULL, Session_UpdateMode6, NULL},
    {Session_SetMode7AudioState, Session_HandleMode7Transition, Session_DrawFullscreenBackdrop},
    {Session_InitializeMode8Scene, NULL, Session_DrawMode8Session},
    {Session_ResetMode9Items, Session_HandleMode9Input, Session_DrawMode9Session},
    {Session_ResetMode10Items, Session_HandleMode10Input, Session_DrawMode10Session},
    {Session_ResetMode11Items, Session_HandleMode11Input, Session_DrawMode11Session},
    {Session_ResetMode12Items, Session_HandleMode12Input, Session_DrawMode12Session},
    {Session_StartRound, NULL, Session_DrawSessionWithRoundTimeout},
    {Session_ResumeSelectedSession, NULL, Session_DrawSessionWithRoundTimeout},
    {NULL, NULL, NULL},
    {Session_InitializeMode16Credits, Session_HandleMode16CreditsInput, Session_DrawMode16Credits},
    {Session_InitializeMode17Credits, Session_HandleMode17CreditsInput, Session_DrawMode17Credits},
    {NULL, NULL, NULL},
    {NULL, NULL, NULL},
    {NULL, Session_EnterPendingSessionMode, NULL},
};

struct ActorKindOperations g_actorDefinitionTable = {Weapon_InitializeFireStateCallbacks, NULL};
static struct ActorKindOperations actorOperations[] = {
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

struct ActorKindOperations *g_actorTypeOperations[] = {
    NULL, NULL, &actorOperations[2], &actorOperations[3],
    &actorOperations[4], NULL, &actorOperations[6], &actorOperations[7],
    NULL, &actorOperations[9], &actorOperations[10], NULL,
    NULL, NULL, NULL,
};

CameraModeCallback *g_cameraGameplayModeCallbacks[][2] = {
    {NULL, NULL},
};

CameraModeCallback *g_cameraModeCallbacks[] = {NULL};
static struct ActorTriggerOperations emptyTrigger;
static struct ActorTriggerOperations triggers2[] = {
    {NULL, NULL}, {PlayerMatrix_RequestOpen, NULL},
    {PlayerMatrix_RequestClose, NULL}, {PlayerMatrix_DeactivateMotion, PlayerMatrix_DisableEventActor},
    {PlayerMatrix_ActivateMotion, PlayerMatrix_EnableEventActor}, {PlayerMatrix_EnableCollisionFlags, NULL},
    {PlayerMatrix_MarkOpenAndResetTimer, NULL}, {PlayerMatrix_MarkCloseRequested, NULL},
    {PlayerMatrix_ClearCollisionBit, NULL}, {Link_CaptureActorTransform, NULL},
    {Link_DeactivateActorState, NULL},
};

static struct ActorTriggerOperations triggers3[] = {
    {NULL, NULL}, {MovingAI_SetActorStateActive, MovingAI_EnableTriggerActor},
    {MovingAI_ClearActorStateActive, MovingAI_DisableTriggerActor},
};

static struct ActorTriggerOperations triggers4[] = {
    {NULL, NULL}, {Turret_LinkEffect_Activate, NULL},
    {Turret_LinkEffect_MakeVisible, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL},
};

static struct ActorTriggerOperations triggers6[] = {
    {NULL, NULL}, {Action_RequestInactiveState, Action_EnableTriggerActor},
    {Action_RequestActiveState, Action_DisableTriggerActor}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
};

static struct ActorTriggerOperations triggers7[] = {
    {NULL, NULL}, {Device_RequestAndSetActiveState, Device_EnableTriggerActor},
    {Link_ClearActorStateBit, NULL}, {Link_SetActorStateBit, NULL},
    {Link_ClearActorFlagMask, NULL}, {Link_SetActorFlagMask, NULL},
    {Link_CaptureActorTransform, NULL}, {Link_DeactivateActorState, NULL},
};

static struct ActorTriggerOperations triggers9[] = {
    {NULL, NULL}, {Triggered_StartTriggerAnimation, NULL},
    {Triggered_ClearCollisionAndActivate, Triggered_EnableTriggeredActorState}, {Triggered_DeactivateForSequence, Triggered_DisableTriggeredActorState},
    {Link_RequestOwnerTrack, Link_RequestGlobalTrack}, {Link_PlayTriggerSoundCallback, Link_PlayTriggerSound},
    {Link_DispatchTriggerAudio, Link_SelectTriggerMusic}, {Link_SetTriggerTrackCallback, Link_SetTriggerTrack},
    {Triggered_SetPairedDefinitionBytes, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
    {NULL, NULL}, {NULL, NULL},
};

static struct ActorTriggerOperations triggers10[] = {
    {NULL, NULL}, {Action_RequestStateOn, Actionai_EnableTrigger},
    {Action_RequestStateOff, Actionai_DisableTrigger}, {Link_RequestOwnerTrack, Link_RequestGlobalTrack},
    {Link_ClearActorFlagMask, NULL}, {Link_PlayTriggerSoundCallback, Link_PlayTriggerSound},
    {Link_DispatchTriggerAudio, Link_SelectTriggerMusic}, {Link_SetTriggerTrackCallback, Link_SetTriggerTrack},
    {Link_ClearActorStateBit, NULL}, {Link_SetActorStateBit, NULL},
    {Link_SetActorFlagMask, NULL},
};

struct ActorTriggerOperations *g_actorTriggerDispatchTables[] = {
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
    {NULL, Playerai_UpdateWalkingMovement, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2010, 196608}},
    {NULL, Player_UpdateGroundMoveState, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 2660, 196608}},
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
    {Player_ResetObjectVelocity, NULL, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {524288, 1, 131072}},
    {NULL, Player_AimPreviousPositionAtReset, &g_collisionProfiles[COLLISION_PROFILE_FLY], {1048576, 1, 131072}},
    {Playerai_ResetPlayerAfterDeath, NULL, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 0, 65536}},
    {Player_ResetStunAndReleaseHandles, NULL, &g_defaultActorCollisionInfo, {0, 0, 65536}},
    {Player_ResetStunFlags, NULL, &g_defaultActorCollisionInfo, {0, 0, 65536}},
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
    {NULL, Playerai_UpdateTargetFacing, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 1, 131072}},
    {NULL, Playerai_UpdateRoundEndViewAngles, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 1, 131072}},
    {Playerai_StartPlayerSequence71, Playerai_UpdateSequence71RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7043, 65536}},
    {Playerai_StartPlayerSequence72, Playerai_UpdateSequence72RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7044, 65536}},
    {Playerai_StartPlayerSequence73, Playerai_UpdateSequence73RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7045, 65536}},
    {Playerai_StartPlayerSequence74, Playerai_UpdateSequence74RunEndPose, &g_collisionProfiles[COLLISION_PROFILE_SEQUENCE], {0, 7046, 65536}},
    {NULL, NULL, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 23300, 131072}},
    {Playerai_SetRunEndFlag, Playerai_UpdateRunEndTransition, &g_collisionProfiles[COLLISION_PROFILE_GROUND], {0, 23301, 131072}},
};

static void * credits[] = {
    GAME_TEXT("                           RAGE WARS TEAM"), GAME_TEXT(""), GAME_TEXT("PROJECT MANAGER"),
    GAME_TEXT("MARK PACINI"), GAME_TEXT(""), GAME_TEXT("LEAD PROGRAMMER"),
    GAME_TEXT("FRANCISCO JAVIER LAFUENTE"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("LEAD ARTIST"), GAME_TEXT("MICHAEL DAUBERT"), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("JASON BEHR - DESIGN"), GAME_TEXT("BRUCE COONER - PROGRAMMING"),
    GAME_TEXT("JIM COWLISHAW - PROGRAMMING"), GAME_TEXT("MICHAEL FONG - DIGITAL PRODUCTIONS"), GAME_TEXT("NEILL GLANCY - DESIGN"),
    GAME_TEXT("MICHAEL HUEY - DESIGN"), GAME_TEXT("MATT KYLE - PROGRAMMING"), GAME_TEXT("TREVOR LEMOINE - DIGITAL PRODUCTIONS"),
    GAME_TEXT("MARC MACKIN - DIGITAL PRODUCTIONS"), GAME_TEXT("BRAD MARQUES - DIGITAL PRODUCTIONS"), GAME_TEXT("PAUL MASTERS - PROGRAMMING"),
    GAME_TEXT("ROBBIE MILLER - DIGITAL PRODUCTIONS"), GAME_TEXT("JEFF SHELTON - DESIGN"), GAME_TEXT("ROBERT WILSHER - DIGITAL PRODUCTIONS"),
    GAME_TEXT("ROB WHITAKER - DIGITAL PRODUCTIONS"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                         ADDITIONAL ART"), GAME_TEXT(""), GAME_TEXT("SCOTT BROCKER"),
    GAME_TEXT("PETER FRANCO"), GAME_TEXT("ALEX OMLANSKY"), GAME_TEXT("RYAN TRACY"),
    GAME_TEXT("DIGITAL IMAGING GROUP"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                   ADDITIONAL PROGRAMMING"), GAME_TEXT(""), GAME_TEXT("STEVE BROUMLEY"),
    GAME_TEXT("STEVAN HIRD"), GAME_TEXT("ANDY ONEIL"), GAME_TEXT("DAVID SMITH"),
    GAME_TEXT("BRIAN WATSON"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                       ADDITIONAL DESIGN"), GAME_TEXT(""), GAME_TEXT("DAVID DIENSTBIER"),
    GAME_TEXT("BEY BICKERTON"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                           SOUND DESIGN"), GAME_TEXT(""), GAME_TEXT("DARREN MITCHELL"),
    GAME_TEXT("MARC SCHAEFGEN"), GAME_TEXT("JOHN HENKE"), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("                           AUSTIN QA"), GAME_TEXT(""),
    GAME_TEXT("QA MANAGER"), GAME_TEXT("TODD DOWD"), GAME_TEXT(""),
    GAME_TEXT("PROJECT LEAD"), GAME_TEXT("RUSS BREWER"), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("                                   TESTERS"), GAME_TEXT(""),
    GAME_TEXT("JERREMY ARNSTON"), GAME_TEXT("CHRIS KENDALL"), GAME_TEXT("MARK RICHARDS"),
    GAME_TEXT("BRANDON ROWLETT"), GAME_TEXT("JIM STRONG"), GAME_TEXT("SHANE TATE"),
    GAME_TEXT("JUSTIN WITHERS"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                       CHARACTER VOICES"), GAME_TEXT(""), GAME_TEXT("TRAVIS DAVIS - TUROK"),
    GAME_TEXT("BERNADETTE NASON - ADON"), GAME_TEXT("TODD LOWE - PURLIN"), GAME_TEXT("JESSICA ROBERTSON - SYRA"),
    GAME_TEXT("DAVID KRAUSE - FIREBORN / DINOSOIDS"), GAME_TEXT("DAVID DIENSTBIER - CAMPAIGNER"), GAME_TEXT("JOSE BROWN - OBLIVION / GUARDIAN"),
    GAME_TEXT("DOUG FORREST - BASTILLE"), GAME_TEXT("TITOS MENCHACA - TAL SET"), GAME_TEXT("MARC SCHAEFGEN - LORD OF THE DEAD"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("        ACCLAIM STUDIOS AUSTIN DIRECTORS"),
    GAME_TEXT(""), GAME_TEXT("GM OF ACCLAIM STUDIOS AUSTIN"), GAME_TEXT("RUSSELL BYRD"),
    GAME_TEXT(""), GAME_TEXT("TECHNICAL DIRECTOR"), GAME_TEXT("STEVEN BROUMLEY"),
    GAME_TEXT(""), GAME_TEXT("DIRECTOR OF PRODUCT DEVELOPMENT"), GAME_TEXT("MALCOLM CRUMMACK"),
    GAME_TEXT(""), GAME_TEXT("CREATIVE DIRECTOR"), GAME_TEXT("DAVID DIENSTBIER"),
    GAME_TEXT(""), GAME_TEXT("AUDIO MANAGER"), GAME_TEXT("DARREN MITCHELL"),
    GAME_TEXT(""), GAME_TEXT("DIRECTOR OF DIGITAL PRODUCTIONS"), GAME_TEXT("ALAN JOHNSON"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("                       GLOBAL DIRECTORS"),
    GAME_TEXT(""), GAME_TEXT("VP OF PRODUCT DEVELOPMENT AND DESIGN"), GAME_TEXT("NIGEL COOK"),
    GAME_TEXT(""), GAME_TEXT("VP OF DIGITAL PRODUCTIONS"), GAME_TEXT("CYRUS LUM"),
    GAME_TEXT(""), GAME_TEXT("VP OF TECHNOLOGY"), GAME_TEXT("CRAIG GALLEY"),
    GAME_TEXT(""), GAME_TEXT("EXECUTIVE VP OF ACCLAIM STUDIOS"), GAME_TEXT("DARREN STUBBINGTON"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("                           PUBLISHER CREDITS"),
    GAME_TEXT(""), GAME_TEXT("                ACCLAIM ENTERTAINMENT INC."), GAME_TEXT("                  NY PRODUCT DEVELOPMENT"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("PRODUCER"),
    GAME_TEXT("JAMES DALY"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("PROJECT TRACKING"), GAME_TEXT("KATHLEEN BYRNE"), GAME_TEXT("NICOLE RUISI"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("MANUAL SUPPORT MANAGER"),
    GAME_TEXT("BILL DICKSON"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("QA MANAGER"), GAME_TEXT("CAROL CARACCIOLO"), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("QA SUPERVISOR"), GAME_TEXT("DALE TAYLOR"),
    GAME_TEXT("JEFF ROSA"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("SENIOR LEAD ANALYST"), GAME_TEXT("BRIAN REGAN"), GAME_TEXT("MIKE PATTERSON"),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT("LEAD ANALYSTS"),
    GAME_TEXT("MARK GARONE"), GAME_TEXT("MATT CANONICO"), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("PROJECT LEADS"), GAME_TEXT("CHRIS RAPPO"),
    GAME_TEXT("JON NICOLAI"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                                   TESTERS"), GAME_TEXT("PAUL DICARLO"), GAME_TEXT("JOSHUA ROGERS"),
    GAME_TEXT("DAN BADILLA"), GAME_TEXT("BRHETT HOHWALD"), GAME_TEXT("LUC ANGRAND II"),
    GAME_TEXT("SCOTT SNOPOWSKI"), GAME_TEXT("MAURICE PHILIPS"), GAME_TEXT("JOE CARBONE"),
    GAME_TEXT("PAUL JOHNSON"), GAME_TEXT("DJ PELUSO"), GAME_TEXT("JAY CAPOZELLO"),
    GAME_TEXT("MARK BERKOWITZ"), GAME_TEXT("LLOYD THOMPSON"), GAME_TEXT("MAX IMAS"),
    GAME_TEXT(""), GAME_TEXT("TURNOVER COORDINATOR"), GAME_TEXT("CHRIS MAHER"),
    GAME_TEXT(""), GAME_TEXT("TURNOVER TECHNICIAN"), GAME_TEXT("ANTHONY GENTILE"),
    GAME_TEXT(""), GAME_TEXT("TECHNICIANS"), GAME_TEXT("CHRIS ZINO"),
    GAME_TEXT("MIKE STERZEL"), GAME_TEXT("CHRIS FRISONE"), GAME_TEXT("ULISES BATALLA"),
    GAME_TEXT(""), GAME_TEXT("MARKETING PRODUCT MANAGER"), GAME_TEXT("DON JACKSON"),
    GAME_TEXT(""), GAME_TEXT("MARKETING GAME ANALYST"), GAME_TEXT("JP CARNOVALE"),
    GAME_TEXT("JACK SCALICI"), GAME_TEXT(""), GAME_TEXT("PR MANAGER"),
    GAME_TEXT("MICHELLE SEEBACH"), GAME_TEXT(""), GAME_TEXT("SR. MANAGER ACCLAIM ONLINE"),
    GAME_TEXT("BEN FISCHBACH"), GAME_TEXT(""), GAME_TEXT("INTERNET ARCHITECT"),
    GAME_TEXT("BOBBY SAHA"), GAME_TEXT(""), GAME_TEXT("ONLINE EDITOR"),
    GAME_TEXT("ED FORTUNE"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT("                      SPECIAL THANKS"), GAME_TEXT(""), GAME_TEXT("WE WOULD LIKE TO EXTEND A SPECIAL"),
    GAME_TEXT("THANK YOU TO ALL OF THE"), GAME_TEXT("FRIENDS AND FAMILY OF THE"), GAME_TEXT("RAGE WARS TEAM FOR THEIR"),
    GAME_TEXT("SUPPORT AND UNDERSTANDING"), GAME_TEXT("OF WHY WE WERE NEVER HOME."), GAME_TEXT(""),
    GAME_TEXT("           ADDITIONAL SPECIAL THANKS TO"), GAME_TEXT("JENNY COWLISHAW"), GAME_TEXT("DAMARIS (COCO AND SNIKERS TOO!)"),
    GAME_TEXT("MARLENE AND RAYMOND PACINI - THANKS"), GAME_TEXT("FOR LETTING ME DO WHAT I LOVE!"), GAME_TEXT("DR. DON T. HUEY, JR., D.C. - MY BIG"),
    GAME_TEXT("BROTHER. BE FREE. I MISS YOU."), GAME_TEXT("DAVID AND MATT AT SATELLITE STUDIO"), GAME_TEXT("JEFF EVERETT FOR LETTING US BORROW"),
    GAME_TEXT("HALF OF HIS TEAM"), GAME_TEXT("SHEA MACKIN, CADE, KYLAN, AND FAMILY"), GAME_TEXT("MIKE MARQUES"),
    GAME_TEXT("DAN HILL AND FAMILY"), GAME_TEXT("GREY THANKS KAS, TS BEHR, AND BEN"), GAME_TEXT("LORRAINE, BRITTANY AND KATIE"),
    GAME_TEXT("ANGELA FOR WAITING UP FOR ME AT NIGHT"), GAME_TEXT("RAMI FOR TEACHING ME ABOUT MONKEYS"), GAME_TEXT("ANNA LANGSTON, SIMON SKEDD,"),
    GAME_TEXT("JIM DELBRIDGE, HAILEY, SEBASTIAN"), GAME_TEXT("AND LILLY"), GAME_TEXT("PAM, TRUMAN AND TUCKER FOR"),
    GAME_TEXT("THEIR PATIENCE"), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT(""), GAME_TEXT(""),
    GAME_TEXT(""), GAME_TEXT("VISIT OUR WEBSITE AT WWW.ACCLAIM.NET"), NULL,
};

void *g_creditsLocalizedLines[] = {(void *)credits};
/* One name pointer. A record that keeps a name list points at its first slot. */
struct NameSlot { void *text; };
static struct NameSlot characterNames[] = {
    {GAME_TEXT("TUROK")}, {GAME_TEXT("MANTID DRONE")}, {GAME_TEXT("CAMPAIGNER")}, {GAME_TEXT("FIREBORN")},
    {GAME_TEXT("MANTID SOLDIER")}, {GAME_TEXT("ADON")}, {GAME_TEXT("LORD OF THE DEAD")}, {GAME_TEXT("ELITE GUARD")},
    {GAME_TEXT("GUARDIAN")}, {GAME_TEXT("JUGGERNAUT")}, {GAME_TEXT("OBLIVION SPAWN")}, {GAME_TEXT("BASTILLE")},
    {GAME_TEXT("SYRA")}, {GAME_TEXT("SYMBIONT")}, {GAME_TEXT("TAL SET")}, {GAME_TEXT("RAPTOR")},
    {GAME_TEXT("MANTID MITES")},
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

/* The animations a charge and a held shot choose from: each kind with its weight, and -1 ends a list. */
static const s16 chargeAnimations[][2] = {{20210, 10}, {20220, 10}, {20230, 10}, {20240, 10}, {-1, 0}};
static const s16 heldFireAnimations[][2] = {{20550, 10}, {20551, 10}, {20552, 10}, {20553, 10}, {-1, 0}};

static const StateEntry commonRows[] = {
    {.id = 0, .enter = Weaponai_InitializeSwitchForSingleRound, .update = Weapon_ResetControllerAndSpin,
     .animation = STATE_ANIMATION_KIND_OF(20000), .scale = 1.0f},
    {.id = 1, .enter = Weapon_ReleaseHandlesAndExitState39, .update = Weapon_UpdateIdleWeaponSelection,
     .animation = STATE_ANIMATION_KIND_OF(20010), .scale = 1.0f, .threshold = 2},
    {.id = 2, .enter = Weapon_ReleaseLinkedActorHandles, .update = Weaponai_UpdateAlternateFire,
     .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_UpdateAlternateFire, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    {.id = 4, .enter = Weapon_InitializeChargeForWeaponEight, .update = Weapon_UpdateTriggerReleaseState,
     .animation = STATE_ANIMATION_CHOICES_OF(chargeAnimations), .scale = 1.0f, .threshold = 3},
    {.id = 8, .enter = Weapon_InitializeChargeForWeaponFive, .update = Weaponai_UpdateHeldFire,
     .animation = STATE_ANIMATION_CHOICES_OF(heldFireAnimations), .scale = 1.0f, .threshold = 3},
    {.id = 7, .update = Weapon_UpdateIdleWeaponSelection, .animation = STATE_ANIMATION_KIND_OF(20249), .scale = 1.0f,
     .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable commonStates = {.entries = commonRows};
static const StateEntry inflatorRows[] = {
    {.id = 2, .update = Weaponai_UpdateSpinAndAlternateFire, .animation = STATE_ANIMATION_KIND_OF(20100),
     .scale = 1.0f},
    {.id = 3, .update = Weaponai_UpdateSpinAndAlternateFire, .animation = STATE_ANIMATION_KIND_OF(20110),
     .scale = 1.0f},
    {.id = 5, .enter = Weapon_PlayStartupCue9E2, .update = Weapon_AdvanceSpinAndTriggerMode,
     .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f, .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable inflatorStates = {.next = &commonStates, .entries = inflatorRows};
static const StateEntry minigunRows[] = {
    {.id = 2, .enter = Weapon_ReleaseLinkedActorHandles, .update = Weapon_UpdateNormalFireAction,
     .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weapon_UpdateNormalFireAction, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 4, .enter = Weapon_InitializeChargeAndStartupCues, .update = Weaponai_UpdateChargeAndRepeatCue,
     .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f, .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable minigunStates = {.next = &commonStates, .entries = minigunRows};
static const StateEntry emaciatorRows[] = {
    {.id = 2, .enter = Weapon_ReleaseLinkedActorHandles, .update = Weaponai_ToggleFiringModeWithAmmoCheck,
     .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_ToggleFiringModeWithAmmoCheck, .animation = STATE_ANIMATION_KIND_OF(20100),
     .scale = 1.0f},
    {.id = 4, .enter = Weapon_EnterChargeStateWithCues, .update = Weaponai_UpdateSpinAndRepeatCue,
     .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f, .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable emaciatorStates = {.next = &commonStates, .entries = emaciatorRows};
static const StateEntry boomerangRows[] = {
    {.id = 2, .update = Weaponai_UpdateAnimatedFiringMode, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_UpdateAnimatedFiringMode, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable boomerangStates = {.next = &commonStates, .entries = boomerangRows};
static const StateEntry flareGunRows[] = {
    {.id = 8, .enter = Weapon_SetDelayAndRequestStateEight, .update = Weaponai_UpdateHeldFire,
     .animation = STATE_ANIMATION_CHOICES_OF(heldFireAnimations), .scale = 1.0f, .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable flareGunStates = {.next = &commonStates, .entries = flareGunRows};
static const StateEntry mag60Rows[] = {
    {.id = 2, .update = Weaponai_TryEnterAmmoCostState, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_TryEnterAmmoCostState, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 11, .update = Weapon_UpdateHeldAlternateFire, .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable mag60States = {.next = &commonStates, .entries = mag60Rows};
static const StateEntry grenadeRows[] = {
    {.id = 2, .update = Weaponai_TryEnterAlternateStateEight, .animation = STATE_ANIMATION_KIND_OF(20100),
     .scale = 1.0f},
    {.id = 3, .update = Weaponai_TryEnterAlternateStateEight, .animation = STATE_ANIMATION_KIND_OF(20100),
     .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable grenadeStates = {.next = &commonStates, .entries = grenadeRows};
static const StateEntry napalmRows[] = {
    {.id = 2, .update = Weapon_UpdateSpecialFireAndAmmo, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weapon_UpdateSpecialFireAndAmmo, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable napalmStates = {.next = &commonStates, .entries = napalmRows};
static const StateEntry shotgunRows[] = {
    {.id = 2, .enter = Weapon_ReleaseLinkedActorHandles, .update = Weaponai_TryEnterAlternateAmmoMode,
     .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_TryEnterAlternateAmmoMode, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    {.id = 5, .update = Weapon_RequestReleaseOnEnabledEvent, .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f,
     .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable shotgunStates = {.next = &commonStates, .entries = shotgunRows};
static const StateEntry warhammerRows[] = {
    {.id = 5, .enter = Weapon_PlayStartupCue80C, .update = Weapon_UpdateAlternateTriggerCompletion,
     .animation = STATE_ANIMATION_KIND_OF(20200), .scale = 1.0f, .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable warhammerStates = {.next = &shotgunStates, .entries = warhammerRows};
static const StateEntry chestBursterRows[] = {
    {.id = 2, .update = Weaponai_TryEnterChargedAlternateMode, .animation = STATE_ANIMATION_KIND_OF(20100),
     .scale = 1.0f},
    {.id = 3, .update = Weaponai_TryEnterChargedAlternateMode, .animation = STATE_ANIMATION_KIND_OF(20110),
     .scale = 1.0f},
    {.id = 5, .update = Weapon_ApproachSpinPhaseAndRelease, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f,
     .threshold = 3},
    STATE_ENTRY_END,
};
static const ActorStateTable chestBursterStates = {.next = &commonStates, .entries = chestBursterRows};
static const StateEntry scorpionRows[] = {
    {.id = 2, .update = Weaponai_UpdateForceMarkerTrigger, .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = Weaponai_UpdateForceMarkerTrigger, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    STATE_ENTRY_END,
};
static const ActorStateTable scorpionStates = {.next = &commonStates, .entries = scorpionRows};

/* A pack weapon raises and lowers as every weapon does. Its idle and its walk run the hands of PORT/PACK_ARMS.H. */
static const StateEntry packRows[] = {
    {.id = 2, .enter = Weapon_ReleaseLinkedActorHandles, .update = PackArms_Tick,
     .animation = STATE_ANIMATION_KIND_OF(20100), .scale = 1.0f},
    {.id = 3, .update = PackArms_Tick, .animation = STATE_ANIMATION_KIND_OF(20110), .scale = 1.0f},
    STATE_ENTRY_END,
};
const ActorStateTable g_packWeaponStates = {.next = &commonStates, .entries = packRows};

static struct NameSlot weaponNames[] = {
    {GAME_TEXT("WARHAMMER")}, {GAME_TEXT("BOOMERANG")}, {GAME_TEXT("TEK CROSSBOW")}, {GAME_TEXT("MAG 60")},
    {GAME_TEXT("SHOTGUN")}, {GAME_TEXT("ASSAUlT RIFLE")}, {GAME_TEXT("MINIGUN")}, {GAME_TEXT("PLASMA RIFLE")},
    {GAME_TEXT("FREEZE GUN")}, {GAME_TEXT("FLARE GUN")}, {GAME_TEXT("GRENADES")}, {GAME_TEXT("SCORPION")},
    {GAME_TEXT("NAPALM GEL")}, {GAME_TEXT("EMACIATOR")}, {GAME_TEXT("INFLATOR")}, {GAME_TEXT("CHEST BURSTER")},
    {GAME_TEXT("RAPTOR CLAW")}, {GAME_TEXT("MITE BITE")}, {GAME_TEXT("CEREBRAL BORE")}, {GAME_TEXT("PFM MINE")},
    {GAME_TEXT("IRON CLAW")}, {GAME_TEXT("SENTRY TURRET")},
};

static WeaponRecord weapons[] = {
    {&weaponNames[0], {1219, 3000, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {NULL, NULL, NULL, {NULL, NULL, NULL}}, &warhammerStates, NULL, Weapon_EaseSpinForActionFive, NULL,
     {{PACK_ATTACK_SWING, 0.0f}, {PACK_ATTACK_SWING, 0.0f}}},
    {&weaponNames[1], {1220, 3001, 0, -1, -1, 760, 761, 0}, 3, 0.0f, 0.87266469f,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[0], &ammo[1], NULL, {&ammo[0], &ammo[1], NULL}}, &boomerangStates, NULL, NULL, NULL,
     {{PACK_ATTACK_THROW, 0.0f}, {PACK_ATTACK_THROW, 0.0f}}},
    {&weaponNames[2], {1221, 3002, 3203, -1, -1, 730, 730, 0}, 35, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[2], &ammo[3], NULL, {&ammo[31], &ammo[32], NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[3], {1222, 3003, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 1.0471977f,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[4], &ammo[5], NULL, {&ammo[33], &ammo[34], NULL}}, &mag60States, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[4], {1223, 3004, 0, -1, -1, 730, 730, 0}, 7, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[6], &ammo[7], NULL, {&ammo[35], &ammo[36], NULL}}, &shotgunStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[5], {1224, 3005, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[8], &ammo[9], NULL, {&ammo[37], &ammo[38], NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[6], {1225, 3006, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[10], NULL, NULL, {&ammo[39], NULL, NULL}}, &minigunStates, Weapon_ApplyScaledSideYaw, Weaponai_DecaySpinAndActivateEffect, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[7], {1226, 3007, 3203, -1, -1, 730, 730, 0}, 39, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[11], &ammo[12], NULL, {&ammo[40], &ammo[41], NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[8], {1227, 3008, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[13], &ammo[14], NULL, {&ammo[42], &ammo[43], NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[9], {1228, 3009, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[15], &ammo[16], NULL, {&ammo[44], &ammo[45], NULL}}, &flareGunStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[10], {1229, 3010, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[17], &ammo[18], NULL, {&ammo[46], &ammo[47], NULL}}, &grenadeStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[11], {1230, 3011, 0, -1, -1, 730, 730, 0}, 7, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[19], NULL, NULL, {&ammo[48], NULL, NULL}}, &scorpionStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[12], {1231, 3012, 0, -1, -1, -1, -1, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[20], NULL, NULL, {&ammo[49], NULL, NULL}}, &napalmStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[13], {1232, 3013, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[21], &ammo[22], NULL, {&ammo[50], &ammo[51], NULL}}, &emaciatorStates, Weapon_ApplySideDependentYaw, Weaponai_SettleSpinToThirdTurn, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[14], {1233, 3014, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[23], &ammo[24], NULL, {&ammo[52], &ammo[53], NULL}}, &inflatorStates, NULL, Weapon_EaseSpinForActionFive, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[15], {1234, 3015, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[25], &ammo[26], NULL, {&ammo[54], &ammo[55], NULL}}, &chestBursterStates, Weapon_TranslateEventSixByPitch, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[16], {1235, (u16)-1, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {NULL, NULL, NULL, {NULL, NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SWING, 0.0f}, {PACK_ATTACK_SWING, 0.0f}}},
    {&weaponNames[17], {1236, (u16)-1, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {NULL, NULL, NULL, {NULL, NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_STAB, 0.0f}, {PACK_ATTACK_STAB, 0.0f}}},
    {&weaponNames[18], {1237, 3016, 0, -1, -1, 710, 711, 0}, 3, 4.0f, 0.785398245f,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[27], NULL, NULL, {&ammo[56], NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[19], {1238, 3017, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[57], NULL, NULL, {&ammo[28], NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[20], {1239, 3018, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[30], NULL, NULL, {&ammo[59], NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
    {&weaponNames[21], {1241, 3020, 0, -1, -1, 730, 730, 0}, 3, 0.0f, 0,
     {{6.0f, 7.0f, 10.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}, {&ammo[29], NULL, NULL, {&ammo[58], NULL, NULL}}, &commonStates, NULL, NULL, NULL,
     {{PACK_ATTACK_SHOT, 0.0f}, {PACK_ATTACK_SHOT, 0.0f}}},
};

WeaponRecord *g_weaponInfoByType[] = {
    &weapons[0], &weapons[1], &weapons[2], &weapons[3],
    &weapons[4], &weapons[5], &weapons[6], &weapons[7],
    &weapons[8], &weapons[9], &weapons[10], &weapons[11],
    &weapons[12], &weapons[13], &weapons[14], &weapons[15],
    &weapons[16], &weapons[17], &weapons[18], &weapons[19],
    &weapons[20], &weapons[21],
};
