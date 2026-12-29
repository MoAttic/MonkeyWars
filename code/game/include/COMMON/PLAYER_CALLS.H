#ifndef COMMON_PLAYER_CALLS_H
#define COMMON_PLAYER_CALLS_H
#include "TYPES.H"

/* Player functions that other units call. Each declaration repeats its definition. */
struct Dest;
struct CDamageInfo_t;
struct Shared_PoseContext;
struct ActorRenderSettings;
typedef struct LevelActor LevelActor;
typedef struct SharedPlayer SharedPlayer;
typedef struct Profile Profile;
typedef struct CPlayerPool_t CPlayerPool;

extern s32 Player_AddAmmo(void *player, s32 slot, s32 amount);
extern void Player_BuildWeaponHandTransform(struct LevelActor *levelActor, struct Dest *unusedBehavior);
extern void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource);
extern void Player_DrawPlayerBodyAndWeapon(LevelActor *actor, struct Dest *animationContext,
                                           struct ActorRenderSettings *settings);
extern s32 Player_GetLevelProgress(Profile *obj, s32 index);
extern s32 Player_GetMaxHealth(void *player);
extern void Player_PlacePlayerForRound(SharedPlayer *player);
extern void Player_ReleaseObjectHandles(SharedPlayer *player);
extern void Player_ResetPlayerForRound(void *actor, s32 character);
extern void Player_ResetPlayerWeapons(SharedPlayer *player);
extern void Player_ResetRespawnedPlayer(SharedPlayer *player);
extern s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state);
extern void Player_StartSourceEffect(void *actor, void *effectSource);
extern void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);
extern void Playerai_AddCappedEventCounter(void *player, s32 increment);
extern void Playerai_AddReactionReserve(SharedPlayer *actor, f32 amount, void *source);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *damageState,
                                       struct CDamageInfo_t *damageInfo);
extern void Playerai_ApplyLinkedProjectileStatus(struct LevelActor *actor, struct Dest *unusedBehavior,
                                                 void *projectileEvent);
extern void Playerai_ApplyRangedPitchToMatrix(float (*matrix)[4], struct Shared_PoseContext *poseEvent);
extern void Playerai_ClearDamageTimers(void *player);
extern s32 Playerai_CountLocalActivePlayers(CPlayerPool *context);
extern void *Playerai_GetFirstPlayer(void *world);
extern void Playerai_InitializePlayerHealth(SharedPlayer *player);
extern s32 Playerai_IsRoundEndState(void *actorObject);
extern void Playerai_LoadActorModel(void *actor);
extern void Playerai_StartDamageTimer(void *obj, float target, float rate, void *source, int tag);
extern void Playerai_UpdateCharacterModel(void *actor);
extern bool Playerai_ZeroLimitWins(const CPlayerPool *world);
#endif
