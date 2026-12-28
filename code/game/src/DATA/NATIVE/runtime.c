#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/RESOURCE_CACHE.H"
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
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "PORT/NET_SEAM.H"
#include "qcommon/com_seat.h"

u64 g_sceneCollisionStorage[0x5000 / 8];
u64 g_worldSnapshotNoteData[22528 / 8];
int g_playerHitCounts[COM_SEAT_MAX];
int g_playerCountedShots[28];
Box g_cameraVolumeBounds;
Box g_stepVolumeBounds;
const NetSeam *g_netSeam;
Box g_cameraClipBounds;
ViewFlags g_cameraRenderFlagState;
f32 g_cameraFramingTransitionTimer;
CollisionResult *g_collisionCurrentActor;
struct ResMgr g_resourceCacheManager;
void *g_resourceFreeNodeStack;
void *g_resourceAllocationCandidate;
IntrusiveList g_resourceRecencyList;
IntrusiveList g_resourcesByAddress;
int g_resourceSlotOwners[2];
IntrusiveList g_resourceAvailableRequests;
IntrusiveList g_resourcePendingRequests;
IntrusiveList g_resourceCompletionRequests;
s32 g_resourceSlotActivity[2];
s32 g_resourceFreeNodeCount;
ResourceManagerState g_resourceActivityState;
u32 g_resourceHashEvenIndexMask;
void *g_resourceHashBuckets;
s32 g_resourceHashIndexMask;
struct RumbleEffectNode g_controllerRumbleNodes[8];
struct ControllerProfile g_botControllerProfile;
s32 g_controllerPakProbePending[4];
short g_firstConnectedControllerPort;
int g_controllerPakState[4];
s32 g_controllerPakReinitializePending[6];
Snapshot g_controllerActorSnapshot;
s32 g_pointLightBufferOffset;
float g_geometryInitialScaleMatrix[16];
f32 g_turretAimSine;
CVector3 g_cachedCeilingCrossProduct;
CVector3 g_regionCachedEdgeCross;
CVector3 g_regionCachedUnitNormal;
ParticleActorDefinition g_particleActorDefinition;
f32 g_particlePitchMatrixScratch[16];
EffectDefinitionBounds g_boundedEffectDefinition;
EffectDefinitionBounds g_defaultEffectDefinition;
struct MemoryUsageStats g_activeSequenceTargetFound;
u32 g_nearestPlacedObjectResult[5];
struct CNavData_t g_navigationGraph;
#include "SCENE/SCENEFONTRESOURCES.H"
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];
#include "COMMON/SHARED_OPTIONSSCREEN.H"
GameState g_gameStateBlock;
u32 g_mode4TextureEffectState[16];
IntrusiveList g_cameraShakeEffectList;

int g_frontendEntryState;
Vtx g_particleQuadVertices[4];
float g_skyEffectProjectionMatrix[16];
s32 g_pakRequestLatched;
int g_gameModeTransitionFrames;
s32 g_pakProbeRequested;
s32 g_pakScanActive;
struct Frame *g_currentTaskFrame;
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
u8 g_onScreenFontTextureStorage[144];
s32 g_creditsTextDrawingEnabled;
struct t_resource g_frontendResourceState;
void *g_frontendResourceScreenFlags;
/* No bot waits for a seat: an entry with an id of 0 or more is one. */
#define EMPTY_REQUESTS {.id = -1}, {.id = -1}, {.id = -1}, {.id = -1}
struct PlayerJoinRequestEntry g_joinRequestEntries[] = {EMPTY_REQUESTS, EMPTY_REQUESTS, EMPTY_REQUESTS, EMPTY_REQUESTS};
static_assert(sizeof g_joinRequestEntries / sizeof g_joinRequestEntries[0] == JOIN_REQUESTS);
#undef EMPTY_REQUESTS
struct Cup g_scenarioCupProgress;
LevelGoal g_currentResultMode;
s32 g_initialMatchStartPending;
