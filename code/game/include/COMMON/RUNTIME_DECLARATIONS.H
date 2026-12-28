#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RUNTIME_DECLARATIONS_H
#define COMMON_RUNTIME_DECLARATIONS_H
#include "COMMON/CALLBACK_TYPES.H"
struct SharedPlayer;
#include "COMMON/RUNTIME_GLOBALS.H"

struct Dest;
struct Lookup;
struct Shared_CallbackOwner;
struct ResourceHandle;
struct Shared_World;
struct Rec;
typedef struct OSIoMesgHdr OSIoMesgHdr;
struct OSIoMesgHdr {
    u16 type;
    u8 pri;
    u8 status;
    void *retQueue;
#line 24
};
typedef struct OSIoMesg OSIoMesg;
struct OSIoMesg {
    OSIoMesgHdr hdr;
    void *dramAddr;
#line 29
    u32 devAddr;
    u32 size;
    void *piHandle;
#line 32
};
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/OSPIHANDLE_S.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/GROUP.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/MTX.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/COLORENTRY.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/OBJRECAT18V1.H"
#include "COMMON/ALPARAM_S.H"
#include "COMMON/ALDELAY28.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/CTX.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/LABEL.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/OBJB.H"
extern char g_hudLivesMoverScript;

extern char g_systemBootMarker;

extern void *g_matchResult5012TextDe;

extern char g_hudScoreMoverScript;

extern s32 g_frontendWidgetStateChanged;


extern char g_initialDialogRowThreeResource[];


extern char g_menuOptionBit12EnabledText[];


extern s8 g_artsendTextureViewerState;


extern char g_menuOptionBit3DisabledText[];

extern MarkerItemMenuRestoreBootMemory s_systembootdoneText;

extern char g_pakChannelReadyMessage_SnapshotCheckstatusprompt[];

extern char *g_matchResult5020TextEu[];


extern const f64 k_xmathFractionIntegralLimit;

extern void *g_controllerPakProbeResource;


extern char *g_matchResult5026TextEu[];

extern char g_menuOptionBit5DisabledText[];


extern void *g_matchResult5028TextDe;

extern int g_profileRank1LocalizedTitles[];

extern void *g_matchResult5021TextEu[];


extern s32 g_controllerReturnPending;

extern int g_profileRank9LocalizedTitles[];


extern CameraModeCallback *g_cameraGameplayModeCallbacks[][2];

extern void Weapon_DrawWeaponLookupModel(struct LevelActor *levelActor,
                                         struct Dest *behavior,
                                         struct ActorRenderSettings *settings);

extern ScalarFloatView k_floorShakeVerticalBlend;


extern s32 g_creditsReturnToFrontend;


extern void *g_matchResult5014TextDe;


extern char g_menuOptionBit10EnabledText[];

extern char g_triggeredMotionDispatchTable;

extern ScalarFloatView g_controllerEffectTimeRetreatScale;

extern ScalarFloatView g_directionVerticalThreshold;

extern char s_hudPlayerNameFormat[];


extern char g_menuOptionBit14EnabledText[];


extern ImageTableEntry g_animationEventEffectDescriptors[];

extern char g_playerGroundViewAngleParameters;


extern void *g_matchResult5019TextDe;

extern f32 g_inactiveCollisionShapeShadowRadius;


extern s32 g_playerSettingsSecondaryListLabels[];

extern char g_menuOptionBit5EnabledText[];

extern void MovingAI_InvokeOwnerCallback(struct LevelActor *levelActor, struct Dest *behavior);


extern char g_fragTagOnLabelText[];

extern f32 g_sceneTransitionCinemaResponseDe;


extern int g_profileRank0LocalizedTitles[];

extern const f32 g_playerImpactHorizontalDamping;


extern void *g_team1SelectedNotice;

extern void *g_matchResult5002UnplayedTextDe;


extern char g_sceneUnpackRequestSpare[];

extern f32 g_teamWheelScalePoolPrefix[2];


extern int g_profileRank8LocalizedTitles[];


extern f32 g_playerSourceEffectDuration;


extern s32 g_toggleListSetLabel[];


extern void Polytrak2_RebuildExpandedAnimationResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


extern char g_geometryInitialScaleMatrix;

extern int g_profileRank4LocalizedTitles[];

extern void PlayerMatrix_UpdateTriggeredMotion(struct LevelActor *levelActor, struct Dest *behavior);


extern s32 g_menuMusicPreviewSelection;


extern char g_menuOptionBit10DisabledText[];


extern unsigned char g_primitiveAlphaOverride;


extern s32 g_artsendTextureSelectionChanged;


extern s32 g_frontendViewportHeight;

extern int g_geometryViewEffect;


extern void *g_matchResult5015TextDe;


extern s32 g_actionStateTransitionPending;


extern int g_messageBufferAllocationLabelStorage;

extern char g_menuOptionBit12DisabledText[];


extern char g_menuOptionBit8EnabledText[];


extern f32 g_playerMatchCountdownSpriteOffsets[];

extern char g_menuOptionBit11EnabledText[];

extern f32 g_wrappedValueLowerConstants[2];

extern s32 g_playerSequenceCompletionPending;

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7B ((s8 *)(ProfileStorage() + 0x189))

extern s32 g_materialGroupCount;

extern s32 g_artsendPreviousFrameHoldCount;

extern s32 g_artsendTextureViewerFrameCount;


extern f32 g_playerTargetFacingDistanceLimits[];

extern int g_profileRank17LocalizedTitles[];


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerStatisticsAccumulatedKills ((s32 (*)[100])(ProfileStorage() + 0x6c))


extern char g_pakPortOnePrompt_de[];


extern s32 g_controllerPakProbePending[];

extern u8 g_sceneMaskLabelTable0x10[];


extern void *g_matchResult5037TextDe;

extern void *g_matchResult5005TextEu[];

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotResetFlags ((s8 *)(ProfileStorage() + 0xc))

extern void *g_matchResult5037TextEu[];


extern s32 g_selectedLevelId;


extern float g_attachmentParticleLifetimeBase;

extern u8 g_sceneMaskLabelTable0x20[];

extern void *g_matchResult5012TextEu[];


extern f32 k_screenMessageValueIncreaseMarker;

extern s32 g_controllerPakProbeActive;

extern float g_attachmentParticleLifetimeScale;

extern char g_initialOpenDialogMenuResource[];


extern char Track_SolveSplineSecondDerivatives;

extern int g_cachedSurfaceNormal;


extern IntrusiveList g_resourcesByAddress;

extern void *g_matchResult5031TextEu[];


extern char g_menuOptionBit9EnabledText[];

extern char g_playerMenuDialogRomResource[];


extern int g_stdioResourceReadyCookie;

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileModeTwoPlayedLevels ((char *)(ProfileStorage() + 0x83))

extern int g_imageSwizzleEnabled;


extern void *g_matchResult5025TextDe;


extern const f32 g_playerImpactVerticalDamping;


extern float g_skyEffectProjectionMatrix[16];

extern char g_menuOptionBit4EnabledText[];

extern char g_localPlayerSetupMenuResource[];


extern char g_pakChannelNotReadyDialog_SnapshotCheckstatusprompt[];

extern s32 g_motionTrackDecodeTranslation;


extern void *g_matchResult5030TextEu[];

extern char *g_matchResult5027TextEuX[];

extern void *g_matchResult5031TextDe;

extern s32 g_frontendActiveVideoModeIndex;

extern f32 g_regionEdgeCrossDefaultUp;


extern s32 g_playerSequenceWindowEnabled;


extern char g_damageDispatchTable;


extern f32 g_playerDamageTimerConstants[2];

extern char g_geometryMaterialIntensityTexture;

extern f32 k_screenMessageValueDecreaseMarker;


extern char g_characterPreviewMenuRomResource[];


extern s32 g_introSelectionState;

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileMilestoneCompletionBits ((u8 *)(ProfileStorage() + 0x124))


extern int g_profileRank16LocalizedTitles[];


extern char g_pakPortZeroPrompt_de[];

extern short g_ammoClassIconIds[];


extern char *g_matchResult5033TextEu[];


extern Clip g_profilePlayerAnimationChoices[];


extern void *g_matchResult5004TextEu[];


extern const f64 k_xmathFractionIntegralBias;

extern void *g_frontendResourceImagePool[];


extern void *g_matchResult5027TextEu[];


extern const float g_lookAtHomogeneousScale;

extern s32 g_pakCancelStateWord;


extern char *g_matchResult5014TextEu[];


extern s32 g_actorBehaviorDispatchModes[40];


struct IntPair;


extern float g_attachmentParticleEmissionThreshold;

extern char *g_matchResult5017TextEu[];


extern void *g_matchResult5052TextEu[];

extern float g_materialCurrentStrengthScales[2];


extern void Geometry_ExpandModelWithSentinel(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


extern char *g_matchResult5025TextEu[];


extern int g_profileRank12LocalizedTitles[];

extern UnitLight g_pointLightBuffer[];

extern s32 g_controllerPakReinitializePending[];


extern char *g_matchResult5011TextEuX[];


extern void *g_combineBoundImage;

extern char g_simpModelsIndexText[];


extern f32 g_platformCollisionHeightOffsets[];


extern void *g_matchResult5023TextDe;

extern s32 g_frontendRenderStateInitialized;

extern const f32 g_cameraFrustumAngleConstants[];


extern const f32 g_cameraFrustumHeightScale;

extern char g_initialDialogRowOneResource[];

extern f32 k_xmathAtanQuadrantOffsets[4];


extern char g_menuOptionBit13EnabledText[];

extern f32 g_particleOwnerImpactRadiusAndStrength[];

extern float g_regionCachedEdgeDefaultUp;

extern void *g_pakSnapshotResourceHandle;

extern ScalarFloatView k_floorShakeHorizontalScale;


extern char g_menuOptionBit7DisabledText[];

extern struct CCollisionInfo2_t g_collisionSurfaceExcludedFromTrace;

extern f32 g_weaponWheelScalePoolPrefix[2];

extern void *g_matchResult5017TextDe;

extern char g_menuOptionBit15DisabledText[];

extern float g_scaledMatrixHomogeneousScale;

extern int g_frontendScreenModePaletteDefault;

extern char g_controllerPakNotReadyDialogResource[];


extern ScalarFloatView g_playerDamageTimerFrameDefault;


extern int g_profileRank11LocalizedTitles[];


extern s32 g_controllerSnapshotProfileValues[4];

extern void *g_matchResult5009TextEu[];

extern const f32 g_hudFlashCornerOffsets[2][4];

extern s32 g_frontendKeepCurrentVideoModeOnce;


extern char s_frontendResourceOpenMode;

extern ScalarFloatView g_simpleObjectScaleTransitionTarget;

extern f32 g_weaponChargeEntryCueAndRate[2];


extern void Action_InvokeOwnerCallback(struct LevelActor *levelActor, struct Dest *behavior);


extern s32 g_creditsSkipRequested;


extern void Device_DrawSpawnedModel(struct LevelActor *levelActor,
                                    struct Dest *behavior,
                                    struct ActorRenderSettings *settings);

extern void SpawnAI_InvokeActiveActorCallback(struct LevelActor *levelActor, struct Dest *behavior);


extern s32 g_playerAnimatedSpriteScaleX;

extern f32 g_playerBaseAndEasyMovementFactors[];


extern void *g_profileRank2LocalizedTitles[];

extern void *g_matchResult5010TextEu[];

extern void Statinst_BuildLitGeometryResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern s32 g_frontendCurrentVideoModeIndex;


extern void Scene_BuildPlacedInstances(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern int g_profileRank5LocalizedTitles[];

extern int g_frontendScreenModePaletteOne;


extern void *g_matchResult5002PlayedTextDe;


extern f32 g_weaponActionFiveFeedbackConstants[];


extern int g_profileRank13LocalizedTitles[];


extern f32 g_ribbonNodeTransformDecayConstants[];


extern void *g_team0SelectedNotice;


extern char g_playerFloatMovementParameters;


extern int g_textureCacheResource;

extern unsigned char g_controllerPakEnabledBytes[];

extern int g_profileRank15LocalizedTitles[];


/* The models of the special players. The third one is the Frag Tag model, g_fragTagModelId. */
extern s32 g_playerSpecialModelIds[3];


extern void *g_matchResult5022TextDe;


extern s32 g_menuOptionBit0EnabledText;


extern char g_playerFloatViewAngleParameters;

extern f32 g_navigationFarthestDistanceAndArrivalLimits[];

extern TextEntry g_focusUnlockEntries[];


extern char *g_matchResult5024TextEu[];


extern char g_playerModelResourceTag[];

extern ScalarFloatView g_playerDamageTimerFrameScale;


extern f32 g_playerJumpLandingHeightLimits[2];

extern char g_playerSwimViewAngleParameters;

extern void *g_matchResult5016TextDe;


extern f32 k_MenuBlendUnitConstants[];


extern char g_musicPreviewMenuResource[];

extern void *g_matchResult5023TextEu[];


extern void Playerai_UpdateStoredRunEndPlayer(void);


extern UnitVtx g_playerDeathEffectVertices[];

extern void *g_matchResult5034TextEu[];


extern void *g_matchResult5028TextEu[];


extern s32 g_artsendTextureViewerPaletteTable;


extern char g_controllerRumbleNodes[];

extern s32 g_materialInstanceCount;


extern CVector3 k_turretUpDirection;


extern const float g_lookAtNormalizeAndFallbackConstants[2];


extern char g_pakWriteScratchNoteName[];


struct FrontendVideoModeParameters;
extern struct FrontendVideoModeParameters g_frontendDefaultVideoModes[];


extern NodeGeometryGroupModelInstances g_materialGroups[];


extern char g_sceneResourceRequestSpareDe[];

extern char g_playerAirViewAngleParameters;


extern s32 g_pakRecheckRequested;

extern void DamageAI_InvokeOwnerCallback(struct LevelActor *levelActor, struct Dest *behavior);

extern char g_nearestPlacedObjectResult;


struct EmacRecord {
    unsigned int w0;
    unsigned char b1[4];
    unsigned int w2;
    unsigned char b3[4];
    unsigned int w4;
    unsigned char b5[4];
    unsigned int w6;
};


extern void Actionai_CopyTrackBytes(struct LevelActor *levelActor, struct Dest *behavior);


extern char g_actorParticleScene;

extern int g_frontendScreenModePaletteTwo;


extern int g_profileRank6LocalizedTitles[];

extern s32 g_musicPreviewMenuActive;


extern f32 g_actorOffsetTransformConstants[];

struct ConversionImageView;


extern void *g_matchResult5021TextDe;

extern void *g_matchResult5033TextDe;


extern void *g_matchResult5005TextDe;


extern unsigned int g_texturePaletteOverrideEnabled;

extern CheatCode g_encodedCheatDefinitions[];


extern char g_gameObjectResetAnimInfoText;

extern char g_videoModeLabels;


extern s32 g_playerViewRenderingEnabled;

extern void *g_weaponIndexedValueTable[];


extern f32 k_cinemaFadeRequestValue_de;


extern void *g_matchResult5027TextDe;

extern void Triggered_DrawAnimatedVariants(struct LevelActor *levelActor,
                                           struct Dest *behavior,
                                           struct ActorRenderSettings *settings);

extern s32 g_multiplayerItemRenderState;


extern char g_gameOptionOneFOneText;

extern void *g_matchResult5006TextEu[];


extern IntrusiveList g_resourcePendingRequests;


extern f32 g_navigationObjectLinkDistanceLimits[];


extern void *g_matchResult5029TextDe;

extern s32 g_activeVoiceCount;


extern int g_profileRank19LocalizedTitles[];


extern void *g_matchResult5052TextDe;

extern char g_profileModeZeroLabel;

extern char g_actionMotionDispatchTable;

extern void *g_frontendResourceScreenFlags;


extern s32 g_weaponReleaseSpinApproachRate;

extern s32 g_controllerSetupSaved;


extern char *g_matchResult5022TextEu[];


extern void *g_cachedSurfaceNormalNode;

extern const f64 k_xmathCeilSignBoundary;

struct StateFlags;
extern struct StateFlags g_equipmentOptionWidgetIds[][19];

extern f32 g_playerOwnerHeightEffectTuning[];

extern SineTable g_actorMatrixWobbleSamples;

extern s32 g_secondStatusBarMoverScript;

extern s32 g_modelBatchPass;


extern ScalarFloatView k_floorShakeHorizontalBlend;

extern ScalarFloatView k_floorShakeVerticalScale;

extern int g_profileRank3LocalizedTitles[];

extern f32 k_nearbyPlayerBlastConstants[];

extern s32 g_textBatchStyle;


extern s32 g_pointLightBufferOffset;

extern char *g_matchResult5015TextEu[];

extern char g_horizontalEdgeNormalizeScale;


#include "GFX/TEXT/ONSCREEN_GETFONTTEXTURE.H"


extern char g_gameOptionOneFZeroText;


extern s32 g_matchSetupMenuResource;


extern void *g_matchResult5053TextDe;

extern void Weaponai_UpdateCallbacksAndTimers(struct LevelActor *levelActor, struct Dest *behavior);

extern s32 g_modelBatchResourceCount;


extern void *g_matchResult5001TextEu[];


extern char g_simpModelText[];


extern char g_pakPortThreePrompt_de[];

struct PlayerSettingsOptionRow;
extern struct PlayerSettingsOptionRow g_characterPortraitRecords[];

extern char g_menuOptionBit15EnabledText[];


extern f32 g_hiddenStaticObjectShadowRadius;

extern struct Tuning g_playerGroundMovementParameters;

extern s32 g_resourceSlotActivity[];

extern s32 g_controllerAudioThreadId;


extern int g_spawnActorDispatchTable;


extern float g_trackSmoothInterpolationConstants[2];

extern void *g_playerTrackFiftyRequest;


extern int g_profileRank18LocalizedTitles[];


extern void *g_matchResult5034TextDe;


extern f32 k_barrelEffectQuaternionValues[];

extern f32 k_barrelSecondarySoundRandomMinimum;


extern s32 g_litGeometryResourceKeyFlags;


extern void *g_matchResult5011TextEu[];


extern void *g_matchResult5030TextDe;


extern const f64 k_xmathFractionSignBoundary;

extern float g_regionUpQuaternionConstants[];


extern void *g_matchResult5004TextDe;

extern s32 g_movingMotionDispatchTable;

extern struct AiBehaviourTable g_playerDefaultBehaviorTable;

extern char g_initialDialogRowTwoResource[];

extern s32 g_pointLightSavedBufferOffset;

extern s32 g_frontendArchiveResident;


extern void *g_matchResult5010TextDe;


extern void *g_creditsLocalizedLines[];

struct StateFlags;
extern struct StateFlags g_equipmentSecondaryWidgetIds[][19];


extern char g_worldSnapshotNoteData;

extern void *g_matchResult5024TextDe;

extern char g_menuOptionBit2DisabledText[];


extern void *g_team2SelectedNotice;


extern s32 g_textBatchCount;


extern s32 g_profilePrimaryMenuResource;


extern char g_pakStatusPromptAlternate[];

extern s32 g_artsendTextureViewerReservedWord;

extern int g_profileRank7LocalizedTitles[];

extern CharacterScreenCell g_characterSelectionMenuOptionCells[][9];


extern void *g_team3SelectedNotice;


extern s32 g_playerSettingsSecondChoiceText[];


extern void *g_matchResult5029TextEu[];


extern int g_artsendTextureResetWordTwo;

extern s32 g_expansionMemoryIntroEnabled;


extern char g_menuOptionBit7EnabledText[];

extern ScalarFloatView g_controllerEffectTimeAdvanceScale;


extern s32 g_mode4TextureEffectState;

extern s32 g_menuElementLoadCount;

extern f32 g_playerReserveBounds_de[2];


extern f32 k_spawnActionMinimumDelay;

extern GameState g_gameStateBlock;

extern IntrusiveList g_resourceCompletionRequests;

extern s32 g_selectionMessageStage;

extern char *g_matchResult5005TextEuX[];

extern char g_menuOptionBit14DisabledText[];


extern int g_profileRank10LocalizedTitles[];

extern char g_simpPartModelsIndexText;

extern s32 g_barrelSecondaryFlagSoundTable[];

struct ScalarPair;
extern struct ScalarPair g_fastHealthRegenerationTuning;

extern s32 g_creditsCurrentLine;

extern char g_pakReadScratchNoteName[];


extern void *g_matchResult5016TextEu[];


struct ScalarPair;
extern struct ScalarPair g_movementHealthRegenerationTuning;


extern char g_profileStatisticsNumberFormat[];


extern char g_simpleObjectModelResourceTagData;


extern void *g_matchResult5020TextDe;

extern const f64 k_xmathCeilRoundUpUnit;

extern void *g_matchResult5026TextEuX[];

extern void *g_matchResult5007TextDe;

extern void *g_matchResult5007TextEu[];


extern void *g_matchResult5013TextDe;


extern s32 g_playerSettingsPrimaryListLabels[];

extern void *g_matchResult5008TextEu[];


extern const f64 k_xmathCeilIntegralLimit;

extern char s_ammoPickupPluralSuffix[];

extern s32 g_resourceHashBucketCount;

extern void Device_BuildPlayerMatrix(struct LevelActor *levelActor, struct Dest *behavior);


extern void *g_matchResult5001TextDe;


extern f32 g_motionQuantizationRangeAndUnit[2];

extern s32 g_initialMatchStartPending;


extern char g_menuOptionBit11DisabledText[];


extern u8 g_connectedControllerProfileCount;

extern s32 g_menuSavedAudioSelection;

#include "COMMON/MEMORY_STREAM_BUFFER.H"

extern char g_actionEnterDispatchTable;


extern char g_actorAnimatedModelResourceTuning;


extern s32 g_artsendTextureViewerEntryTable;


extern char g_fragTagOffLabelText[];

extern char g_menuOptionBit6EnabledText[];


extern void *g_matchResult5018TextDe;

extern s32 g_systemBootMarkerComparison;

extern ScalarFloatView g_controllerEffectRandomRangeScale;

#include "COMMON/LEGACY_COLLISION_ACTOR.H"

extern signed char g_geometryMaterialLightDirection[3];

extern u8 g_imageLowBoostNibbleRemap[];


extern char g_menuOptionBit13DisabledText[];


extern s32 g_firstStatusBarMoverScript;


extern float g_playerReactionReserveApproachRate;


struct UnitVtx;
extern struct UnitVtx g_playerAimMarkerVertices[];

extern f32 g_particleYawMatrixScratch[16];

extern char g_sceneLevelNameRequestTagDe;


extern float g_maskedImageRectangleCoordinateScale;


extern u8 g_imageHighBoostNibbleRemap[];


extern ScalarFloatView g_simpleObjectScaleTransitionFactor;


extern float fabsf(float);


extern unsigned char g_primitiveAlphaOverrideEnabled;


extern char g_playerLeapMovementParameters;

extern char g_menuOptionBit6DisabledText[];

extern void *g_matchResult5011TextDe;

extern f32 k_turretInvertedAimAngle;

extern char g_menuOptionBit8DisabledText[];

extern char g_botControllerProfile[];

extern CVector3 g_actorRadialDirections[8];


extern u8 g_controllerPresenceBits[];

extern char g_turretDispatchTable[];


extern s32 g_ctfWaitingPlayerFlag;

extern void *g_slotSelectionTextReferenceShared1[];


extern s32 g_menuEventCount;

extern int g_frontendScreenModePaletteThree;

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileModeThreePlayedLevels ((char *)(ProfileStorage() + 0x88))


extern s8 g_lightAnimationOffsetTable[];


extern char g_menuOptionBit3EnabledText[];

extern RecGobjinstSampleBoneTranslation g_frontendVideoModeRenderConfigs[];


extern struct Shield g_damageBoneBoundsShield;

extern char g_profileModeOneLabel;


extern s32 g_particleQuadDisplayListState;

extern void *g_matchResult5009TextDe;

extern s32 g_motionTrackDecodeRotation;

extern void *g_matchResult5026TextDe;


extern f32 g_playerMediumAndHardMovementFactors[];

extern FileHeader g_frontendResourceFilename;

struct ConversionImageView;

struct StateFlags;
extern struct StateFlags g_equipmentPanelWidgetIds[][19];


extern int g_frontendModeOneState;


extern void *g_matchResult5034TextEuX[];


extern void *g_matchResult5006TextDe;


extern s32 g_toggleListClearLabel[];

extern char s_ammoPickupMessageSeparator[];


extern char g_playerMatchCountdownText[];

extern f32 g_wrappedValueUpperConstants[2];

struct MemoryUsageStats;
extern struct MemoryUsageStats g_activeSequenceTargetFound;

extern char g_pakPortTwoPrompt_de[];

extern Preset g_achievementPresetCopy;

extern f32 g_playerCrouchMinimumRiseAndBaseClearance[];


extern int g_controlMenuControlFlag;


extern void *g_matchResult5002UnplayedTextEu[];


extern void *g_cachedCeilingCrossProductNode;


extern void *g_matchResult5008TextDe;


extern s32 g_artsendTextureSelectionIndex;


extern int g_geometryPreviousCombineMode;

extern int g_menuScreenOwnerOverride;


extern Tuning g_playerSwimMovementParameters;


extern s32 g_weaponActionFiveSpinTarget;

extern struct Tuning g_playerJumpMovementParameters;


extern void *g_matchResult5002PlayedTextEu[];

extern float g_geometryInitialScale;


extern s32 g_artsendNextFrameHoldCount;

extern char s_playerCountFormat[];

extern Tuning g_playerClimbMovementParameters;


extern u32 g_resourceHashSlotCount;

extern float g_regionNormalDefaultUp;

extern s32 g_playerSettingsFirstChoiceText[];


extern char g_menuOptionBit4DisabledText[];


extern Shared_ParticleLighting g_playerModelLighting[];


extern float g_menuModelPreviewYawSpeedScale;


extern s32 g_menuOptionBit0DisabledText;

extern char g_weaponFireStateCallbackTable[];


extern f32 g_transitionAlphaScaleTable[];


extern void *g_matchResult5025TextEuX[];

extern FieldRow g_residentEventEntries[];


extern GeometryModelInstanceEntry g_materialInstances[];


extern f32 g_barrelEffectSoundMinimumPitch;

extern char g_hudCountMoverScript;

extern void *g_matchResult5013TextEu[];


extern f32 g_lightVolumeDefaultDirectionX;


extern f32 g_ribbonNodeTransformCutoffConstants[];


extern s32 g_profileSecondaryMenuResource;

extern const char s_binaryBlockText[13];

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileModeFourPlayedLevels ((char *)(ProfileStorage() + 0x8d))


extern void *g_modelBatchResources[];


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileUnlockedTrialBits ((u8 *)(ProfileStorage() + 0x54))


extern char *g_matchResult5010TextEuX[];


extern s32 g_creditsControllerButtons;


extern f32 g_playerCrouchDepthAndMinimumFall[];

extern char s_particleModelResourceTag;


extern f32 g_playerActionBlendTargetAndMinimumStep[2];

extern u8 g_sceneMaskLabelTable8[];


extern s32 g_artsendTextureViewerTextureTable;


extern void *g_matchResult5057TextDe;

extern int g_profileRank14LocalizedTitles[];

extern int g_baseAmmoCapacities[AMMO_CLASS_COUNT];

extern s32 g_barrelPrimaryFlagSoundTable[];

extern Box g_cameraVolumeBounds;

extern char g_menuOptionBit2EnabledText[];

extern f32 g_weaponSpinFeedbackConstants[];


extern char *g_matchResult5019TextEu[];

extern char g_menuOptionBit9DisabledText[];

extern char *g_matchResult5018TextEu[];


extern void *g_matchResult5053TextEu[];


extern s32 g_creditsSelectSpawnOnExit;


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerStatisticsAccumulatedDeaths ((s32 (*)[100])(ProfileStorage() + 0x74))


extern const f64 k_xmathCeilIntegralBias;

extern char g_hudSquadMoverScript;

extern s32 g_weaponChargeSpinTarget;

extern s32 g_sessionUpdateResetFlag;

extern s32 g_pakProfileControllerPort;


extern f32 g_staticObjectOpaqueAlpha;


extern char g_particleQuadRenderRestoreList;

extern void Playerai_AdvanceCurrentRunEndState(void);

extern f32 k_collisionSurfaceOffsetScales[];

struct ALADPCMWaveInfo;
typedef struct ALADPCMWaveInfo ALADPCMWaveInfo;

struct ALADPCMloop;
typedef struct ALADPCMloop ALADPCMloop;

struct ALDelayAudioSetEffectParameter;
typedef struct ALDelayAudioSetEffectParameter ALDelayAudioSetEffectParameter;

struct ALEnvMixer_s;
typedef struct ALEnvMixer_s ALEnvMixer_s;

struct ALEvent;

struct EffectFilterState;
typedef struct EffectFilterState EffectFilterState;

struct ALRAWWaveInfo;
typedef struct ALRAWWaveInfo ALRAWWaveInfo;

struct ALSeqPlayer88;
typedef struct ALSeqPlayer88 ALSeqPlayer88;

union ALSndpEventhandleEvent;
typedef union ALSndpEventhandleEvent ALSndpEventhandleEvent;

struct ALSound;
typedef struct ALSound ALSound;

struct ALSoundStatehandleEvent;
typedef struct ALSoundStatehandleEvent ALSoundStatehandleEvent;

struct ALWaveTable_s;
typedef struct ALWaveTable_s ALWaveTable_s;


struct TrackerAimActorView;
typedef struct TrackerAimActorView TrackerAimActorView;

struct LevelActor;

struct Angles;
typedef struct Angles Angles;

struct VoicePitchAngles;
typedef struct VoicePitchAngles VoicePitchAngles;

struct Animator;
typedef struct Animator Animator;

struct Attachment;
typedef struct Attachment Attachment;

struct SceneFrameItemBank;
typedef struct SceneFrameItemBank SceneFrameItemBank;


struct Bytes12;
typedef struct Bytes12 Bytes12;


struct GameAudioContext;

struct SoundDescriptor;
typedef struct SoundDescriptor SoundDescriptor;


struct Dest;
typedef struct Dest Dest;

struct Digits;
typedef struct Digits Digits;


struct EffectBlock;
typedef struct EffectBlock EffectBlock;

struct CROMParticleColor_t;

struct EffectEntry;
typedef struct EffectEntry EffectEntry;

struct EffectModel;
typedef struct EffectModel EffectModel;

struct EffectMotion;
typedef struct EffectMotion EffectMotion;

struct EffectParams;
typedef struct EffectParams EffectParams;

struct EffectSystem;
typedef struct EffectSystem EffectSystem;


struct Ent;
typedef struct Ent Ent;

struct MenuObjectContextEntry;
typedef struct MenuObjectContextEntry MenuObjectContextEntry;

struct EntrySmosSetFocusedElement;
typedef struct EntrySmosSetFocusedElement EntrySmosSetFocusedElement;

struct ArchiveOwnedImageEntry;
typedef struct ArchiveOwnedImageEntry ArchiveOwnedImageEntry;

struct ArchiveChunkImageEntry;
typedef struct ArchiveChunkImageEntry ArchiveChunkImageEntry;


struct ParticleEffectRelocationFrame;
typedef struct ParticleEffectRelocationFrame ParticleEffectRelocationFrame;


struct PlayerLoadoutInfo;
typedef struct PlayerLoadoutInfo PlayerLoadoutInfo;

struct Init;
typedef struct Init Init;

struct TrackOpacityKey;
typedef struct TrackOpacityKey TrackOpacityKey;

struct SceneLoadResourcesView;
typedef struct SceneLoadResourcesView SceneLoadResourcesView;


struct ListScreenModel;
typedef struct ListScreenModel ListScreenModel;


struct CacheEvictionNode;
typedef struct CacheEvictionNode CacheEvictionNode;

struct OSPiHandle_s;

struct OSTimer_s;
#include "COMMON/TIMER_RECORD.H"

struct SceneTriggerQueueOwner;
typedef struct SceneTriggerQueueOwner SceneTriggerQueueOwner;

struct PakNotesMenuItem;
typedef struct PakNotesMenuItem PakNotesMenuItem;

struct ParamsParticleApplyDirectionalAcceleration;
typedef struct ParamsParticleApplyDirectionalAcceleration ParamsParticleApplyDirectionalAcceleration;


struct Player1680;
typedef struct Player1680 Player1680;

struct PlayerList;
typedef struct PlayerList PlayerList;


struct ResourceHandleView;
typedef struct ResourceHandleView ResourceHandleView;

struct ResourceFrontendUpdateImageReleaseTimers;
typedef struct ResourceFrontendUpdateImageReleaseTimers ResourceFrontendUpdateImageReleaseTimers;


struct ResultsHeadingName;
typedef struct ResultsHeadingName ResultsHeadingName;


struct Runtime;
typedef struct Runtime Runtime;


struct Shared_HudOwner;
typedef struct Shared_HudOwner Shared_HudOwner;

struct Shared_PoseContext;
typedef struct Shared_PoseContext Shared_PoseContext;

struct Shared_PoseModel;
typedef struct Shared_PoseModel Shared_PoseModel;


struct Shared_PosePartEntry;
typedef struct Shared_PosePartEntry Shared_PosePartEntry;

struct Shared_PosePartTable;
typedef struct Shared_PosePartTable Shared_PosePartTable;


struct SlotDialog;
typedef struct SlotDialog SlotDialog;


struct Spawn;
typedef struct Spawn Spawn;

struct StateEntry;
typedef struct StateEntry StateEntry;


struct StyleNextState;
typedef struct StyleNextState StyleNextState;

struct SceneActorMatchDescriptor;
typedef struct SceneActorMatchDescriptor SceneActorMatchDescriptor;

struct TextBoundsFont;
typedef struct TextBoundsFont TextBoundsFont;

struct TextBoundsRecord23;
typedef struct TextBoundsRecord23 TextBoundsRecord23;

struct TextBoundsText;
typedef struct TextBoundsText TextBoundsText;

struct TimerFrontendUpdateImageReleaseTimers;
typedef struct TimerFrontendUpdateImageReleaseTimers TimerFrontendUpdateImageReleaseTimers;


struct TrailState;
typedef struct TrailState TrailState;

struct Variable;
typedef struct Variable Variable;


struct ChannelPitchMotionView;
typedef struct ChannelPitchMotionView ChannelPitchMotionView;

struct ViewChannelUpdateVoicePitch;
typedef struct ViewChannelUpdateVoicePitch ViewChannelUpdateVoicePitch;

struct VoiceChannelUpdateVoicePan;
typedef struct VoiceChannelUpdateVoicePan VoiceChannelUpdateVoicePan;

union Vtx10;
typedef union Vtx10 Vtx10;

struct Vtx_t;
typedef struct Vtx_t Vtx_t;

struct Vtx_tn;
typedef struct Vtx_tn Vtx_tn;

struct WeaponMenuPlayer;
typedef struct WeaponMenuPlayer WeaponMenuPlayer;


union du;
typedef union du du;

union fu;
typedef union fu fu;

struct QueuedModelInstance;
typedef struct QueuedModelInstance QueuedModelInstance;

#include "MENU/OPTION_TEXT_TYPE.H"

typedef short ADPCM_STATE[16];
struct ALADPCMloop;
struct ALADPCMloop {
    u32 start;
    u32 end;
    u32 count;
    ADPCM_STATE state;
};
struct ALADPCMWaveInfo;
struct ALADPCMWaveInfo {
    void *loop;
#line 3357
    void *book;
#line 3358
};
struct ALDelayAudioSetEffectParameter;
struct ALDelayAudioSetEffectParameter {
    u32 input;
    u32 output;
    s16 ffcoef;
    s16 fbcoef;
    s16 gain;
    f32 rsinc;
    f32 rsval;
    s32 rsdelta;
    f32 rsgain;
    void *lp;
#line 3371
    void *rs;
#line 3372
};
struct ALEnvMixer_s;
struct ALEnvMixer_s {
    ALFilter_s14_2 filter;
    void *state;
#line 3377
    s16 pan;
    s16 volume;
    s16 cvolL;
    s16 cvolR;
    s16 dryamt;
    s16 wetamt;
    u16 lratl;
    s16 lratm;
    s16 ltgt;
    u16 rratl;
    s16 rratm;
    s16 rtgt;
    s32 delta;
    s32 segEnd;
    s32 first;
    void *ctrlList;
#line 3393
    void *ctrlTail;
#line 3394
    void *sources;
#line 3395
    s32 motion;
};
struct ALDelayAudioSetEffectParameter;
struct EffectFilterState;
struct ALRAWWaveInfo;
struct ALRAWWaveInfo {
    void *loop;
#line 3402
};
struct ALWaveTable_s;
struct ALWaveTable_s {
    void *base;
#line 3406
    s32 len;
    u8 type;
    u8 flags;
    union {
        ALADPCMWaveInfo adpcmWave;
        ALRAWWaveInfo rawWave;
    } waveInfo;
};
struct Opaque_ALSeq_s;
typedef struct Opaque_ALSeq_s Opaque_ALSeq;
struct ALSeqPlayer88;
struct ALSeqPlayer88 {
    char node[20];
    void *drvr;
#line 3420
    void *target;
#line 3421
    s32 curTime;
    void *bank;
#line 3423
    s32 uspt;
    s32 nextDelta;
    s32 state;
    u16 chanMask;
    s16 vol;
    u8 maxChannels;
    u8 debugFlags;
    ALEvent nextEvent;
    ALEventQueue evtq;
    s32 frameTime;
    void *chanState;
#line 3434
    void *vAllocHead;
#line 3435
    void *vAllocTail;
#line 3436
    void *vFreeList;
#line 3437
    void *initOsc;
#line 3438
    void *updateOsc;
#line 3439
    void *stopOsc;
#line 3440
    void *loopStart;
#line 3441
    void *loopEnd;
#line 3442
    s32 loopCount;
};
struct ALSeq_s;
struct ALSoundStatehandleEvent;
struct ALSoundStatehandleEvent {
    ALVoice_s voice;
    void *sound;
#line 3449
    s16 priority;
    f32 pitch;
    s32 state;
    s16 vol;
    u8 pan;
    u8 fxMix;
};
union ALSndpEventhandleEvent;
union ALSndpEventhandleEvent {
    ALEvent msg;
    struct {
        s16 type;
        ALSoundStatehandleEvent * state; /* a guest word on 64 bit: the event is queued in guest memory */
    } common;
    struct {
        s16 type;
        ALSoundStatehandleEvent * state;
        s16 vol;
    } vol;
    struct {
        s16 type;
        ALSoundStatehandleEvent * state;
        f32 pitch;
    } pitch;
    struct {
        s16 type;
        ALSoundStatehandleEvent * state;
        u8 pan;
    } pan;
    struct {
        s16 type;
        ALSoundStatehandleEvent * state;
        u8 mix;
    } fx;
};
struct TrackerAimActorView;
struct Runtime;
struct TrackerAimActorView {
    char p0[8];
    CVector3 pos;
    void *room;
    void *definition;
#line 3504
    char p1C[80];
    f32 heading;
    char p70[116];
    u16 objectId;
    char pE6[26];
    s32 flags;
    char p104[212];
    void *player;
#line 3512
    char p1DC[260];
    s32 targetFlags;
};
struct Runtime {
    char p0[1928];
    s32 weaponState;
    char p78C[8];
    void *target;
#line 3520
};
struct LevelActor;

struct Angles;
struct Angles {
    u16 heading;
    u16 pitch;
    u16 target;
    s16 steps;
};
struct VoicePitchAngles;
struct VoicePitchAngles {
    u16 heading;
    u16 pitch;
    u16 target;
    s16 steps;
    s16 delay;
    s16 pad0A;
};
struct Animator;
struct Attachment;
struct Attachment {
    char pad0[2];
    u16 type;
    char pad4[4];
    Triple offset;
    char pad14[0];
    ResourceManagerState params;
};
/* The actor attachment record of the actor definition pack section: 2 + 2 + 4 + 12 + 8 = 28 bytes. */
_Static_assert(sizeof(struct Attachment) == 28, "attachment record");
struct SceneFrameItemBank;
struct SceneFrameItemReference;
struct Bytes12;
struct ActorAnimationEventTable;
struct Triple;
typedef void ( *ContextCallback)(void *);
struct RecGobjinstSampleBoneTranslation;
struct GameAudioContext;

struct SoundDescriptor;
struct SoundDescriptor {
    s16 group; /* 0x00: sound description group */
    s16 sample; /* 0x02 */
    s8 priority; /* 0x04 */
    s8 mode; /* 0x05 */
    u16 flags; /* 0x06: pan and sound flags */
    s16 pitchPresetId;
    s16 preset; /* 0x0A */
    s16 reservedHalf;
    s8 pitch; /* 0x0E */
    s8 envelopeFlag;
    s16 yaw; /* 0x10 */
    s16 x; /* 0x12 */
    s16 y; /* 0x14 */
};
struct Dest;
struct LevelActor;
struct StateEntry;

struct StateEntry {
    s32 id;
    ActorStateCallback *enter;
    ActorStateCallback *update;
    struct CCollisionInfo2_t *collision; /* the response the actor moves with in this state */
    void *callback; /* an animation kind, a list of them or an ActorAnimationCallback */
    _Alignas(uintptr_t) f32 scale;
    _Alignas(uintptr_t) s32 threshold;
    _Alignas(uintptr_t) u32 flags;
};
struct Digits;
struct ActorStateTable {
    union {
        struct ActorStateTable *next;
        StateEntry row; /* the header occupies one row */
    } head;
    StateEntry entries[];
};
_Static_assert(sizeof(StateEntry) == 8 * sizeof(uintptr_t), "actor state record");
/* The actor record a ribbon or linked effect follows: its packed matrices open the record at 0x60. */
struct CROMParticleColor_t;
struct CROMParticleColor_t {
    u8 m_WhiteColor[3];
    u8 m_BlackColor[3];
    char pad6[6];
    s8 m_RandomizeHue;
    s8 m_RandomizeSaturation;
    s8 m_RandomizeValue;
};
/* CROMParticleColor_t in packaging/native/inst_cart_layouts.c: fifteen 1 byte widths = 15 bytes. */
_Static_assert(sizeof(struct CROMParticleColor_t) == 15, "pack particle color record");
_Static_assert(offsetof(struct CROMParticleColor_t, m_RandomizeHue) == 12, "pack particle color record");
struct EffectModel;
struct EffectModel {
    char pad0[0x94];
    u16 callbackKind;
};
_Static_assert(sizeof(struct EffectModel) == 150, "pack record");
struct EffectMotion;
struct EffectMotion {
    CharacterScreenCell gravity;
    CharacterScreenCell speed;
    u16 bounceEnergy;
    u16 groundFriction;
    u16 airFriction;
    u16 waterFriction;
    u16 acceleration; /* 0x10: encoded, Menu_ExpandFloatHighWord_RuntimeDeclarations */
    u16 speedLimit; /* 0x12: encoded, Menu_ExpandFloatHighWord_RuntimeDeclarations */
    u16 collisionReach; /* 0x14: encoded, the reach the particle sweeps the world with (InstHdr_GetActorReach) */
};
/* CROMParticlePhysics_t in packaging/native/inst_cart_layouts.c: widths 4 4 then seven 2 = 22 bytes. */
_Static_assert(sizeof(struct EffectMotion) == 22, "pack particle physics record");
_Static_assert(offsetof(struct EffectMotion, collisionReach) == 0x14, "pack particle physics record");
struct EffectParams;
struct EffectParams {
    s16 lifeBase;
    s16 lifeRange;
    s8 chance;
    s8 groupMode;
    s8 countBase;
    s8 countRange;
    s8 listIndex;
    char pad9[2];
    s8 animationParameter;
    char padC;
    s8 emitSpread;
    s8 attachmentMode;
    char pad0F; /* 0x0F: last byte of the 16 byte record, never read */
};
/* CROMParticleGeneral_t in packaging/native/inst_cart_layouts.c: widths 2 2 then twelve 1 = 16 bytes. */
_Static_assert(sizeof(struct EffectParams) == 16, "pack particle general record");
_Static_assert(offsetof(struct EffectParams, listIndex) == 0x08, "pack particle general record");
_Static_assert(offsetof(struct EffectParams, animationParameter) == 0x0B, "pack particle general record");
_Static_assert(offsetof(struct EffectParams, emitSpread) == 0x0D, "pack particle general record");
_Static_assert(offsetof(struct EffectParams, attachmentMode) == 0x0E, "pack particle general record");
struct CROMParticleColor_t;
struct EffectEntry;
struct EffectModel;
struct EffectMotion;
struct EffectParams;
/* A particle effect record of pack section 2 (CROMParticleEffect_t in packaging/native/inst_cart_layouts.c).
 * Each *Ref is a byte offset into pack section 0, zero when the effect has no such part. */
struct EffectEntry {
    u32 flags;
    s16 textureId;
    s8 ribbonId;
    s8 lightId;
    s8 alphaMode; /* 0x08: CROMParticleEffect_t m_Playback */
    u8 instanceBehavior;
    u8 wallBehavior; /* 0x0A: m_WallBehavior */
    u8 groundBehavior;
    s16 sound;
    s16 steeringAngleLimit; /* 0x0E */
    s16 playerContactRadius; /* 0x10 */
    u8 playerMask;
    char pad13;
    s32 rangeModeFlag; /* 0x14: resolved model resource key */
    u32 impactRef;     /* 0x18: section 0 offset to impact events */
    u32 offsetRef;     /* 0x1C */
    u32 rotationRef;   /* 0x20 */
    u32 scaleRef;      /* 0x24: section 0 offset to scaling/shadow */
    u32 directionRef;  /* 0x28 */
    u32 sineWaveRef;   /* 0x2C: section 0 offset to sine wave */
    u32 physicsRef;    /* 0x30: section 0 offset to motion/ballistic params */
    u32 colorRef;      /* 0x34: section 0 offset to color table */
    u32 generalRef;    /* 0x38: section 0 offset to general/fade params */
};
_Static_assert(sizeof(EffectEntry) == 60, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, steeringAngleLimit) == 0x0E, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, playerContactRadius) == 0x10, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, playerMask) == 0x12, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, rangeModeFlag) == 0x14, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, impactRef) == 0x18, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, physicsRef) == 0x30, "pack particle effect record");
_Static_assert(offsetof(EffectEntry, generalRef) == 0x38, "pack particle effect record");
/* Pack section 2 of a particle effect resource: a header word, the record count and the records. */
struct EffectBlock;
struct EffectBlock {
    s32 header;
    s32 count;
    EffectEntry entries[1];
};
_Static_assert(sizeof(EffectBlock) == 68, "pack particle effect block");
_Static_assert(offsetof(EffectBlock, entries) == 8, "pack particle effect block");
#include "COMMON/CCOLLISIONINFO2_T.H"
struct EffectEntry;
struct EffectSystem;
struct Ent;
struct FrontendArchiveHandleView;

#include "MENU/FRAME_SEQUENCE.H"
struct ParticleEffectRelocationSlot {
    s32 index; /* as stored in the pack */
    s32 indexHigh;
    char pad8[0x30];
};
_Static_assert(sizeof(struct ParticleEffectRelocationSlot) == 56, "particle effect relocation slot record");
struct ParticleEffectRelocationFrame;

struct GameplayCamera;
struct Init;
struct Init {
    s32 id;
    CVector3 position;
    f32 radius;
    u16 kind;
    u16 index;
    u16 flags;
    u16 extra;
    u16 model;
    s8 angle;
};
struct TrackOpacityKey;
struct TrackOpacityKey {
    char pad0[0xC];
    f32 value;
    f32 time;
};
_Static_assert(sizeof(struct TrackOpacityKey) == 20, "pack record");
struct SceneLoadResourcesView;
struct ParamsParticleApplyDirectionalAcceleration;
struct ParamsParticleApplyDirectionalAcceleration {
    char pad[16];
    u16 accel;
    u16 limit;
};
/* The directional acceleration parameters of a particle descriptor (effect pack section): 16 + 2 + 2 = 20 bytes. */
_Static_assert(sizeof(struct ParamsParticleApplyDirectionalAcceleration) == 20, "directional acceleration record");
struct ParamsParticleApplyDirectionalAcceleration;
struct ListScreenModel;
struct ListScreenModel {
    char data[192];
};
struct PlayerCountSettingsSlotView;
struct Variable;
struct Variable {
    int reservedWord;
    unsigned int valueType;
    float minimum;
    float maximum;
    float step;
    int reserved14;
    void *accessor;
#line 4056
};
struct Variable;
struct CacheEvictionNode;
struct CacheEvictionNode {
    u8 *start;
    u32 end; /* bytes from start */
    s32 reserved8;
    u32 flags;
    s32 stamp; /* 0x10: last-use tick */
    void *owner, *older, *newer, *previous;
    void *next;
#line 4104
};
struct OSTimer_s;

struct Label;
struct SceneTriggerQueueOwner;
struct PakNotesMenuItem;
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
struct TrackerAimActorView;
struct Player1680;
struct PlayerList;
struct PlayerList {
    void *handle;
#line 4262
    void *players;
#line 4263
    int count;
};
struct AudioSoundPlayerOwnerView;
struct AudioSelectedHandleView;
struct ResourceHandleView;
struct ResourceHandleView {
    void *handle;
#line 4327
    s32 reserved4;
    u32 flags;
};
struct ResultsHeadingName;
struct ResultsHeadingName {
    void *text;
#line 4333
};
struct ResultsHeadingName;
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/SHAREDCALLBACK5.H"
struct Body;
struct Character;
struct Mode;
struct Model;
struct Profile;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct Body;
struct Character;
struct Mode;
struct Model;
struct Profile;
struct Settings;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;
struct Body;
struct Character;
struct Mode;
struct Model;
struct Profile;
struct Settings;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;
struct Shared_PosePartEntry;
struct Shared_PosePartEntry {
    char pad0[0x64];
    union {
        struct {
            s8 parent;
            u8 flags;
        } b;
        struct {
            u32 parent : 8;
            u32 kind : 2;
            u32 phase : 3;
            u32 still : 1;
            u32 sway : 2;
        } f;
    } u;
};
_Static_assert(sizeof(Shared_PosePartEntry) == 0x68, "pose part record");
struct Shared_PosePartTable;
struct Shared_PosePartTable {
    s32 stride;
    s32 count;
    u8 data[1];
};
/* Model attachment table: a stride word and a record count, then count records of stride bytes at offset 8
 * (Geometry_ModelAttachments readers index data[i * stride]). The one byte placeholder pads the struct to 12. */
_Static_assert(sizeof(Shared_PosePartTable) == 12, "pose part table record");
_Static_assert(offsetof(Shared_PosePartTable, count) == 4, "pose part table record");
_Static_assert(offsetof(Shared_PosePartTable, data) == 8, "pose part table record");
struct Shared_PoseModel;
struct Shared_PoseModel {
    s32 kind;
    char pad4[0x34];
    f32 verticalOffset;
};
_Static_assert(sizeof(struct Shared_PoseModel) == 60, "pack record");

struct Shared_PoseContext;
struct Shared_PoseContext {
    void *part;
#line 4561
    s32 index;
    void *actor;
#line 4563
    void *handle;
    void *mtx;
#line 4565
    void *parts;
#line 4566
    void *modelPack;
#line 4567
    void *model;
    void *animA;
#line 4569
    void *animB;
#line 4570
};
struct SlotDialog;
struct SlotDialog {
    void *root, *main, *absent, *unavailable, *prompt;
    s32 elapsed;
    s32 state;
    s32 ready;
    char text[128];
};
struct Spawn;
struct PlayerCountScreenState;
struct PlayerCountScreenState {
    void *menu;
    void *button;
    void *window;
#line 4599
    s32 delay;
    s32 target;
    char text[12];
    s32 value;
};
struct StyleNextState;
struct StyleNextState {
    char a[20];
    s32 item;
    void *label;
#line 4610
    char text[1];
};
struct TextBoundsFont;
struct TextBoundsRecord23;
struct TextBoundsText;
struct TextBoundsText {
    s32 value;
    s16 mode;
    s16 reserved;
    s32 flags;
    s16 x; /* 0x0C */
    s16 y; /* 0x0E */
    s32 reserved10;
    void *text;
#line 4649
    void *handlers;
#line 4650
    s32 spacing;
    s32 reserved20;
    void *descriptor;
#line 4653
};
struct ItemDef;
struct ChannelPitchMotionView;
struct ViewChannelUpdateVoicePitch;
struct VoiceChannelUpdateVoicePan;
struct Vtx_t;
struct Vtx_t {
    s16 ob[3];
    u16 flag;
    s16 tc[2];
    u8 cn[4];
};
struct Vtx_tn;
struct Vtx_tn {
    s16 ob[3];
    u16 flag;
    s16 tc[2];
    s8 n[3];
    u8 a;
};
union Vtx10;
struct WeaponMenuPlayer;
struct t_dldc;
typedef signed int ( *WidgetCallback)(void *, struct t_dldc);
struct EntrySmosSetFocusedElement;
union du;
union du {
    struct {
        unsigned int hi;
        unsigned int lo;
    } word;
    double d;
};
union fu;
union fu {
    unsigned int i;
    float f;
};
struct QueuedModelInstance;
struct ScreenMenuFinishTabOptionsTransition;
struct LevelActor;

struct ActorPakEnterPlayerOptions;
typedef struct ActorPakEnterPlayerOptions ActorPakEnterPlayerOptions;
struct Behaviour;
typedef struct Behaviour Behaviour;
struct Body;
typedef struct Body Body;
struct Descriptor;
typedef struct Descriptor Descriptor;
struct ActorActionDescriptor;
typedef struct ActorActionDescriptor ActorActionDescriptor;
struct StaticModelMaterialDescriptor;
typedef struct StaticModelMaterialDescriptor StaticModelMaterialDescriptor;
struct Flagged;
typedef struct Flagged Flagged;
struct ImageHeader;
typedef struct ImageHeader ImageHeader;
struct Kind;
typedef struct Kind Kind;
struct CROMLevel_t;
struct LinkTable;
typedef struct LinkTable LinkTable;
struct Messages;
typedef struct Messages Messages;
struct Mode;
typedef struct Mode Mode;
struct ObjMenuUpdateSixChoiceMenu;
typedef struct ObjMenuUpdateSixChoiceMenu ObjMenuUpdateSixChoiceMenu;
struct ProfileModeSelectionPlayer;
typedef struct ProfileModeSelectionPlayer ProfileModeSelectionPlayer;
struct OwnerPakBeginProfileLoad;
typedef struct OwnerPakBeginProfileLoad OwnerPakBeginProfileLoad;
struct PlayerProfileView;
typedef struct PlayerProfileView PlayerProfileView;
struct AudioScene;
typedef struct AudioScene AudioScene;
struct Scores;
typedef struct Scores Scores;
struct Shared_ParticleColors;
typedef struct Shared_ParticleColors Shared_ParticleColors;
struct Shared_ParticleFade;
typedef struct Shared_ParticleFade Shared_ParticleFade;
struct StateInfo;
typedef struct StateInfo StateInfo;
struct CROMSwoosh_t;
struct WidgetFrontendUpdateSliderGeometry;
typedef struct WidgetFrontendUpdateSliderGeometry WidgetFrontendUpdateSliderGeometry;
#if defined(__has_include)
#endif
#endif
