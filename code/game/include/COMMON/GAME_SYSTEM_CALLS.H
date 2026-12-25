#ifndef COMMON_GAME_SYSTEM_CALLS_H
#define COMMON_GAME_SYSTEM_CALLS_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

/* Cinema, control, effect, menu and pickup functions that other units call. Each declaration repeats its definition. */
struct CAnimPool;
struct LevelActor;
struct EffectSystem;
typedef struct LevelActor LevelActor;
typedef struct SharedPlayer SharedPlayer;
typedef struct SceneActor SceneActor;
typedef struct ControllerProfile ControllerProfile;
typedef struct GameplayCamera GameplayCamera;
typedef struct WeightedTable WeightedTable;
typedef struct TeamMenu TeamMenu;
typedef struct CBarrel_t CBarrel;
typedef struct CCameraText_t CCameraText;

extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);

extern s32 Animpool_ReleaseSceneEffect(SceneActor *node);
extern SceneActor *Animpool_SpawnSceneEffect(struct CAnimPool *scene, s32 id, s32 variant, void *count, void *owner,
                                             CVector3 position, f32 scale, CVector3 direction, CVector3 color,
                                             s32 *ref);
extern void Barrel_StopActorLoopingSound(void *actor, void *soundState);
extern s32 Cinema_GetSequenceRequest(void);
extern int Cinema_IsSequenceInWindow(void);
extern int Control_IsSnapshotActive(void);
extern void Control_SetProfileMode(ControllerProfile *slot, s32 profileMode);
extern void Gsky_SetDamageEffect(GameplayCamera *racer, signed char effectMode, signed char delay);
extern int IsModeThirteen(void);
extern s32 ItemMenu_SetEntry(char *menu, s32 entryValue, s32 entryKey, s32 imageResource, s32 imageFrame,
                             f32 restoreValue, s32 restoreExtra, void *selectCallback, void *updateCallback);
extern void Link_ActivateTrigger(void *trigger);
extern void Link_DispatchActorLinks(struct LevelActor *actor, s32 event, void *context);
extern void Link_DispatchObjectLinks(void *actorAddress, s32 event, void *actor);
extern void Lists_ClearWeightedTable(WeightedTable *object);
extern void Nav_ResetPlayerState(s32 *state);
extern void OnScreen_InitMover(void *moverStorage, s16 x, s16 y);
extern void *Particle_GetEffectResource(void *particle);
extern void Particle_ReleaseOwnerListTwoEffects(struct EffectSystem *effectSystem, void *ownerAddress);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern int Pickup_HandleItemUpdate(void);
extern s32 Pickup_ToggleEffectAndFlash(SharedPlayer *actorView);
extern void *Pools_RecycleModel(void *state);
extern void TeamSelect_ResetTeamWheel(TeamMenu *menu);
extern void TeamSelect_ResetWeaponWheel(CBarrel *menu);
extern void Weaponai_ApplyWeaponSwitch(void *part, void *body);
#endif
