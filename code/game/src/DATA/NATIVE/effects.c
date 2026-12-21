#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/RESIDENTSTATE.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/RESOURCE_CACHE.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/SCHEDULER_OPERATIONS.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/GROUP.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/CONTROL.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "OVLGAME/RENDER_BUFFER_RESOURCES.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"

void *g_fragTagObjectiveActor;
s32 g_ctfWaitingPlayerFlag;
void *g_playerSequenceActor;
UnitVtx g_playerAimMarkerVertices[5];
s32 g_playerTrackFiftyRequest;
UnitVtx g_playerDeathEffectVertices[8];
u8 g_playerSequenceSavedViewBytes[4];

UnitVtx g_weaponRedMarkerVertices[4];
unsigned char g_portalDefaultCollisionQuery[64];
unsigned char g_portalModeCollisionQuery[32];
unsigned char g_portalNoModelFlagCollisionQuery[32];
struct CCollisionInfo2_t g_effectRenderDefaults;
struct CollisionQuery g_portalAlternateCollisionQuery;
int g_damageShieldSelection;
Shield g_damageFallbackShield;
u8 g_particleAttachmentModeFlags;
void *g_collisionProbeActorOne;
unsigned char g_particlePrimaryContactPosition[12];
int g_particlePrimaryContactRoom;
unsigned char g_particleSecondaryContactPosition[16];
unsigned char g_particleTertiaryContactPosition[12];
int g_particleContactMode;
CVector3 g_particleZeroVector;
CVector3 g_particleSharedInitialDirection;
int g_playerMovementRuleMode;
u8 g_particleOwnerEffectFlags[72];
CCollisionInfo2_t g_primaryCollisionContext;
CCollisionInfo2_t g_globalGameplayFlags;
CCollisionInfo2_t g_secondaryCollisionContext;
float g_motionTrackFrameScale;
s32 g_motionTrackDecodeRotation;
s32 g_motionTrackDecodeTranslation;
float g_motionTrackDecodeRangeStart;
f32 g_motionTrackDecodeRangeEnd;
s32 g_motionTrackSourceFrameCount;
s32 g_motionTrackRotationFrameCount;
s32 g_creditsControllerButtons;
UnitLight g_pointLightBuffer[64];
Shield g_damageBoneBoundsShield;
int g_geometryViewEffect;
s32 g_modelBatchPass;
void *g_opaqueMaterialGroupTree;
void *g_opaqueMaterialGroupList;
s32 g_materialInstanceCount;
s32 g_materialGroupCount;
void *g_translucentMaterialGroupTree;
s32 g_modelInstanceQueueCount;
void *g_translucentMaterialGroupList;
void * g_modelBatchResource;
GeometryModelInstanceEntry g_materialInstances[1000];
NodeGeometryGroupModelInstances g_materialGroups[120];
s32 g_modelBatchResourceCount;
void * g_modelBatchResources[256];
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
struct QueuedModelInstance g_modelInstanceQueue[32];
CVector3 g_cachedSurfaceNormal;
f32 g_regionNormalDefaultUpY;
s32 g_regionNormalDefaultUpZ;
f32 g_particleYawMatrixScratch[16];
float g_loadingViewMatricesUsRev1[172];
s32 g_creditsCurrentLine;

u32 g_actorParticleEffectSystem[16133];
IntrusiveList g_lensFlareSources;
void *g_particleLinkedAttachmentEffect;
u64 g_modelEffectPool[1920];
void *g_effectPoolFreeHead;
void *g_effectPoolActiveHead;
void *g_effectPoolActiveTail;
u64 g_sceneEffectPool[3040];
float g_sceneMinimumActorHeight;
u64 g_dynamicLightPool[29];
int g_persistedOptionUnlockFlags;
#include "COMMON/OBJRECAT18V6.H"
struct RibbonWorld g_actorParticleScene;
int g_playerEyeMarkerAngle;
CVector3 g_spawnReferencePosition;
void *g_spawnReferenceFloorPolygon;
u32 g_uiPointTransform[253];
int g_playerAlternateActionModifierEnabled;
u8 g_playerHudSpriteMode;
u8 g_particleSpriteViewMode;
u8 g_motionVisibilitySettings;
u8 g_playerAimHudEnabled;
u8 g_gameplayRoundState[24];
u8 g_simpleObjectPauseState[12];
struct MemoryUsageStats g_playerRoundEndSignal;
s32 g_teamScoringEnabled;
s32 g_teamScores[10];
s32 g_resultExitPending;
int g_fragTagSelectionClearedFlag;
int g_playerRespawnHealth;
s32 g_fragTagSelectSoundVariant;
s32 g_fragTagSelectionState;
s32 g_resultReplayPending;
s32 g_selectedProfileHealthOptionEnabled;
s32 g_creditsSkipRequested;
s32 g_introSelectionState;
float g_creditsLineTimer;
float g_creditsScrollPosition;
s8 g_artsendTextureViewerState;
s32 g_artsendTextureViewerReservedWord;
ResidentState g_artsendTextureSelection;
s32 g_artsendTextureSelectionIndex;
s32 g_artsendTextureFrameSelection;
s32 g_artsendTextureSelectionChanged;
ResidentSlot g_artsendTextureViewerOverridesOff;
void *g_artsendSelectedTextureResource;
s32 g_artsendActionMappingSelection;
s32 g_artsendTextureResetWordOne;
int g_artsendTextureResetWordTwo;
s32 g_artsendTextureViewerEntryTable;
s32 g_artsendTextureViewerTextureTable;
s32 g_artsendTextureViewerPaletteTable;
s32 g_artsendTextureViewerFrameCount;
s32 g_textureFrameCacheFrame;
s32 g_textureFrameCacheVariation;
s32 g_textureFrameCacheWrapS;
s32 g_textureFrameCacheWrapT;
int g_xplusSortElementSize;
int g_xplusSortPartitionThreshold;
int g_xplusSortMedianThreshold;
void *g_xplusSortComparator;
void *g_textGlyphBuffer;
int g_textGlyphSpacing;
s32 g_textLineHeight;
s32 g_textVerticalOffset;
s32 g_textBatchCount;
BatchRec g_textBatches[16];
int g_textBatchFontId;
s32 g_textBatchStyle;
FileHeader g_frontendResourceFilename;
unsigned char g_frontendResourceTextureCount[4];
void *g_frontendResourceTextures;
void *g_frontendResourceTextureTimers;
void * g_frontendResourceImagePool[1];
unsigned char g_frontendResourceFontCount[8];
void *g_frontendResourceFonts;
unsigned char g_combineRenderSwitches[5 * sizeof(int)] __attribute__((aligned(4)));
int g_combineTexturingEnabled;
int g_primitiveRenderFlagSelect30000;
Preset g_achievementPresetCopy;
Shared_MenuReply g_selectionMessageReply;
s32 g_encodedCheatCharacterIndex;
