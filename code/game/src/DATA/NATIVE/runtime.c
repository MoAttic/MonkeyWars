#include "COMMON/ITEMRECAT20V1.H"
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
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "RENDER/RESIDENT_TEXTURE_MENU_VIEWS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "OVLGAME/RENDER_BUFFER_RESOURCES.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"

void * g_sceneSpecialActorTables[10];
u64 g_sceneCollisionStorage[0x5000 / 8];
u64 g_worldSnapshotNoteData[22528 / 8];
int g_playerHitCounts[8];
int g_playerCountedShots[28];
Box g_cameraVolumeBounds;
Box g_cameraClipBounds;
ViewFlags g_cameraRenderFlagState;
f32 g_cameraFramingTransitionTimer;
struct PagerState g_resourcePager;
SlotVirtualReleaseVirtualRegion g_pagerPageMappings[24];
union PagerSlotLookupStorage g_pagerSlotLookupStorage;
u64 g_pagerPendingQueue[42];
void *g_pagerLruHead;
void *g_pagerLruTail;
ControllerInitStatusBytes g_pagerTlbSlots[6];
Region g_pagerFirstRegion;
u16 g_pagerPageCounters[44];
void *g_collisionCurrentActor;
unsigned char g_particleCollisionProbeResult[32];
struct CollisionInfo g_defaultProbeMotionSettings;
unsigned char g_playerCollisionProbe[128];
Shape g_collisionSurfaceExcludedFromTrace;
u32 g_collisionNoDetachSettingsSecond[8];
void *g_currentActorInstance;
unsigned char g_particleContactState[12];
unsigned char g_supportingPlatformCollisionQuery[160];
u64 g_defaultActorCollisionInfo[4];
struct ResMgr g_resourceCacheManager;
void *g_resourceFreeNodeStack;
void *g_resourceAllocationCandidate;
IntrusiveList g_resourceRecencyList;
void *g_resourceCompactionEntries;
IntrusiveList g_resourcesByAddress;
int g_resourceSlotProtected[2];
int g_resourceSlotOwners[2];
int g_resourceSlotLockState;
u64 g_resourceCompletionWorkerStack[256];
IntrusiveList g_resourceAvailableRequests;
IntrusiveList g_resourcePendingRequests;
IntrusiveList g_resourceCompletionRequests;
s32 g_resourceSlotActivity[2];
s32 g_resourceFreeNodeCount;
OSMesgQueue g_resourceHeapLockQueue;
int g_resourceHeapLockUsers;
ResourceManagerState g_resourceActivityState;
s32 g_resourceCacheFrameStamp[4];
u32 g_resourceHashEvenIndexMask;
void *g_resourceHashBuckets;
s32 g_resourceHashIndexMask;
struct CartridgeReadWorker g_cartridgeReadWorker;
int g_audioSampleRomBase;
void *g_audioHeap;
struct RumbleEffectNode g_controllerRumbleNodes[8];
struct ControllerProfile g_botControllerProfile;
OSMesg g_controllerAccessMessages[1];
s32 g_controllerPakProbePending[4];
short g_firstConnectedControllerPort;
u8 g_controllerPakStatusBytes[4];
int g_controllerPakState[4];
s32 g_controllerPakReinitializePending[6];
Snapshot g_controllerActorSnapshot;
s32 g_pointLightBufferOffset;
float g_geometryInitialScaleMatrix[16];
void *g_displayListCursor;
f32 g_turretAimSine;
CVector3 g_cachedCeilingCrossProduct;
CVector3 g_regionCachedEdgeCross;
CVector3 g_regionCachedUnitNormal;
ActorDefinitionHeader g_particleActorDefinition;
f32 g_particlePitchMatrixScratch[16];
unsigned char g_particleSpriteVertices[72];
EffectDefinitionBounds g_boundedEffectDefinition;
ActorDefinitionHeader g_defaultEffectDefinition;
void *g_navigationPlatformActors;
s32 g_navigationPlatformActorCount;
void * g_playerAimCandidateActors[194];
IntrusiveList g_sceneEffectSpawnList;
IntrusiveList g_spawnedActorList;
u8 g_activeLinkSequenceId[8];
struct MemoryUsageStats g_activeSequenceTargetFound;
u32 g_nearestPlacedObjectResult[5];
unsigned char g_activeActorKind[24];
struct CNavData_t g_navigationGraph;
#include "SCENE/SCENEFONTRESOURCES.H"
Shared_SceneFontResources g_tutorialStatusBars;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];
#include "COMMON/SHARED_OPTIONSSCREEN.H"
_Alignas(Shared_MenuData) unsigned char g_playerViewRenderContext[sizeof(Shared_MenuData)];
void *g_gamePlayerAndMenuState;
int g_playerCount;
void * g_transientPlayerList;
GameState g_gameStateBlock;
unsigned char g_playerWeaponClassMode[8];
unsigned char g_fallbackScreenMessageEmitter[56];
u32 g_mode4TextureEffectState[16];
void *g_matchEndingTeamWheelClose;
IntrusiveList g_cameraShakeEffectList;
u8 g_menuOptionAvailabilityFlags[4];

u8 g_playerSettings[4 * 128];
struct CGameStatus_t g_matchRoundCounters;
s32 g_attractTimeoutEnabled;
unsigned long long g_previousFrameSystemTime;
int g_frameTimingTicks;
OSMesgQueue g_gameSchedulerMessageQueue;
int g_frontendEntryState;
Vtx g_particleQuadVertices[4];
OSSched g_systemScheduler;
UnitVp g_fullScreenViewports[2];
float g_skyEffectProjectionMatrix[16];
s32 g_pakRequestLatched;
int g_gameModeTransitionFrames;
s32 g_pakProbeRequested;
OSMesg g_gameSchedulerMessages[4096];
void *g_gameSchedulerMessage;
OSScClientWork g_gameSchedulerClient;
s32 g_pakScanActive;
void *g_currentTaskFrame;
s32 g_pakUsable;
s32 g_pakRecheckRequested;
struct ArtsendTextureMenuState g_artsendTextureViewer;
s32 g_menuEventCount;
int g_screenDrawWidth;
int g_screenDrawHeight;
void * g_screenDefaultFocus;
int g_menuScreenOwnerOverride;
int g_dispatchingScreenOwner;
int g_menuElementLoadPeak;
s32 g_menuElementLoadCount;
void *g_controllerEventState;
s32 g_frameHeapBufferIndex;
s32 g_frameHeapBufferBytes;
uintptr_t g_frameHeapLowMarks[16];
s32 g_frameHeapMarkDepth;
uintptr_t g_frameHeapHighCursor;
uintptr_t g_frameHeapLowCursor;
u8 g_onScreenFontTextureStorage[144];
s32 g_creditsTextDrawingEnabled;
u64 g_systemClockFrequency;
void *g_audioContextHeapBuffer;
s32 g_graphicsMicrocodeTextSize;
void *g_graphicsMicrocodeDataSize;
uintptr_t g_secondaryDisplayListBufferZero;
uintptr_t g_secondaryDisplayListBufferOne;
struct RenderBufferResources g_renderResourceRecord;
void *g_depthImageBuffer;
int g_audioContextHeapBytes;
void * g_colorImageBuffers[3];
struct CacheResourceBlockView g_frontendClipBounds;
struct t_resource g_frontendResourceState;
BufferPool g_frontendResourceScreenCount;
void *g_frontendResourceScreenFlags;
struct PlayerJoinRequestEntry g_joinRequestEntries[3];
struct Cup g_scenarioCupProgress;
LevelGoal g_currentResultMode;
s32 g_initialMatchStartPending;
u8 g_pagerPageStorage[24 * 4096];
