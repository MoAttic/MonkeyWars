#ifndef COMMON_RUNTIME_GLOBALS_H
#define COMMON_RUNTIME_GLOBALS_H
/* The records of the DATA tables and the canonical declaration of every global another unit reads. A unit that only
   needs a global includes this header, never the whole of RUNTIME_DECLARATIONS.H. */
#include <stddef.h>
#include <stdarg.h>
#include "COMMON/LONE/PARTICLE_PITCH_MATRIX_SCRATCH.H"
#include "COMMON/LONE/SCREEN_MESSAGE_ALLOCATION_LABEL.H"
#include "COMMON/LONE/FRONTEND_VIEWPORT_WIDTH.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/SESSION_STATE.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "SCENE/SCENEFONTRESOURCES.H"

/* Records of the DATA tables below, declared once here. */
/* A reward tier row: the character id and its name text in every language, indexed by language. */
typedef struct RewardTierRow {
    s32 id;
    const char *const *text;
} RewardTierRow;
/* A contact effect table row: the handler and its delivery flags. */
typedef struct EffectCallbackRow {
    void *handler;
    u32 flags;
} EffectCallbackRow;
/* A weapon action table row. */
struct WeaponAction {
    s16 action;
};
/* An ammo pickup definition row: its source word, the id and ammo drop halfwords, and its apply handler. */
struct PickupAmmoRecord {
    u32 w0;
    u16 h1[8];
    uintptr_t w2;
};
struct EmacRecord;
/* A loadout menu row: the item, its name text id, the weapon kind and its label text. */
typedef struct EquipEntry {
    s32 item;
    s32 resource;
    s32 kind;
    const char *label;
} EquipEntry;
/* One multiplayer name entry spinner: its value, repeat timer, character count and the entered text. */
struct NameSpinnerEntry {
    s32 value;
    f32 timer;
    s32 count;
    u8 text[12];
};
/* A player panel clip rectangle in screen pixels. */
typedef struct MenuScissorRect {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
} MenuScissorRect;
/* A particle sprite quad vertex: position, flag, texture coordinates and color. */
typedef struct SpriteVertex {
    s16 x;
    s16 y;
    s16 z;
    s16 flag;
    s16 s;
    s16 t;
    u8 color[4];
} SpriteVertex;
/* A character roster row: the character key, the character index that picks its preview model and its unlock flag,
   and the preview scale, turn, position and flags for each of the four players. */
typedef struct CharacterRosterRow {
    s32 key;
    s32 characterIndex;
    f32 scale[4];
    f32 rotationY[4];
    CVector3 position[4];
    s32 flags[4];
} CharacterRosterRow;
/* The collision result the probes fill: the actor hit, the probe origin and the hit matrix, the bone bounds the hit
   took, the hit of each probe kind with its position, the probe direction, the contact point and normal and the
   surface kind. */
typedef struct CollisionResult {
    void *actor;
    CVector3 origin;
    s32 matrixIndex;
    Shield bounds;
    s32 pointHit;
    CVector3 pointHitPosition;
    s32 materialHit;
    CVector3 materialHitPosition;
    s32 surfaceHitKind;
    s32 spaceHit;
    CVector3 spaceHitPosition;
    s32 typedHit;
    CVector3 typedHitPosition;
    CVector3 direction;
    CVector3 point;
    CVector3 normal;
    s32 kind;
} CollisionResult;
/* The render class of the frame: class mode 1 takes the high detail weapon, particle and shadow paths, and the
   alternate view draws the HUD with its own perspective. */
typedef struct RenderClassMode {
    s32 classMode;
    s32 alternateViewEnabled;
} RenderClassMode;
/* The special actors a level load records: the platform actors, the four primary actors with the primary model
   actor, and the secondary model actor. */
typedef struct SceneSpecialActors {
    LevelActor *platformActors[10];
    LevelActor *primaryActors[4];
    LevelActor *primaryModelActor;
    LevelActor *secondaryModelActor;
} SceneSpecialActors;
struct MeshMaterial;
struct CCollisionInfo2_t;
struct EffectSystem;
struct GameplayCamera;
struct SharedPlayer;

/* The canonical declaration of every global another unit reads. Each is typed as its definition: no use site
   retypes one. */
extern s32 g_activeActorKind;
extern s32 g_activeLinkSequenceId;
extern struct EffectSystem g_actorParticleEffectSystem;
extern const char g_animationText[10];
extern unsigned int g_arenaCompatibilityTable[192];
extern void *g_artsendSelectedTextureResource;
extern unsigned char g_audioDmaCacheEntries[];
extern const float g_barrelFlaggedEffectRandomRanges[4];
extern const char g_binariesIndexText[15];
extern const char g_bloodlustWeaponData[22];
extern const char g_cartridgeIndex[16];
extern const char g_cinemasIndexText[14];
extern CollisionResult *g_collisionCurrentActor;
extern struct ControllerProfile g_combinedControllerProfile;
extern s32 g_combineRenderSwitches[5];
extern const char g_constructBlLevelDataIndex[37];
extern struct ControllerProfile g_controllerProfiles[4];
extern struct RumbleNodePoolView g_controllerRumblePool;
extern CollisionResult g_currentActorInstance;
extern void *g_currentStagePreset;
extern const unsigned char g_curves[7];
extern int g_defaultCameraSurfaceType;
extern struct CCollisionInfo2_t g_defaultProbeMotionSettings;
extern f32 g_directionMatrixUnitConstants_de[2];
extern EffectCallbackRow g_effectCallbackFlags[37];
extern float g_effectContributionInitialScale[2];
#if defined(VERSION_US_REV1)
extern struct EmacRecord g_emacText;
#elif defined(VERSION_EU)
extern unsigned short g_emacText[14];
#else
extern unsigned int g_emacText[7];
#endif
extern struct GameplayCamera g_fallbackScreenMessageEmitter;
extern float g_frameElapsedTime;
extern CharacterRosterRow g_frontendKeyEntries[17];
extern const char g_gameObjectAnimIndexText[18];
extern void *g_gameplayCameraList;
extern Shared_Game g_gameSettings;
extern const char g_graphicsetIndex[17];
extern const char g_graphicsetType[16];
extern const char g_linkGroupTypes[17];
extern EquipEntry g_loadoutColumnFourItems[3];
extern EquipEntry g_loadoutColumnOneItems[4];
extern EquipEntry g_loadoutWeaponItems[8];
extern const char g_loadSavePersistentData[26];
extern struct Profile g_localPlayerProfiles[4];
extern void *g_matchOptionsCursorLabelThird;
extern struct CGameStatus_t g_matchRoundCounters;
extern unsigned char g_materialIntensityMaskTexture[256];
extern f32 g_menuModelFillColor[5];
extern s32 g_menuOptionAvailabilityFlags;
extern MenuScissorRect g_menuPlayerScissorRects[4];
extern struct NameSpinnerEntry g_multiplayerNameEntryStates[4];
extern struct CNavData_t g_navigationGraph;
extern const char g_objectsIndex[14];
extern const char g_pakFormatInt06[5];
extern const char g_pakPakStateNoteName[16];
extern struct CCollisionInfo2_t g_particleCollisionProbeResult;
extern const char g_particleEffects[17];
extern CVector3 g_particlePrimaryContactPosition;
extern int g_particlePrimaryContactRoom;
extern CVector3 g_particleSecondaryContactPosition;
extern SpriteVertex g_particleSpriteVertices[4];
extern const char g_particleSwooshes[18];
extern CVector3 g_particleTertiaryContactPosition;
extern struct PickupAmmoRecord g_pickupAmmoDefinitions[16];
extern struct CCollisionInfo2_t g_playerCollisionProbe;
extern f32 g_playerDamageAndDistanceConstants;
extern int g_playerDeathEffectModelIds[2];
extern unsigned char g_playerPartnerNameFallback[150];
extern struct ActionState g_playerSpecialAnimationTable[];
extern const float g_playerSwimConstants[34];
extern RenderClassMode g_playerWeaponClassMode;
extern struct CCollisionInfo2_t g_portalAlternateCollisionQuery;
extern struct CCollisionInfo2_t g_portalDefaultCollisionQuery;
extern struct CCollisionInfo2_t g_portalModeCollisionQuery;
extern struct CCollisionInfo2_t g_portalNoModelFlagCollisionQuery;
extern ResourceManagerState g_resourceActivityState;
extern s32 g_resourceCacheFrameStamp[4];
extern u32 g_resourceHashEvenIndexMask;
extern RewardTierRow g_rewardItemTiers[51];
extern s32 g_rewardScoreBudgets[5][5];
extern const char g_rumbleLabels[21];
extern SceneSpecialActors g_sceneSpecialActorTables;
extern char *g_screenMessageSubstitutionReplacement;
extern Shared_MenuReply g_selectionMessageReply;
extern s32 g_simpleObjectPauseState;
extern const char g_statObjectIndexText[];
extern struct CCollisionInfo2_t g_supportingPlatformCollisionQuery;
extern const char g_textureSetsIndex[19];
extern struct MeshMaterial g_tintedModelSharedMaterial;
extern struct SharedPlayer *g_transientPlayerList;
extern struct FontStyle g_tutorialStatusBars;
extern const char g_unitScaleMultiplierAnimObjectInfoRev1Text[62];
extern const char g_warpDests[11];
extern struct WeaponAction g_weaponActionRecords[];
extern void *g_weaponLockedNoticeText;
extern float k_playerEventClipScale;
extern const char s_animModelsIndexText[18];
extern const char s_animObjectIndexText[18];
extern const char s_animObjectInfoText[17];
extern const char s_flyModeOffText[13];
extern const unsigned char s_headerText[7];
extern const char s_simpModelsIndexText[18];
extern const char s_simpModelText[11];
extern const char s_simpObjectIndexText[18];
extern const char s_simpPartModelText[16];
extern unsigned int s_smackFormat[4];
#endif
