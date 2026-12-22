#include "TYPES.H"
extern int Action_ActivateActorAndClearMotion();
extern int Action_ActivateBreakableState();
extern int Action_ClearBreakableState();
extern int Action_DeactivateBreakable();
extern int Action_DisableTriggerActor();
extern int Action_EnableTriggerActor();
extern int Action_RequestActiveState();
extern int Action_RequestInactiveState();
extern int Action_RequestStateOff();
extern int Action_RequestStateOn();
extern int Action_ResolveBreakableHit();
extern int Action_SetBreakableState();
extern int Action_SetEnterHandler();
extern int Action_ToggleActorState();
extern int Action_UpdateBreakableHit();
extern int Action_UpdateBreakableProximity();
extern int Actionai_ClearMotionFlags();
extern int Actionai_DisableTrigger();
extern int Actionai_EnableTrigger();
extern int Actionai_InitBreakableMotion();
extern int Actionai_SetDrawHandler();
extern int Actionai_UpdateHealthFlag();
extern int Actionai_UpdateTriggerFlag();
extern int DamageAI_ActivateActor();
extern int DamageAI_ClearCollisionFlagsOnHit();
extern int DamageAI_GetActivationMode();
extern int DamageAI_GetActivationSound();
extern int DamageAI_GetDefinitionValue();
extern int DamageAI_InitializeDispatch();
extern int DamageAI_RequestCurrentActorState();
extern int Device_ClearCollisionFlagsOnHit();
extern int Device_EnableTriggerActor();
extern int Device_RequestAndSetActiveState();
extern int Device_RespondToActivation();
extern int Link_CaptureActorTransform();
extern int Link_ClearActorFlagMask();
extern int Link_ClearActorStateBit();
extern int Link_DeactivateActorState();
extern int Link_DispatchTriggerAudio();
extern int Link_PlayTriggerSound();
extern int Link_PlayTriggerSoundCallback();
extern int Link_RequestGlobalTrack();
extern int Link_RequestOwnerTrack();
extern int Link_SelectTriggerMusic();
extern int Link_SetActorFlagMask();
extern int Link_SetActorStateBit();
extern int Link_SetTriggerTrack();
extern int Link_SetTriggerTrackCallback();
extern int MovingAI_ChooseTriggerDelay();
extern int MovingAI_ClearActorStateActive();
extern int MovingAI_DeviceHealthNoOp();
extern int MovingAI_DisableTriggerActor();
extern int MovingAI_EnableTriggerActor();
extern int MovingAI_GetDeviceHealth();
extern int MovingAI_InitializeDeviceHealth();
extern int MovingAI_InitializeMotionDispatch();
extern int MovingAI_RequestInactiveOnEvent();
extern int MovingAI_SetActorStateActive();
extern int MovingAI_UpdateTriggerDelay();
extern int Widget_CancelSelectionRepeat();
extern int Widget_FreeNumericWidget();
extern int Widget_HandleNumericDecrement();
extern int Widget_HandleNumericIncrement();
extern int Widget_SetLinkedCommand100();
extern int Widget_SetLinkedCommand100WithSound();
extern int Widget_SetLinkedCommand200();
extern int Node_DestroyGridList();
extern int Node_SelectNextGridColumn();
extern int Node_SelectNextGridRow();
extern int Node_SelectPreviousGridColumn();
extern int Node_SelectPreviousGridRow();
extern s32 Pickup_ApplyLifePoints(void *player, void *pickup);
extern int Pickup_ApplyPowerup();
extern int PlayerMatrix_ActivateMotion();
extern int PlayerMatrix_AdvanceClosing();
extern int PlayerMatrix_AdvanceOpening();
extern int PlayerMatrix_ClearCollisionBit();
extern int PlayerMatrix_ClearUnsupportedCloseFlag();
extern int PlayerMatrix_ClearUnsupportedOpenFlag();
extern int PlayerMatrix_DeactivateMotion();
extern int PlayerMatrix_DisableEventActor();
extern int PlayerMatrix_DispatchCloseLinks();
extern int PlayerMatrix_DispatchOpenLinks();
extern int PlayerMatrix_EnableCollisionFlags();
extern int PlayerMatrix_EnableEventActor();
extern int PlayerMatrix_MarkCloseRequested();
extern int PlayerMatrix_MarkOpenAndResetTimer();
extern int PlayerMatrix_RequestClose();
extern int PlayerMatrix_RequestOpen();
extern int PlayerMatrix_UpdateClosingDelay();
extern int PlayerMatrix_UpdateOpeningDelay();

extern int Player_AimPreviousPositionAtReset();
extern int Player_BeginJump();

extern int Player_ClearGlobalFlagBit();

extern int Player_EmptyHandlerAfterAimPreviousPositionAtReset_de();
extern int Player_EmptyHandlerAfterResetObjectVelocity_de();
extern int Player_EmptyHandlerAfterResetStunFlags_de();
extern int Player_EmptyHandlerAfterStartMovingOnStickInput_de();
extern int Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de();
extern int Player_EmptyHandlerBeforeUpdateGroundMoveState_de();


extern int Player_ResetStunAndReleaseHandles();
extern int Player_ResetStunFlags();
extern int Player_StartMovingOnStickInput();
extern int Player_UpdateFloatPose();
extern int Player_UpdateFloatingState();
extern int Player_UpdateFlyMode();
extern int Player_UpdateGroundMoveState();

extern int Player_UpdateJumpAscent();
extern int Player_UpdateLateralLeap();
extern int Player_UpdateLeapMotion();
extern int Player_UpdateStandingState();
extern int Player_UpdateSwimmingState();
extern int Player_UpdateWadingState();

extern int Playerai_BeginRoundEndWait();
extern int Playerai_ClearPlayerWeaponLock();
extern int Playerai_EnterMovingSequenceState();
extern int Playerai_EnterStoppedSequenceState();
extern int Playerai_InitializeActorModelEffect();
extern int Playerai_NoopRoundEndViewAngles_de();
extern int Playerai_NoopRoundEndWaitFirst_de();
extern int Playerai_NoopRoundEndWaitSecond_de();
extern int Playerai_NoopShortSequenceWaitFirst_de();
extern int Playerai_NoopShortSequenceWaitSecond_de();
extern int Playerai_OffsetActorForState15();
extern int Playerai_RequestTrackFifty();
extern int Playerai_ResetPlayerAfterDeath();
extern int Playerai_ResetPlayerWeaponLock();
extern int Playerai_SetRunEndFlag();
extern int Playerai_StartPlayerSequence60();
extern int Playerai_StartPlayerSequence72();
extern int Playerai_StartPlayerSequence73();
extern int Playerai_StartPlayerSequence74();
extern int Playerai_StartSequence11();
extern int Playerai_StartSequence12();
extern int Playerai_StartSequence13();
extern int Playerai_StartSequence14();
extern int Playerai_StartSequence15();
extern int Playerai_StartSequence20();
extern int Playerai_StartSequence30();
extern int Playerai_StartSequence40();
extern int Playerai_StartSequence50();
extern int Playerai_StartSequence70();
extern int Playerai_StartSequenceTen();
extern int Playerai_UpdateHazardDamage();
extern int Playerai_UpdateRoundEndViewAngles();
extern int Playerai_UpdateRoundEndWait();
extern int Playerai_UpdateRunEndTransition();
extern int Playerai_UpdateSequence11Wait();
extern int Playerai_UpdateSequence12Wait();
extern int Playerai_UpdateSequence13Wait();
extern int Playerai_UpdateSequence14Wait();
extern int Playerai_UpdateSequence15Wait();
extern int Playerai_UpdateSequence20Wait();
extern int Playerai_UpdateSequence30Wait();
extern int Playerai_UpdateSequence40Wait();
extern int Playerai_UpdateSequence50Wait();
extern int Playerai_UpdateSequence60RunEndPose();
extern int Playerai_UpdateSequence60Wait();
extern int Playerai_UpdateSequence70Wait();
extern int Playerai_UpdateSequence72RunEndPose();
extern int Playerai_UpdateSequence73RunEndPose();
extern int Playerai_UpdateSequence74RunEndPose();
extern int Playerai_UpdateShortSequenceWait();
extern int Playerai_UpdateTargetFacing();
extern int Playerai_UpdateTravelSequence();
extern int Playerai_UpdateWalkingMovement();
extern int SmpButton_DestroyButtonController();
extern int SmpButton_DestroyListController();
extern int SmpButton_DimButtonItems();
extern int SmpButton_DimButtonItemsWithSound();
extern int SmpButton_DimListItems();
extern int SmpButton_DimListItemsWithSound();
extern int SmpButton_HighlightButtonItems();
extern int SmpButton_HighlightListItems();
extern int SmpButton_SelectNextListEntry();
extern int SmpButton_SelectPreviousListEntry();
extern int SmpFlicker_DestroyController();
extern int SmpFlicker_UpdateFlicker();
extern int SmpFrameAnim_DestroyController();
extern int SmpFrameAnim_UpdateFrameSequence();
extern int SmpList_DestroyController();
extern int SmpList_HandleDecrementInput();
extern int SmpList_HandleIncrementInput();
extern int SmpList_HandleStopEvent();
extern int SmpList_ResetEntryCommands();
extern int SmpList_UpdateSliderMotion();
extern int SmpOverlay_FollowSlotTarget2c();
extern int SmpOverlay_FollowSlotTarget30();
extern int SmpOverlay_FollowSlotTarget34();
extern int SmpOverlay_FollowSlotTarget38();
extern int SmpOverlay_ForwardSlotEvent();
extern int SmpOverlay_FreeEventObject();
extern int SmpOverlay_ReturnUnhandledEvent();
extern int SmpOverlay_SetListWidgetFlag40();
extern int SmpSlider_DestroyController();
extern int SmpSlider_DimSliderItems();
extern int SmpSlider_HighlightSliderItems();
extern int Smp_UpdateFadeProgress();
extern int SpawnAI_DispatchSpawnChoice();
extern int SpawnAI_InitializeActionDelay();
extern int SpawnAI_InitializeActorDispatch();
extern int TickSelectionRepeat();
extern int Triggered_AdvancePathMotion();
extern int Triggered_ClearCollisionAndActivate();
extern int Triggered_DeactivateForSequence();
extern int Triggered_DisableTriggeredActorState();
extern int Triggered_EnableTriggeredActorState();
extern int Triggered_InitializeMotionState();
extern int Triggered_ResetMotionState();
extern int Triggered_SelectMotionSound();
extern int Triggered_SetPairedDefinitionBytes();
extern int Triggered_StartTriggerAnimation();
extern int Turret_Anim_ACTIVATE();
extern int Turret_Code_ACTIVATE();
extern int Turret_Code_DEATH();
extern int Turret_Code_FIRE();
extern int Turret_Code_IDLE();
extern int Turret_Construct();
extern int Turret_LinkEffect_Activate();
extern int Turret_LinkEffect_MakeVisible();
extern int Turret_Setup();
extern int Turret_Setup_DEATH();
#include "COMMON/CCOLLISIONSETUP_T.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include <stdint.h>
#include <stddef.h>
extern CCollisionInfo2_t g_primaryCollisionContext, g_secondaryCollisionContext;
extern CCollisionInfo2_t g_globalGameplayFlags, g_effectRenderDefaults;
u32 collisionProfiles[0x560 / 4];

CCollisionSetup_t g_collisionSetupTable[] = {
    {&collisionProfiles[298], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[234], 3953963, 5, 2, 2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[120], 3953961, 2, 2, 2, -2100.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[210], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[258], 3954473, 5, 2, 2, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[0], 3956009, 5, 2, 2, -69.1199951f, 0.0f, 0.0f, 0.0f, 0.0799999982f},
    {&collisionProfiles[128], 3953961, 5, 2, 2, 0.0f, 0.0f, 0.899999976f, 0.0f, 0.0f},
    {&g_globalGameplayFlags, 2905897, 5, 2, 2, -2303.99976f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[24], 3954473, 5, 2, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[96], 3953417, 5, 6, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[250], 3954473, 0, 0, 2, -2303.99976f, 0.0f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[218], 3953416, 5, 3, 2, -2303.99976f, 0.300000012f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[88], 3953416, 5, 3, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[306], 3952904, 5, 2, 2, 0.0f, 0.300000012f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[242], 3952905, 5, 2, 2, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[104], 3953417, 5, 6, 2, -2303.99976f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[314], 3952904, 5, 2, 2, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[330], 3424520, 0, 3, 3, -1235.48157f, 0.5f, 0.25f, 0.0f, 0.25f},
    {&g_effectRenderDefaults, 1114376, 1, 3, 3, -4941.92627f, 0.708333373f, 0.100000001f, 0.0f, 0.0f},
    {&g_secondaryCollisionContext, 3429129, 0, 3, 3, -1535.99988f, 0.600000024f, 1.0f, 0.0f, 0.0f},
    {&g_primaryCollisionContext, 3166473, 0, 3, 3, 0.0f, 0.600000024f, 1.0f, 0.0f, 0.0f},
    {&collisionProfiles[338], 16, 0, 0, 0, 0.0f, 0.300000012f, 0.699999988f, 0.0f, 0.0f},
    {&collisionProfiles[72], 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[48], 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[40], 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[16], 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[8], 114688, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[80], 2114568, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[32], 114688, 1, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[136], 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[112], 0, 0, 2, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[64], 3413256, 2, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[266], 1316104, 2, 2, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[322], 1053960, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {&collisionProfiles[226], 1070377, 5, 1, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0},
};
f32 g_fastHealthRegenerationTuning[2] = {
    3.0f, 68.2666702f,
};
f32 g_movementHealthRegenerationTuning[2] = {
    0.0666666701f, 0.25f,
};
uintptr_t g_turretDispatchTable[64] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, (uintptr_t)&collisionProfiles[322],
    (uintptr_t)Turret_Anim_ACTIVATE, 0x0, 0x5, 0x0, 0x1, 0x0,
    (uintptr_t)Turret_Code_ACTIVATE, (uintptr_t)&collisionProfiles[322], (uintptr_t)Turret_Anim_ACTIVATE, 0x3f800000, 0x5, 0x0,
    0x3e, 0x0, (uintptr_t)Turret_Code_IDLE, (uintptr_t)&collisionProfiles[322], 0x2f44, 0x3f800000,
    0x5, 0x0, 0x3f, 0x0, (uintptr_t)Turret_Code_FIRE, (uintptr_t)&collisionProfiles[322],
    0x2f4e, 0x3f800000, 0x5, 0x0, 0x40, (uintptr_t)Turret_Setup_DEATH,
    (uintptr_t)Turret_Code_DEATH, (uintptr_t)&collisionProfiles[322], 0x2f58, 0x3f800000, 0x5, 0x0,
    0xffffffff, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, (uintptr_t)Turret_Construct, (uintptr_t)Turret_Setup, 0x0, 0x0,
    (uintptr_t)Turret_LinkEffect_Activate, 0x0, (uintptr_t)Turret_LinkEffect_MakeVisible, 0x0,
};
uintptr_t g_actionMotionDispatchTable[67] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, (uintptr_t)Action_ClearBreakableState, 0x0, (uintptr_t)&collisionProfiles[266],
    (uintptr_t)Actionai_UpdateTriggerFlag, 0x3f800000, 0x0, 0x0, 0x1, (uintptr_t)Action_SetBreakableState,
    (uintptr_t)Action_UpdateBreakableProximity, (uintptr_t)&collisionProfiles[266], (uintptr_t)Actionai_UpdateHealthFlag, 0x3f800000, 0x0, 0x0,
    0x2, (uintptr_t)Actionai_SetDrawHandler, (uintptr_t)Actionai_ClearMotionFlags, (uintptr_t)&collisionProfiles[266], 0x0, 0x3f800000,
    0x0, 0x0, 0xffffffff, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, (uintptr_t)Actionai_InitBreakableMotion, (uintptr_t)Action_ActivateBreakableState,
    0x0, 0x0, (uintptr_t)Action_RequestStateOn, (uintptr_t)Actionai_EnableTrigger, (uintptr_t)Action_RequestStateOff, (uintptr_t)Actionai_DisableTrigger,
    (uintptr_t)Link_RequestOwnerTrack, (uintptr_t)Link_RequestGlobalTrack, (uintptr_t)Link_ClearActorFlagMask, 0x0, (uintptr_t)Link_PlayTriggerSoundCallback, (uintptr_t)Link_PlayTriggerSound,
    (uintptr_t)Link_DispatchTriggerAudio, (uintptr_t)Link_SelectTriggerMusic, (uintptr_t)Link_SetTriggerTrackCallback, (uintptr_t)Link_SetTriggerTrack, (uintptr_t)Link_ClearActorStateBit, 0x0,
    (uintptr_t)Link_SetActorStateBit, 0x0, (uintptr_t)Link_SetActorFlagMask, 0x0, 0x4, 0x4cccc,
    0x2,
};
uintptr_t g_actionEnterDispatchTable[40] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, (uintptr_t)Action_ActivateActorAndClearMotion, (uintptr_t)Action_UpdateBreakableHit, (uintptr_t)&collisionProfiles[338],
    0x5212, 0x3f800000, 0x0, 0x0, 0x1, (uintptr_t)Action_DeactivateBreakable,
    (uintptr_t)Action_ResolveBreakableHit, (uintptr_t)&collisionProfiles[338], 0x521c, 0x3f800000, 0x0, 0x0,
    0xffffffff, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, (uintptr_t)Action_SetEnterHandler, (uintptr_t)Action_ToggleActorState, 0x0, 0x0,
    (uintptr_t)Action_RequestInactiveState, (uintptr_t)Action_EnableTriggerActor, (uintptr_t)Action_RequestActiveState, (uintptr_t)Action_DisableTriggerActor,
};
uintptr_t g_damageDispatchTable[60] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, (uintptr_t)&collisionProfiles[266],
    (uintptr_t)DamageAI_GetActivationSound, 0x3f800000, 0x0, 0x0, 0x1, (uintptr_t)DamageAI_ActivateActor,
    (uintptr_t)DamageAI_ClearCollisionFlagsOnHit, (uintptr_t)&collisionProfiles[266], (uintptr_t)DamageAI_GetActivationMode, 0x3f800000, 0x0, 0x0,
    0x2, (uintptr_t)Device_RespondToActivation, (uintptr_t)Device_ClearCollisionFlagsOnHit, (uintptr_t)&collisionProfiles[266], (uintptr_t)DamageAI_GetDefinitionValue, 0x3f800000,
    0x0, 0x0, 0xffffffff, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, (uintptr_t)DamageAI_InitializeDispatch, (uintptr_t)DamageAI_RequestCurrentActorState,
    0x0, 0x0, (uintptr_t)Device_RequestAndSetActiveState, (uintptr_t)Device_EnableTriggerActor, (uintptr_t)Link_ClearActorStateBit, 0x0,
    (uintptr_t)Link_SetActorStateBit, 0x0, (uintptr_t)Link_ClearActorFlagMask, 0x0, (uintptr_t)Link_SetActorFlagMask, 0x0,
    (uintptr_t)Link_CaptureActorTransform, 0x0, (uintptr_t)Link_DeactivateActorState, 0x0, 0x420a3d70, 0x3fdd2f1c,
};
uintptr_t g_spawnActorDispatchTable[41] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, (uintptr_t)MovingAI_ChooseTriggerDelay, (uintptr_t)MovingAI_UpdateTriggerDelay, 0x0,
    0x52d0, 0x3f800000, 0x0, 0x400, 0x1, (uintptr_t)SpawnAI_DispatchSpawnChoice,
    (uintptr_t)MovingAI_RequestInactiveOnEvent, 0x0, 0x52da, 0x3f800000, 0x0, 0x400,
    0xffffffff, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, (uintptr_t)SpawnAI_InitializeActorDispatch, (uintptr_t)SpawnAI_InitializeActionDelay, 0x0, 0x0,
    (uintptr_t)MovingAI_SetActorStateActive, (uintptr_t)MovingAI_EnableTriggerActor, (uintptr_t)MovingAI_ClearActorStateActive, (uintptr_t)MovingAI_DisableTriggerActor, 0x41d70a3e,
};
uintptr_t g_movingMotionDispatchTable[44] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, (uintptr_t)MovingAI_DeviceHealthNoOp, (uintptr_t)&collisionProfiles[266],
    (uintptr_t)MovingAI_GetDeviceHealth, 0x3f800000, 0x0, 0x0, 0xffffffff, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    (uintptr_t)MovingAI_InitializeMotionDispatch, (uintptr_t)MovingAI_InitializeDeviceHealth, 0x0, 0x0, (uintptr_t)Triggered_StartTriggerAnimation, 0x0,
    (uintptr_t)Triggered_ClearCollisionAndActivate, (uintptr_t)Triggered_EnableTriggeredActorState, (uintptr_t)Triggered_DeactivateForSequence, (uintptr_t)Triggered_DisableTriggeredActorState, (uintptr_t)Link_RequestOwnerTrack, (uintptr_t)Link_RequestGlobalTrack,
    (uintptr_t)Link_PlayTriggerSoundCallback, (uintptr_t)Link_PlayTriggerSound, (uintptr_t)Link_DispatchTriggerAudio, (uintptr_t)Link_SelectTriggerMusic, (uintptr_t)Link_SetTriggerTrackCallback, (uintptr_t)Link_SetTriggerTrack,
    (uintptr_t)Triggered_SetPairedDefinitionBytes, 0x0,
};
uintptr_t g_triggeredMotionDispatchTable[84] = {
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, (uintptr_t)PlayerMatrix_ClearUnsupportedOpenFlag, (uintptr_t)PlayerMatrix_UpdateOpeningDelay, (uintptr_t)&collisionProfiles[64],
    (uintptr_t)Triggered_SelectMotionSound, 0x3f800000, 0x0, 0x400, 0x1, (uintptr_t)PlayerMatrix_DispatchOpenLinks,
    (uintptr_t)PlayerMatrix_AdvanceOpening, (uintptr_t)&collisionProfiles[64], (uintptr_t)Triggered_SelectMotionSound, 0x3f800000, 0x0, 0x0,
    0x2, (uintptr_t)PlayerMatrix_ClearUnsupportedCloseFlag, (uintptr_t)PlayerMatrix_UpdateClosingDelay, (uintptr_t)&collisionProfiles[64], (uintptr_t)Triggered_SelectMotionSound, 0x3f800000,
    0x0, 0x400, 0x3, (uintptr_t)PlayerMatrix_DispatchCloseLinks, (uintptr_t)PlayerMatrix_AdvanceClosing, (uintptr_t)&collisionProfiles[64],
    (uintptr_t)Triggered_SelectMotionSound, 0x3f800000, 0x0, 0x0, 0x4, 0x0,
    (uintptr_t)Triggered_AdvancePathMotion, (uintptr_t)&collisionProfiles[64], (uintptr_t)Triggered_SelectMotionSound, 0x3f800000, 0x0, 0x0,
    0xffffffff, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, (uintptr_t)Triggered_InitializeMotionState, (uintptr_t)Triggered_ResetMotionState, 0x0, 0x0,
    (uintptr_t)PlayerMatrix_RequestOpen, 0x0, (uintptr_t)PlayerMatrix_RequestClose, 0x0, (uintptr_t)PlayerMatrix_DeactivateMotion, (uintptr_t)PlayerMatrix_DisableEventActor,
    (uintptr_t)PlayerMatrix_ActivateMotion, (uintptr_t)PlayerMatrix_EnableEventActor, (uintptr_t)PlayerMatrix_EnableCollisionFlags, 0x0, (uintptr_t)PlayerMatrix_MarkOpenAndResetTimer, 0x0,
    (uintptr_t)PlayerMatrix_MarkCloseRequested, 0x0, (uintptr_t)PlayerMatrix_ClearCollisionBit, 0x0, (uintptr_t)Link_CaptureActorTransform, 0x0,
    (uintptr_t)Link_DeactivateActorState, 0x0, 0x3f9c61ab, 0x3f5f66f4, 0x3f060a93, 0x100,
};
struct { float motion[8]; short reserved, sound; } g_playerJumpMovementParameters[] = {
    {{10.2399998f, 30.7199993f, 13.4399996f, 10.2399998f, 35.8400002f, 13.4399996f, 0.0f, 0.0f}, 0, 0},
};
struct { float motion[8]; short reserved, sound; } g_playerRideMovementParameters[] = {
    {{4.6079998f, 34.5599976f, 1.72800016f, 2.76480007f, 20.7360001f, 1.03680015f, 0.0f, 0.0f}, 0, 0},
    {{2.88000011f, 21.5999985f, 1.08000004f, 1.72800016f, 12.960001f, 0.648000062f, 0.0f, 0.0f}, 0, 0},
};
struct { float motion[8]; short reserved, sound; } g_playerLeapMovementParameters[] = {
    {{10.2399998f, 30.7199993f, 13.4399996f, 10.2399998f, 35.8400002f, 13.4399996f, 0.0f, 0.0f}, 0, 0},
};
struct { float motion[8]; short reserved, sound; } g_playerGroundMovementParameters[] = {
    {{5.11999989f, 15.3599997f, 3.83999991f, 5.11999989f, 17.9200001f, 3.83999991f, 0.0f, 0.0f}, 0, 0},
};
f32 g_playerAirViewAngleParameters[6] = {
    0.25f, 0.899999976f, 0.600000024f, 0.300000012f, -1.57079649f, 1.57079649f,
};
f32 g_playerGroundViewAngleParameters[6] = {
    0.25f, 0.899999976f, 0.600000024f, 0.300000012f, -0.785398245f, 1.57079649f,
};
f32 g_playerRideViewAngleParameters[6] = {
    0.0f, 0.0f, 0.5f, 0.25f, -0.069813177f, 1.57079649f,
};
struct { float motion[8]; short reserved, sound; } g_playerClimbMovementParameters[] = {
    {{7.67999983f, 23.039999f, 5.75999975f, 7.67999983f, 26.8800011f, 5.75999975f, 10.2399998f, 0.768000007f}, 0, 1},
};
struct { float motion[8]; short reserved, sound; } g_playerSwimMovementParameters[] = {
    {{2.0480001f, 15.3599997f, 1.02400005f, 20.4799995f, 1.53600001f, 20.4799995f, 153.599991f, 102.399994f}, 0, 1},
};
f32 g_playerSwimViewAngleParameters[6] = {
    0.400000006f, 0.5f, 1.0f, 0.25f, -1.57079649f, 1.57079649f,
};
f32 g_playerFloatViewAngleParameters[6] = {
    0.200000003f, 0.25f, 0.5f, 0.125f, -1.57079649f, 1.57079649f,
};
struct { float motion[8]; short reserved, sound; } g_playerFloatMovementParameters[] = {
    {{1.02400005f, 7.67999983f, 0.512000024f, 10.2399998f, 0.768000007f, 10.2399998f, 76.7999954f, 51.1999969f}, 0, 0},
};
u32 g_textureFrameDefaultDisplayList[32] = {
    0xf5100000, 0x07000000, 0xf3000000, 0x0755c000,
    0xf5101000, 0x00014050, 0xf2000000, 0x0007c07c,
    0xf5100900, 0x01010441, 0xf2000000, 0x0103c03c,
    0xf5100540, 0x0200c832, 0xf2000000, 0x0201c01c,
    0xf5100350, 0x03008c23, 0xf2000000, 0x0300c00c,
    0xf5100354, 0x04005014, 0xf2000000, 0x04004004,
    0xf5100356, 0x05001405, 0xf2000000, 0x05000000,
    0xe3001001, 0x00000000, 0xdf000000, 0x00000000,
};
u32 g_textureFrameWrappedDisplayList[32] = {
    0xf5100000, 0x07000000, 0xf3000000, 0x0755c000,
    0xf5101000, 0x00054150, 0xf2000000, 0x0007c07c,
    0xf5100900, 0x01050541, 0xf2000000, 0x0103c03c,
    0xf5100540, 0x0204c932, 0xf2000000, 0x0201c01c,
    0xf5100350, 0x03048d23, 0xf2000000, 0x0300c00c,
    0xf5100354, 0x04045114, 0xf2000000, 0x04004004,
    0xf5100356, 0x05041505, 0xf2000000, 0x05000000,
    0xe3001001, 0x00000000, 0xdf000000, 0x00000000,
};
u32 g_textureFrameAlternateDisplayList[38] = {
    0xf5100000, 0x07000000, 0xf3000000, 0x0755c000,
    0xf5101000, 0x00017c5f, 0xf2000000, 0x0007c07c,
    0xf5101000, 0x01014050, 0xf2000000, 0x0107c07c,
    0xf5100900, 0x02010441, 0xf2000000, 0x0203c03c,
    0xf5100540, 0x0300c832, 0xf2000000, 0x0301c01c,
    0xf5100350, 0x04008c23, 0xf2000000, 0x0400c00c,
    0xf5100354, 0x05005014, 0xf2000000, 0x05004004,
    0xf5100356, 0x06001405, 0xf2000000, 0x06000000,
    0xe3000d01, 0x00040000, 0xe3001001, 0x00000000,
    0xdf000000, 0x00000000,
};
u32 g_textureFramePaletteDisplayList[38] = {
    0xf5100000, 0x07000000, 0xf3000000, 0x0755c000,
    0xf5101000, 0x0001785e, 0xf2000000, 0x0007c07c,
    0xf5101000, 0x01014050, 0xf2000000, 0x0107c07c,
    0xf5100900, 0x02010441, 0xf2000000, 0x0203c03c,
    0xf5100540, 0x0300c832, 0xf2000000, 0x0301c01c,
    0xf5100350, 0x04008c23, 0xf2000000, 0x0400c00c,
    0xf5100354, 0x05005014, 0xf2000000, 0x05004004,
    0xf5100356, 0x06001405, 0xf2000000, 0x06000000,
    0xe3000d01, 0x00040000, 0xe3001001, 0x00000000,
    0xdf000000, 0x00000000,
};
u32 g_geometryDefaultMaterialDisplayList[34] = {
    0xe3001001, 0x00000000, 0xd7000002, 0x80008000,
    0xd9f9fbff, 0x00000000, 0xd9ffffff, 0x00210004,
    0xfcff97ff, 0xfffffe38, 0xe200001c, 0xc8104b50,
    0xdb040004, 0x00000001, 0xdb04000c, 0x00000001,
    0xdb040014, 0x0000ffff, 0xdb04001c, 0x0000ffff,
    0x01004008, 0x801469a0, 0x06000204, 0x00040600,
    0xdb040004, 0x00000005, 0xdb04000c, 0x00000005,
    0xdb040014, 0x0000fffb, 0xdb04001c, 0x0000fffb,
    0xdf000000, 0x00000000,
};
u32 g_geometryAlternateMaterialDisplayList[36] = {
    0xe3001001, 0x00000000, 0xd7ff0002, 0x80008000,
    0xd9f9fbff, 0x00000000, 0xd9ffffff, 0x00210004,
    0xfcff97ff, 0xfffffe38, 0xe200001c, 0xc8104e50,
    0xdb040004, 0x00000001, 0xdb04000c, 0x00000001,
    0xdb040014, 0x0000ffff, 0xdb04001c, 0x0000ffff,
    0x01004008, 0x801469a0, 0x06000204, 0x00040600,
    0xdb040004, 0x00000005, 0xdb04000c, 0x00000005,
    0xdb040014, 0x0000fffb, 0xdb04001c, 0x0000fffb,
    0xdf000000, 0x00000000, 0x3f169cfb, 0x3f162965,
};
ResidentEventHandlerEntry g_numericWidgetEventTable[] = {
    {3591, 30000, Widget_SetLinkedCommand100},
    {15, 30000, Widget_SetLinkedCommand200},
    {16, 30000, Widget_SetLinkedCommand100WithSound},
    {8, 30000, Widget_HandleNumericIncrement},
    {7, 30000, Widget_HandleNumericDecrement},
    {3587, 30000, Widget_FreeNumericWidget},
    {11, 30000, Widget_CancelSelectionRepeat},
    {3592, 30000, TickSelectionRepeat},
    {0},
};
u32 g_particleQuadRenderSetup[46] = {
    0xe3001001, 0x00000000, 0xd7000002, 0x80008000,
    0xd9f9fbff, 0x00000000, 0xd9ffffff, 0x00210004,
    0xfcff97ff, 0xfffffe38, 0xe200001c, 0xc8104b50,
    0xdb040004, 0x00000001, 0xdb04000c, 0x00000001,
    0xdb040014, 0x0000ffff, 0xdb04001c, 0x0000ffff,
    0x01004008, 0x801469a0, 0xdf000000, 0x00000000,
    0xe3001001, 0x00000000, 0xd7ff0002, 0x80008000,
    0xd9f9fbff, 0x00000000, 0xd9ffffff, 0x00210004,
    0xfcff97ff, 0xfffffe38, 0xe200001c, 0xc8104e50,
    0xdb040004, 0x00000001, 0xdb04000c, 0x00000001,
    0xdb040014, 0x0000ffff, 0xdb04001c, 0x0000ffff,
    0xdf000000, 0x00000000,
};
u32 g_particleQuadRenderRestoreList[24] = {
    0xe3001001, 0x00000000, 0xd7000002, 0x80008000,
    0xd9f9fbff, 0x00000000, 0xd9ffffff, 0x00210004,
    0xfcff97ff, 0xfffdfe38, 0xe200001c, 0xc8104b50,
    0xdb040004, 0x00000001, 0xdb04000c, 0x00000001,
    0xdb040014, 0x0000ffff, 0xdb04001c, 0x0000ffff,
    0x01004008, 0x801469a0, 0xdf000000, 0x00000000,
};
ResidentEventHandlerEntry g_typedWidgetEventTable[] = {
    {5, 30000, Node_SelectPreviousGridRow},
    {6, 30000, Node_SelectNextGridRow},
    {7, 30000, Node_SelectPreviousGridColumn},
    {8, 30000, Node_SelectNextGridColumn},
    {3587, 30000, Node_DestroyGridList},
    {0},
};
ResidentEventHandlerEntry g_frameAnimationEventTable[] = {
    {3587, 30000, SmpFrameAnim_DestroyController},
    {3592, 30000, SmpFrameAnim_UpdateFrameSequence},
    {0},
};
ResidentEventHandlerEntry g_flickerWidgetEventTable[] = {
    {3587, 30000, SmpFlicker_DestroyController},
    {3592, 30000, SmpFlicker_UpdateFlicker},
    {0},
};
ResidentEventHandlerEntry g_sliderTransitionEventTable[] = {
    {3587, 30000, SmpSlider_DestroyController},
    {3592, 30000, Smp_UpdateFadeProgress},
    {0},
};
ResidentEventHandlerEntry g_sliderWidgetEventTable[] = {
    {3591, 30000, SmpSlider_DimSliderItems},
    {15, 30000, SmpSlider_HighlightSliderItems},
    {16, 30000, SmpList_ResetEntryCommands},
    {8, 30000, SmpList_HandleIncrementInput},
    {7, 30000, SmpList_HandleDecrementInput},
    {3587, 30000, SmpList_DestroyController},
    {11, 30000, SmpList_HandleStopEvent},
    {3592, 30000, SmpList_UpdateSliderMotion},
    {0},
};
ResidentEventHandlerEntry g_listButtonEventTable[] = {
    {3591, 30000, SmpButton_DimListItems},
    {15, 30000, SmpButton_HighlightListItems},
    {16, 30000, SmpButton_DimListItemsWithSound},
    {8, 30000, SmpButton_SelectNextListEntry},
    {7, 30000, SmpButton_SelectPreviousListEntry},
    {3587, 30000, SmpButton_DestroyListController},
    {0},
};
ResidentEventHandlerEntry g_buttonWidgetEventTable[] = {
    {3591, 30000, SmpButton_DimButtonItems},
    {15, 30000, SmpButton_HighlightButtonItems},
    {16, 30000, SmpButton_DimButtonItemsWithSound},
    {3587, 30000, SmpButton_DestroyButtonController},
    {0},
};
ResidentEventHandlerEntry g_overlaySlotEventTable[] = {
    {3591, 30000, SmpOverlay_ReturnUnhandledEvent},
    {3587, 30000, SmpOverlay_FreeEventObject},
    {3592, 30000, SmpOverlay_SetListWidgetFlag40},
    {7, 30000, SmpOverlay_FollowSlotTarget34},
    {5, 30000, SmpOverlay_FollowSlotTarget2c},
    {8, 30000, SmpOverlay_FollowSlotTarget38},
    {6, 30000, SmpOverlay_FollowSlotTarget30},
    {1, 30000, SmpOverlay_ForwardSlotEvent},
    {0},
};
f32 k_lensFlareRadii[7] = {
    16.0f, 16.0f, 24.0f, 32.0f, 16.0f, 32.0f, 48.0f,
};
s32 k_lensFlareAlphas[7] = {
    24, 24, 24, 24, 24, 24, 24,
};
s32 k_lensFlareColors[21] = {
    255, 150, 150, 255, 255, 150, 150, 255,
    150, 150, 255, 255, 150, 150, 255, 200,
    150, 255, 255, 150, 255,
};
f32 g_actorMatrixWobbleSamples[121] = {
    -0.0176609997f, 0.511799991f, 0.613300025f, 0.725700021f, 0.810899973f, 0.837000012f, 0.739799976f, 0.609300017f,
    0.407700002f, 0.216900006f, 0.0785000026f, 0.0395000018f, 0.0f, 0.0496999994f, 0.149499997f, 0.289700001f,
    0.407999992f, 0.586399972f, 0.782999992f, 0.940599978f, 0.986899972f, 1.0f, 0.933799982f, 0.795700014f,
    0.659799993f, 0.574500024f, 0.508899987f, 0.442400008f, 0.348500013f, 0.272399992f, 0.232500002f, 0.248699993f,
    0.34709999f, 0.494500011f, 0.642400026f, 0.766900003f, 0.789499998f, 0.701799989f, 0.610499978f, 0.479799986f,
    0.310600013f, 0.219799995f, 0.2245f, 0.240899995f, 0.306300014f, 0.433099985f, 0.555100024f, 0.621100008f,
    0.663299978f, 0.676800013f, 0.639900029f, 0.575600028f, 0.4991f, 0.435799986f, 0.351000011f, 0.312299997f,
    0.2456f, 0.239399999f, 0.234999999f, 0.323199987f, 0.412f, 0.551599979f, 0.649100006f, 0.753300011f,
    0.743200004f, 0.724699974f, 0.670899987f, 0.610400021f, 0.511200011f, 0.453799993f, 0.336899996f, 0.265100002f,
    0.229599997f, 0.254799992f, 0.340700001f, 0.477800012f, 0.577499986f, 0.662599981f, 0.724900007f, 0.694800019f,
    0.638700008f, 0.567900002f, 0.479200006f, 0.327399999f, 0.200800002f, 0.128800005f, 0.120399997f, 0.128700003f,
    0.211700007f, 0.380899996f, 0.498600006f, 0.562600017f, 0.630800009f, 0.709399998f, 0.65109998f, 0.587899983f,
    0.524999976f, 0.431400001f, 0.270000011f, 0.167199999f, 0.115699999f, 0.124499999f, 0.177100003f, 0.28490001f,
    0.4542f, 0.586600006f, 0.645200014f, 0.686800003f, 0.707700014f, 0.63410002f, 0.542299986f, 0.474400014f,
    0.388700008f, 0.293799996f, 0.268000007f, 0.296499997f, 0.331800014f, 0.390199989f, 0.47209999f, 0.521700025f,
    0.555299997f,
};
f32 g_playerRideBaseOffset[3] = {
    0.159999996f, 0.159999996f, 0.159999996f,
};
s8 g_geometryMaterialLightDirection[3] = {
    0, 0, 0,
};
u8 g_playerModeLightPatternUsRev1[8] = {
    3, 255, 0, 64, 15, 250, 255, 255,
};
u8 g_geometryMaterialIntensityTexture[256] = {
    17, 0, 3, 84, 104, 117, 119, 55,
    101, 84, 85, 50, 52, 88, 150, 104,
    17, 18, 37, 136, 136, 135, 103, 136,
    101, 102, 118, 50, 104, 118, 102, 140,
    17, 71, 86, 118, 86, 103, 102, 102,
    84, 102, 70, 118, 120, 118, 87, 155,
    20, 120, 116, 33, 52, 69, 85, 66,
    35, 83, 19, 120, 84, 84, 54, 121,
    24, 152, 117, 33, 70, 67, 51, 50,
    19, 66, 1, 87, 101, 82, 4, 88,
    3, 118, 103, 101, 84, 50, 52, 85,
    51, 68, 52, 102, 102, 117, 35, 88,
    2, 133, 55, 102, 82, 36, 87, 119,
    84, 53, 103, 101, 68, 84, 34, 72,
    88, 184, 101, 68, 34, 35, 85, 85,
    69, 69, 103, 117, 67, 37, 100, 88,
    187, 170, 149, 70, 66, 35, 34, 35,
    51, 69, 50, 52, 50, 56, 153, 121,
    136, 136, 168, 136, 100, 68, 67, 52,
    67, 50, 1, 50, 0, 71, 136, 139,
    135, 122, 186, 135, 101, 103, 118, 85,
    67, 1, 54, 116, 68, 102, 86, 122,
    137, 154, 152, 135, 117, 86, 84, 50,
    17, 18, 85, 84, 69, 116, 52, 86,
    203, 153, 135, 102, 84, 69, 83, 33,
    34, 68, 51, 69, 120, 132, 69, 85,
    218, 152, 85, 68, 51, 52, 50, 34,
    35, 51, 52, 87, 153, 100, 69, 85,
    185, 152, 83, 68, 51, 50, 34, 34,
    50, 51, 68, 70, 119, 117, 68, 85,
    169, 152, 86, 119, 84, 67, 51, 35,
    34, 34, 35, 70, 120, 150, 84, 69,
};
float k_damageEffectFirstScale = 10.2399998f;
unsigned char g_primitiveAlphaOverride;
Shared_ParticleLighting g_defaultParticleLighting = {{56,56,56},0,{56,56,56},0,{255,255,255},0,{255,255,255},0,{-42,30,-36}};
#include "COMMON/PLAYER_ACTION_STATE.H"
struct ActionState g_playerSpecialAnimationTable[] = {
    {Player_ZeroBodyVelocity, Player_UpdateFlyMode, &collisionProfiles[338], {0, 1, 131072}},
    {NULL, Player_UpdateFlyMode, &collisionProfiles[338], {0, 1, 131072}},
    {Player_StartMovingOnStickInput, Player_UpdateStandingState, &collisionProfiles[298], {0, 24100, 131072}},
    {Player_EmptyHandlerAfterStartMovingOnStickInput_de, Playerai_UpdateWalkingMovement, &collisionProfiles[298], {0, 24105, 196608}},
    {Player_EmptyHandlerBeforeUpdateGroundMoveState_de, Player_UpdateGroundMoveState, &collisionProfiles[298], {0, 2660, 196608}},
    {Player_BeginJump, Player_UpdateJumpAscent, &collisionProfiles[120], {2048, 24109, 131072}},
    {NULL, Player_UpdateJumpAirMotion, &collisionProfiles[120], {2048, 24109, 131072}},
    {Player_BeginLateralLeap, Player_UpdateLateralLeap, &collisionProfiles[298], {0, 24109, 131072}},
    {NULL, Player_UpdateLeapMotion, &collisionProfiles[298], {0, 24109, 131072}},
    {Player_ClearGlobalFlagBit, Player_UpdateWadingState, &g_globalGameplayFlags, {128, 2210, 131072}},
    {Player_ClearGlobalFlagBit, Player_UpdateWadingState, &g_globalGameplayFlags, {128, 2210, 196608}},
    {Player_AbsorbImpact, Player_UpdateFloatingState, &collisionProfiles[0], {64, 2210, 131072}},
    {Player_AbsorbImpact, Player_UpdateFloatingState, &collisionProfiles[0], {64, 2210, 196608}},
    {Player_DampMotion, Player_UpdateFloatPose, &collisionProfiles[128], {0, 24105, 131072}},
    {Player_DampMotion, Player_UpdateFloatPose, &collisionProfiles[128], {0, 24105, 131072}},
    {Player_ResetMovementInput, Player_UpdateSwimmingState, &collisionProfiles[234], {256, 24104, 131072}},
    {Player_ResetObjectVelocity, Player_EmptyHandlerAfterResetObjectVelocity_de, &collisionProfiles[298], {524288, 24100, 131072}},
    {Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de, Player_AimPreviousPositionAtReset, &collisionProfiles[338], {1048576, 24100, 131072}},
    {Playerai_ResetPlayerAfterDeath, Player_EmptyHandlerAfterAimPreviousPositionAtReset_de, &collisionProfiles[210], {0, 0, 65536}},
    {Player_ResetStunAndReleaseHandles, NULL, &collisionProfiles[266], {0, 0, 65536}},
    {Player_ResetStunFlags, Player_EmptyHandlerAfterResetStunFlags_de, &collisionProfiles[266], {0, 0, 65536}},
    {Playerai_BeginRoundEndWait, Playerai_UpdateRoundEndWait, &collisionProfiles[266], {0, 0, 65536}},
    {Playerai_StartSequenceTen, Playerai_UpdateSequence50Wait, &collisionProfiles[210], {0, 7000, 65536}},
    {Playerai_StartSequence30, Playerai_UpdateSequence40Wait, &collisionProfiles[210], {0, 7100, 65536}},
    {Playerai_StartSequence70, Playerai_UpdateSequence60Wait, &collisionProfiles[210], {0, 7101, 65536}},
    {Playerai_StartSequence11, Playerai_UpdateSequence12Wait, &collisionProfiles[210], {0, 7200, 65536}},
    {Playerai_StartPlayerSequence60, Playerai_UpdateSequence60RunEndPose, &collisionProfiles[210], {0, 7201, 65536}},
    {Playerai_StartSequence40, Playerai_UpdateSequence11Wait, &collisionProfiles[210], {0, 7400, 65536}},
    {Playerai_StartSequence12, Playerai_UpdateSequence13Wait, &collisionProfiles[210], {0, 7005, 65536}},
    {Playerai_StartSequence13, Playerai_UpdateSequence14Wait, &collisionProfiles[210], {0, 7500, 65536}},
    {Playerai_StartSequence14, Playerai_UpdateSequence15Wait, &collisionProfiles[210], {0, 7505, 65536}},
    {Playerai_StartSequence50, Playerai_UpdateSequence30Wait, &collisionProfiles[258], {0, 7020, 65536}},
    {Playerai_StartSequence20, Playerai_UpdateSequence70Wait, &collisionProfiles[258], {0, 7010, 65536}},
    {Playerai_StartSequence15, Playerai_UpdateSequence20Wait, &collisionProfiles[210], {0, 7011, 65536}},
    {Playerai_RequestTrackFifty, NULL, &collisionProfiles[210], {0, 0, 65536}},
    {Playerai_InitializeActorModelEffect, Playerai_UpdateTravelSequence, &collisionProfiles[128], {0, 24109, 65536}},
    {Playerai_ClearPlayerWeaponLock, Playerai_EnterMovingSequenceState, &collisionProfiles[24], {32768, 24105, 131072}},
    {Playerai_ResetPlayerWeaponLock, Playerai_EnterStoppedSequenceState, &collisionProfiles[24], {32768, 24105, 196608}},
    {Playerai_OffsetActorForState15, Playerai_UpdateHazardDamage, &collisionProfiles[298], {0, 9200, 131072}},
    {Playerai_NoopRoundEndWaitFirst_de, Playerai_UpdateTargetFacing, &collisionProfiles[298], {0, 24100, 131072}},
    {Playerai_NoopRoundEndWaitSecond_de, Playerai_UpdateRoundEndViewAngles, &collisionProfiles[298], {0, 24100, 131072}},
    {Playerai_NoopRoundEndViewAngles_de, Playerai_UpdateShortSequenceWait, &collisionProfiles[298], {0, 7043, 131072}},
    {Playerai_StartPlayerSequence72, Playerai_UpdateSequence72RunEndPose, &collisionProfiles[210], {0, 7044, 65536}},
    {Playerai_StartPlayerSequence73, Playerai_UpdateSequence73RunEndPose, &collisionProfiles[210], {0, 7045, 65536}},
    {Playerai_StartPlayerSequence74, Playerai_UpdateSequence74RunEndPose, &collisionProfiles[210], {0, 7046, 65536}},
    {Playerai_NoopShortSequenceWaitFirst_de, Playerai_NoopShortSequenceWaitSecond_de, &collisionProfiles[298], {0, 23300, 131072}},
    {Playerai_SetRunEndFlag, Playerai_UpdateRunEndTransition, &collisionProfiles[298], {0, 23301, 131072}},
};
struct WeaponAction { short action; char reserved[22]; };
struct WeaponAction g_weaponActionRecords[] = {
    {2},
    {2},
    {2},
    {3},
    {3},
    {2},
    {2},
    {2},
    {2},
    {2},
    {3},
    {2},
    {3},
    {2},
    {2},
    {2},
    {2},
    {2},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {1},
    {2},
    {3},
    {2},
    {2},
    {2},
    {1},
    {1},
    {1},
    {1},
    {2},
    {2},
};
void * g_backdropTextLines[] = {
    (void *)&(char *){"EXPANSION PAK FOUND"},
};
void * g_weaponIndexedValueTable[] = {
    (void *)&(char *){"bullet"},
    (void *)&(char *){"energy round"},
    (void *)&(char *){"explosive round"},
    (void *)&(char *){"cerebral bore"},
    (void *)&(char *){"pfm mine"},
    (void *)&(char *){"sentry turret"},
    (void *)&(char *){"iron claw"},
};
u16 g_equipmentPrimaryWidgetIds[152] = {
    290, 0, 289, 0, 288, 0, 287, 0,
    286, 0, 222, 0, 224, 0, 226, 0,
    228, 0, 230, 0, 232, 0, 247, 0,
    307, 0, 273, 0, 274, 0, 275, 0,
    276, 0, 277, 0, 278, 0, 296, 0,
    297, 0, 298, 0, 299, 0, 300, 0,
    251, 0, 253, 0, 255, 0, 257, 0,
    259, 0, 261, 0, 207, 0, 308, 0,
    240, 0, 241, 0, 242, 0, 243, 0,
    244, 0, 245, 0, 305, 0, 304, 0,
    303, 0, 302, 0, 301, 0, 211, 0,
    213, 0, 215, 0, 217, 0, 219, 0,
    221, 0, 249, 0, 309, 0, 279, 0,
    280, 0, 281, 0, 282, 0, 283, 0,
    284, 0, 291, 0, 292, 0, 293, 0,
    294, 0, 295, 0, 262, 0, 264, 0,
    266, 0, 268, 0, 270, 0, 272, 0,
    152, 0, 5015, 0, 10, 32781, 28956, 0,
    173, 0, 5014, 0, 12, 32781, 28964, 0,
};
u16 g_equipmentSecondaryWidgetIds[152] = {
    222, 0, 224, 0, 226, 0, 228, 0,
    230, 0, 232, 0, 247, 0, 307, 0,
    273, 0, 274, 0, 275, 0, 276, 0,
    277, 0, 278, 0, 296, 0, 297, 0,
    298, 0, 299, 0, 300, 0, 251, 0,
    253, 0, 255, 0, 257, 0, 259, 0,
    261, 0, 207, 0, 308, 0, 240, 0,
    241, 0, 242, 0, 243, 0, 244, 0,
    245, 0, 305, 0, 304, 0, 303, 0,
    302, 0, 301, 0, 211, 0, 213, 0,
    215, 0, 217, 0, 219, 0, 221, 0,
    249, 0, 309, 0, 279, 0, 280, 0,
    281, 0, 282, 0, 283, 0, 284, 0,
    291, 0, 292, 0, 293, 0, 294, 0,
    295, 0, 262, 0, 264, 0, 266, 0,
    268, 0, 270, 0, 272, 0, 152, 0,
    5015, 0, 10, 32781, 28956, 0, 173, 0,
    5014, 0, 12, 32781, 28964, 0, 175, 0,
    5037, 0, 11, 32781, 28960, 0, 179, 0,
};
u32 g_frontendKeyEntries[476] = {
    0x00000092, 0x00000000, 0x00000023, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000,
    0x43480000, 0x43200000, 0x43480000, 0x42200000, 0xc2700000, 0xc2c80000, 0xc2200000, 0xc2700000,
    0xc2c80000, 0x41e80000, 0xc2be0000, 0xc28c0000, 0xc1e80000, 0xc2be0000, 0xc28c0000, 0x00000000,
    0x00000000, 0xffffffec, 0xffffffec, 0x800d7334, 0x00000086, 0x00000001, 0x00000016, 0x3de147ae,
    0x3de147ae, 0x3de147ae, 0x3de147ae, 0x43200000, 0x43480000, 0x43200000, 0x43520000, 0x42240000,
    0xc2140000, 0xc2c80000, 0xc2180000, 0xc2140000, 0xc2c80000, 0x42080000, 0xc2940000, 0xc2a00000,
    0xc1f00000, 0xc2940000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7338,
    0x00000091, 0x00000002, 0x0000001d, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000,
    0x43430000, 0x43200000, 0x43430000, 0x42200000, 0xc2540000, 0xc2c80000, 0xc2200000, 0xc2540000,
    0xc2c80000, 0x42000000, 0xc2b60000, 0xc2a00000, 0xc20c0000, 0xc2b60000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d733c, 0x00000084, 0x00000003, 0x0000001a, 0x3d851eb8,
    0x3d851eb8, 0x3d851eb8, 0x3d851eb8, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x421c0000,
    0xc20c0000, 0xc2c80000, 0xc21c0000, 0xc20c0000, 0xc2c80000, 0x42000000, 0xc2900000, 0xc2a00000,
    0xc2000000, 0xc2900000, 0xc2a00000, 0x00000014, 0x00000014, 0x00000000, 0x00000000, 0x800d7340,
    0x00000087, 0x00000004, 0x00000014, 0x3d6147ae, 0x3d6147ae, 0x3d6147ae, 0x3d6147ae, 0x431b0000,
    0x43480000, 0x43200000, 0x43480000, 0x42200000, 0xc20c0000, 0xc2c80000, 0xc2200000, 0xc20c0000,
    0xc2c80000, 0x41f00000, 0xc2900000, 0xc2a00000, 0xc2040000, 0xc2900000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7344, 0x0000008c, 0x00000005, 0x00000020, 0x3e2e147b,
    0x3e2e147b, 0x3e2e147b, 0x3e2e147b, 0x43340000, 0x435c0000, 0x43340000, 0x435c0000, 0x42240000,
    0xc29e0000, 0xc2c80000, 0xc21c0000, 0xc29e0000, 0xc2c80000, 0x42200000, 0xc2e60000, 0xc28c0000,
    0xc1880000, 0xc2e60000, 0xc28c0000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7348,
    0x0000008e, 0x00000006, 0x00000017, 0x3da3d70a, 0x3da3d70a, 0x3da3d70a, 0x3da3d70a, 0x43200000,
    0x43480000, 0x43200000, 0x43480000, 0x42280000, 0xc2340000, 0xc2c80000, 0xc2180000, 0xc2340000,
    0xc2c80000, 0x42180000, 0xc2a20000, 0xc2b00000, 0xc2040000, 0xc2a20000, 0xc2b00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d734c, 0x0000008d, 0x00000007, 0x0000001b, 0x3d851eb8,
    0x3d851eb8, 0x3d851eb8, 0x3d851eb8, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x42200000,
    0xc2100000, 0xc2c80000, 0xc2200000, 0xc2100000, 0xc2c80000, 0x42040000, 0xc28e0000, 0xc2a00000,
    0xc2040000, 0xc28e0000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7350,
    0x00000089, 0x00000008, 0x00000019, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x43200000,
    0x43480000, 0x43200000, 0x43480000, 0x421c0000, 0xc2680000, 0xc2c80000, 0xc2240000, 0xc2680000,
    0xc2c80000, 0x42000000, 0xc2be0000, 0xc2a00000, 0xc2080000, 0xc2be0000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7354, 0x00000082, 0x00000009, 0x00000018, 0x3d75c28f,
    0x3d75c28f, 0x3d75c28f, 0x3d75c28f, 0x43200000, 0x434d0000, 0x43200000, 0x434d0000, 0x421c0000,
    0xc1a00000, 0xc2c80000, 0xc2240000, 0xc1a00000, 0xc2c80000, 0x41f80000, 0xc25c0000, 0xc2a00000,
    0xc2040000, 0xc25c0000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7358,
    0x00000090, 0x0000000a, 0x0000001c, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x43480000,
    0x43750000, 0x43480000, 0x43750000, 0x42200000, 0xc2700000, 0xc2c80000, 0xc2200000, 0xc2700000,
    0xc2c80000, 0x422c0000, 0xc2be0000, 0xc2a00000, 0xc1a80000, 0xc2be0000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff6, 0xfffffff6, 0x800d735c, 0x00000088, 0x0000000b, 0x00000021, 0x3e570a3d,
    0x3e570a3d, 0x3e570a3d, 0x3e570a3d, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x42280000,
    0xc2780000, 0xc2c80000, 0xc2240000, 0xc2780000, 0xc2c80000, 0x42100000, 0xc2ce0000, 0xc2a00000,
    0xc2100000, 0xc2ce0000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7360,
    0x0000008a, 0x0000000c, 0x00000022, 0x3e428f5c, 0x3e428f5c, 0x3e428f5c, 0x3e428f5c, 0x435c0000,
    0x43820000, 0x435c0000, 0x43820000, 0x42340000, 0xc2680000, 0xc2c80000, 0xc2080000, 0xc2700000,
    0xc2c80000, 0x42540000, 0xc2c20000, 0xc2a00000, 0xc1500000, 0xc2c20000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff6, 0xfffffff6, 0x800d7364, 0x0000008f, 0x0000000d, 0x0000001f, 0x3e0f5c29,
    0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x435c0000, 0x43870000, 0x435c0000, 0x43898000, 0x42400000,
    0xc25c0000, 0xc2c80000, 0xc2040000, 0xc2680000, 0xc2c80000, 0x42580000, 0xc2b80000, 0xc2a00000,
    0xc1300000, 0xc2b60000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff6, 0xfffffff6, 0x800d7368,
    0x00000080, 0x0000000e, 0x00000015, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000,
    0x43480000, 0x43200000, 0x43480000, 0x42200000, 0xc2680000, 0xc2c80000, 0xc2240000, 0xc2680000,
    0xc2c80000, 0x42000000, 0xc2c00000, 0xc2a00000, 0xc2040000, 0xc2c00000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d736c, 0x0000008b, 0x00000011, 0x0000001e, 0x3dae147b,
    0x3dae147b, 0x3dae147b, 0x3dae147b, 0x430f0000, 0x43570000, 0x430f0000, 0x43570000, 0x42340000,
    0xc2100000, 0xc2c80000, 0xc2600000, 0xc2080000, 0xc2c80000, 0x42140000, 0xc28e0000, 0xc2b40000,
    0xc2400000, 0xc28e0000, 0xc2b40000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7370,
    0x00000085, 0x00000012, 0x00000024, 0x3db851ec, 0x3db851ec, 0x3db851ec, 0x3db851ec, 0x432a0000,
    0x43520000, 0x432a0000, 0x43520000, 0x42200000, 0x40000000, 0xc2c80000, 0xc2200000, 0x40000000,
    0xc2c80000, 0x42000000, 0xc2040000, 0xc2a00000, 0xc1f80000, 0xc2040000, 0xc2a00000, 0x00000000,
    0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7374,
};
u32 g_characterPortraitRecords[476] = {
    0x00000023, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000, 0x43480000, 0x43200000,
    0x43480000, 0x42200000, 0xc2700000, 0xc2c80000, 0xc2200000, 0xc2700000, 0xc2c80000, 0x41e80000,
    0xc2be0000, 0xc28c0000, 0xc1e80000, 0xc2be0000, 0xc28c0000, 0x00000000, 0x00000000, 0xffffffec,
    0xffffffec, 0x800d7334, 0x00000086, 0x00000001, 0x00000016, 0x3de147ae, 0x3de147ae, 0x3de147ae,
    0x3de147ae, 0x43200000, 0x43480000, 0x43200000, 0x43520000, 0x42240000, 0xc2140000, 0xc2c80000,
    0xc2180000, 0xc2140000, 0xc2c80000, 0x42080000, 0xc2940000, 0xc2a00000, 0xc1f00000, 0xc2940000,
    0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7338, 0x00000091, 0x00000002,
    0x0000001d, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000, 0x43430000, 0x43200000,
    0x43430000, 0x42200000, 0xc2540000, 0xc2c80000, 0xc2200000, 0xc2540000, 0xc2c80000, 0x42000000,
    0xc2b60000, 0xc2a00000, 0xc20c0000, 0xc2b60000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d733c, 0x00000084, 0x00000003, 0x0000001a, 0x3d851eb8, 0x3d851eb8, 0x3d851eb8,
    0x3d851eb8, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x421c0000, 0xc20c0000, 0xc2c80000,
    0xc21c0000, 0xc20c0000, 0xc2c80000, 0x42000000, 0xc2900000, 0xc2a00000, 0xc2000000, 0xc2900000,
    0xc2a00000, 0x00000014, 0x00000014, 0x00000000, 0x00000000, 0x800d7340, 0x00000087, 0x00000004,
    0x00000014, 0x3d6147ae, 0x3d6147ae, 0x3d6147ae, 0x3d6147ae, 0x431b0000, 0x43480000, 0x43200000,
    0x43480000, 0x42200000, 0xc20c0000, 0xc2c80000, 0xc2200000, 0xc20c0000, 0xc2c80000, 0x41f00000,
    0xc2900000, 0xc2a00000, 0xc2040000, 0xc2900000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d7344, 0x0000008c, 0x00000005, 0x00000020, 0x3e2e147b, 0x3e2e147b, 0x3e2e147b,
    0x3e2e147b, 0x43340000, 0x435c0000, 0x43340000, 0x435c0000, 0x42240000, 0xc29e0000, 0xc2c80000,
    0xc21c0000, 0xc29e0000, 0xc2c80000, 0x42200000, 0xc2e60000, 0xc28c0000, 0xc1880000, 0xc2e60000,
    0xc28c0000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7348, 0x0000008e, 0x00000006,
    0x00000017, 0x3da3d70a, 0x3da3d70a, 0x3da3d70a, 0x3da3d70a, 0x43200000, 0x43480000, 0x43200000,
    0x43480000, 0x42280000, 0xc2340000, 0xc2c80000, 0xc2180000, 0xc2340000, 0xc2c80000, 0x42180000,
    0xc2a20000, 0xc2b00000, 0xc2040000, 0xc2a20000, 0xc2b00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d734c, 0x0000008d, 0x00000007, 0x0000001b, 0x3d851eb8, 0x3d851eb8, 0x3d851eb8,
    0x3d851eb8, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x42200000, 0xc2100000, 0xc2c80000,
    0xc2200000, 0xc2100000, 0xc2c80000, 0x42040000, 0xc28e0000, 0xc2a00000, 0xc2040000, 0xc28e0000,
    0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7350, 0x00000089, 0x00000008,
    0x00000019, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x43200000, 0x43480000, 0x43200000,
    0x43480000, 0x421c0000, 0xc2680000, 0xc2c80000, 0xc2240000, 0xc2680000, 0xc2c80000, 0x42000000,
    0xc2be0000, 0xc2a00000, 0xc2080000, 0xc2be0000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d7354, 0x00000082, 0x00000009, 0x00000018, 0x3d75c28f, 0x3d75c28f, 0x3d75c28f,
    0x3d75c28f, 0x43200000, 0x434d0000, 0x43200000, 0x434d0000, 0x421c0000, 0xc1a00000, 0xc2c80000,
    0xc2240000, 0xc1a00000, 0xc2c80000, 0x41f80000, 0xc25c0000, 0xc2a00000, 0xc2040000, 0xc25c0000,
    0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7358, 0x00000090, 0x0000000a,
    0x0000001c, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x3e051eb8, 0x43480000, 0x43750000, 0x43480000,
    0x43750000, 0x42200000, 0xc2700000, 0xc2c80000, 0xc2200000, 0xc2700000, 0xc2c80000, 0x422c0000,
    0xc2be0000, 0xc2a00000, 0xc1a80000, 0xc2be0000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff6,
    0xfffffff6, 0x800d735c, 0x00000088, 0x0000000b, 0x00000021, 0x3e570a3d, 0x3e570a3d, 0x3e570a3d,
    0x3e570a3d, 0x43200000, 0x43480000, 0x43200000, 0x43480000, 0x42280000, 0xc2780000, 0xc2c80000,
    0xc2240000, 0xc2780000, 0xc2c80000, 0x42100000, 0xc2ce0000, 0xc2a00000, 0xc2100000, 0xc2ce0000,
    0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7360, 0x0000008a, 0x0000000c,
    0x00000022, 0x3e428f5c, 0x3e428f5c, 0x3e428f5c, 0x3e428f5c, 0x435c0000, 0x43820000, 0x435c0000,
    0x43820000, 0x42340000, 0xc2680000, 0xc2c80000, 0xc2080000, 0xc2700000, 0xc2c80000, 0x42540000,
    0xc2c20000, 0xc2a00000, 0xc1500000, 0xc2c20000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff6,
    0xfffffff6, 0x800d7364, 0x0000008f, 0x0000000d, 0x0000001f, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29,
    0x3e0f5c29, 0x435c0000, 0x43870000, 0x435c0000, 0x43898000, 0x42400000, 0xc25c0000, 0xc2c80000,
    0xc2040000, 0xc2680000, 0xc2c80000, 0x42580000, 0xc2b80000, 0xc2a00000, 0xc1300000, 0xc2b60000,
    0xc2a00000, 0x00000000, 0x00000000, 0xfffffff6, 0xfffffff6, 0x800d7368, 0x00000080, 0x0000000e,
    0x00000015, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x3e0f5c29, 0x43200000, 0x43480000, 0x43200000,
    0x43480000, 0x42200000, 0xc2680000, 0xc2c80000, 0xc2240000, 0xc2680000, 0xc2c80000, 0x42000000,
    0xc2c00000, 0xc2a00000, 0xc2040000, 0xc2c00000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d736c, 0x0000008b, 0x00000011, 0x0000001e, 0x3dae147b, 0x3dae147b, 0x3dae147b,
    0x3dae147b, 0x430f0000, 0x43570000, 0x430f0000, 0x43570000, 0x42340000, 0xc2100000, 0xc2c80000,
    0xc2600000, 0xc2080000, 0xc2c80000, 0x42140000, 0xc28e0000, 0xc2b40000, 0xc2400000, 0xc28e0000,
    0xc2b40000, 0x00000000, 0x00000000, 0xfffffff1, 0xfffffff1, 0x800d7370, 0x00000085, 0x00000012,
    0x00000024, 0x3db851ec, 0x3db851ec, 0x3db851ec, 0x3db851ec, 0x432a0000, 0x43520000, 0x432a0000,
    0x43520000, 0x42200000, 0x40000000, 0xc2c80000, 0xc2200000, 0x40000000, 0xc2c80000, 0x42000000,
    0xc2040000, 0xc2a00000, 0xc1f80000, 0xc2040000, 0xc2a00000, 0x00000000, 0x00000000, 0xfffffff1,
    0xfffffff1, 0x800d7374, 0x00000012, 0x0000000f,
};
u32 g_characterSelectionMenuEntries[153] = {
    146, 127, 198, 173, 175, 177, 196, 195,
    194, 134, 126, 169, 148, 150, 152, 168,
    167, 166, 141, 124, 199, 179, 181, 183,
    185, 186, 187, 140, 125, 170, 156, 155,
    154, 158, 159, 157, 3591, 7, 4328384, 3592,
    7, 4323128, 10, 7, 4328424, 3594, 7, 4324544,
    3590, 7, 4321952, 3587, 7, 4328320, 2, 7,
    4328576, 1, 7, 4328780, 8, 7, 4328544, 7,
    7, 4328552, 5, 7, 4328560, 6, 7, 4328568,
    0, 0, 0, 0, 3592, 28, 4331764, 3590,
    28, 4329104, 3587, 28, 4331716, 2, 28, 4332080,
    1, 28, 4331928, 0, 0, 0, 3587, 0,
    3592, 27, 4332572, 3590, 27, 4332320, 3587, 27,
    4332524, 2, 27, 4332996, 1, 27, 4332824, 0,
    0, 0, 0, 0, 3590, 25, 4334176, 3587,
    25, 4334248, 2, 25, 4334684, 1, 25, 4334660,
    3594, 25, 4334296, 3592, 25, 4334448, 10, 25,
    4334588, 0, 0, 0, 4390184, 11, 19, 0,
    0, 0, 3592, 4, 4338700, 3590, 4, 4334864,
    3587,
};
struct JoinName { void *name; int index; };
struct JoinName g_joinPlayerNamesDefault[] = {
    {"TUROK", 1},
    {"DRONE", 2},
    {"CAMPAIN", 3},
    {"FIREBORN", 4},
    {"SOLDIER", 5},
    {"ADON", 6},
    {"LORDDEAD", 7},
    {"ELITE", 8},
    {"GUARDIAN", 9},
    {"JUGGNAUT", 10},
    {"DEATH", 4294967295},
    {"BASTILLE", 4294967295},
    {"SYRA", 4294967295},
    {"SYMBIONT", 4294967295},
    {"TAL SET", 17},
    {"RAPTOR", 18},
    {"MITES", 0},
    {"WARRIOR", 1},
    {"GRUNT", 2},
    {"SLAVER", 3},
    {"ICELORD", 4},
    {"CAPTAIN", 5},
    {"SEEKER", 6},
    {"MAGGOT", 7},
    {"BIOBOT", 8},
    {"RAVAGE", 9},
    {"SLOTH", 10},
    {"REAPER", 4294967295},
    {"BASTILLE", 4294967295},
    {"SYRA", 4294967295},
    {"SYMBIONT", 4294967295},
    {"TAL SET", 17},
    {"SLAG", 18},
    {"COMPIES", 0},
    {"MASTER", 1},
    {"SLAVE", 2},
    {"TYRANT", 3},
    {"ENTRAIL", 4},
    {"KING", 5},
    {"HUNTRESS", 6},
    {"VILE", 7},
    {"KILLBOT", 8},
    {"CYCLOPS", 9},
    {"MAULER", 10},
    {"MAW", 11},
    {"BASTILLE", 12},
    {"SYRA", 13},
    {"SYMBIONT", 14},
    {"TAL SET", 17},
    {"CLAW", 18},
};
struct Cheat { void *code; void *label; int flags, sound; };
struct Cheat g_encodedCheatDefinitions[] = {
    {"UCGQJJICDL", "big head mode activated", 32, 1},
    {"HNNBWQODCKER", "stick mode activated", 128, 1},
    {"SUMNT@K", "big hands and feet mode activated", 256, 1},
    {"PHRPUPCFC", "tiny mode activated", 64, 1},
    {"IFMWEG@F", "pen and ink mode activated", 512, 1},
    {"WICWWDRBP]_YI@O_", "gouraud mode activated", 1024, 1},
    {"HDGFV@UM]HD", "juans cheat activated", 2048, 1},
    {"A@JDKJ", "zach attack cheat activated", 4096, 1},
    {"LHEKPVIR\\", "blackout mode activated", 16384, 1},
    {"FSMLPVRUAYO", "mmmm... tasty frooty stripes", 32768, 1},
    {"BDUBV@IED@\\BCCG\\QEZRZQ", "big cheat activated", 4294967295, 1},
    {"J@LFWRIILLXMYAY@B]V", "janes cheat activated", 67160032, 1},
};
struct { void *label; u16 fields[6]; void *apply; } g_pickupSingleDefinitions[] = {
    {NULL, {1705, 1, 0, 0, 1, 0}, Pickup_ApplyLifePoints},
    {NULL, {1706, 1, 0, 0, 10, 0}, Pickup_ApplyLifePoints},
};
struct { void *label; u16 fields[4]; void *apply; } g_pickupTargetedDefinitions[] = {
    {"invincibility", {1800, 1, 299, 0}, Pickup_ApplyPowerup},
    {"plane walker", {1801, 1, 299, 0}, Pickup_ApplyPowerup},
    {"flashlight", {1802, 1, 299, 0}, Pickup_ApplyPowerup},
    {"flashlight battery", {1803, 1, 299, 0}, Pickup_ApplyPowerup},
    {"breath of life", {4380, 1, 299, 0}, Pickup_ApplyPowerup},
    {"eye of truth", {4381, 1, 299, 0}, Pickup_ApplyPowerup},
    {"leap of faith", {4382, 1, 299, 0}, Pickup_ApplyPowerup},
    {"whispers", {4383, 1, 299, 0}, Pickup_ApplyPowerup},
    {"heart of fire", {4384, 1, 299, 0}, Pickup_ApplyPowerup},
    {"blue eagle feather", {4400, 1, 299, 0}, Pickup_ApplyPowerup},
    {"grey eagle feather", {4401, 1, 299, 0}, Pickup_ApplyPowerup},
    {"brown eagle feather", {4402, 1, 299, 0}, Pickup_ApplyPowerup},
    {"purple eagle feather", {4403, 1, 299, 0}, Pickup_ApplyPowerup},
    {"red eagle feather", {4404, 1, 299, 0}, Pickup_ApplyPowerup},
    {"nuke weapon part", {4500, 1, 299, 0}, Pickup_ApplyPowerup},
    {"InfraRed Goggles", {1807, 1, 299, 0}, Pickup_ApplyPowerup},
};
