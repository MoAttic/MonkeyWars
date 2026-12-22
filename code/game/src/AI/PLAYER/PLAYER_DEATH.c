#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern int Graphu64_NextRandom(void);
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ROUND_STATE_VARIANTS.H"

/* Player state, projectiles, effects and linked-actor transitions. */
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/VECTOR4F.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/RESULTS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
/* Apply player transitions, regional control gates, and localized linked-actor notifications. */






extern const Shared_HeightBonuses g_playerDeathHeightOffsets;
extern const f32 g_playerDeathMotionCenter;
extern const f32 g_playerDeathMovingSpeed;



                                                  /* size = 0x18 */




void *Portal_GetGraphPoint(void *, s32);
s32 Portal_FindNearestPointIndex(void *, void *);
s32 Player_SetPlayerState(void *, void *, s32);
void *Gsky_PostScaledScreenMessage(void *, void *, void *, f32); CQuatern Gobjinst_BuildActorAimQuaternion(char *);
s32 Gobjinst_GetModelRenderMode(void *);
void InstHdr_CopyActorPositionAndModel(void *, Triple, void *, s32 *, s32, s32); /* extern */
void Control_SetProfileMode(void *, s32);
void Link_DispatchActorLinks(void *, s32, void *);
void Link_DispatchObjectLinks(void *, s32, void *);
s32 Particle_SpawnEffectGroup(void *, void *, void *, s32 *, s32, s32, CVector3, CQuatern, CVector3, CVector3 *, s32, s32); /* extern */
void Particle_ReleaseOwnerListTwoEffects(void *, s32);
s32 Scene_FindModelIdIndex(struct Shared_World *, s32);
void Scene_SetLevelRecordStateBit(void *, void *, s32);
void *SpawnModelEffect(void *, s32 *, s32, CVector3, CVector3, s32, f32); /* extern */
struct EffectPoolNode;
void RecycleGlobalEffectNode(struct EffectPoolNode *);
void Player_ResetPlayerForRound(void *, int);         /* extern */
void Player_PlacePlayerForRound(void *);
void Player_ReleaseObjectHandles(void *);














 /* unable to generate initializer: non-zero padding; const */








void Playerai_HandlePlayerDeath(struct SharedPlayer *player, void *attacker, s32 damageFlags, s32 state) {
    CVector3 spawnPosition;
    struct CVector3_t spawnVector;
    struct CVector3_t motionVector;
    CPlayerPool *playersGlobal;
    CGameStatus *flow;
    CGameStatus *laterFlow;
    Shared_Game *localization;
    s32 *messageContext;
    CQuatern motionOutput;
    s32 spawnProbeResult;

    s8 *settingsBase;
    struct Shared_PlayerSettingsRecord *playerSettingsRecord;
    s16 firstAmmoCount;
    s16 secondAmmoCount;
    s16 thirdAmmoCount;
    s32 previousAction;
    s16 deathSound;
    s16 unusedShort;
    void *resetMessageTarget;
    void *releaseMessageTarget;
    s32 deathEffectFrame;
    void *spawnedAmmoPickup;
    s32 unusedDeathWord;
    s32 firstAmmoRandom;
    s32 firstAmmoQuotient;
    s32 secondAmmoRandom;
    s32 secondAmmoQuotient;
    s32 thirdAmmoRandom;
    s32 thirdAmmoQuotient;
    s32 unusedEffectWord;
    s32 motionRandomX;
    s32 motionRandomY;
    s32 motionRandomZ;
    s32 firstAmmoDrop;
    s32 secondAmmoDrop;
    s32 thirdAmmoDrop;
    s32 unusedPickupWord;
    s32 ammoPickupType;
    s32 deathEffectFlags;
    s32 i;

    s32 loopLimit;
    s32 hasAmmoDrop;
    s32 playerArrayOffset;
    s32 signedMotionRandomX;
    s32 signedMotionRandomY;
    s32 signedMotionRandomZ;
    s32 movingAtDeath;
    struct PickupAmmoRecord *thirdAmmoDropRecord;
    struct PickupAmmoRecord *firstAmmoDropRecord;
    struct PickupAmmoRecord *secondAmmoDropRecord;
    u16 ammoDropActorKind;
    u16 deathEffectActorKind;
    u32 ammoPickupMode;
    void *retiredAmmoPickup;
    void *roundPlayer;
    void *nearestSpawnPoint;
    void *roundPlayerModel;
    void *existingAmmoPickup;
    void *resetMessageActor;
    void *childActor;

    Control_SetProfileMode(((void *)(((struct SharedPlayer *)player)->controller)), 0);
#line 153
    if (((struct SharedPlayer *)player)->actionState == 39) {
        Player_SetPlayerState(player, attacker, 2);
    }
    ((SharedPlayer *)player)->impactTwistPending = 0;
    Link_DispatchActorLinks(attacker, 1, attacker);
    Player_ReleaseObjectHandles(player);
    Playerai_ResetDamageTimers(((s32)(player)));
    ((struct SharedPlayer *)player)->jumpCooldown = 0;
    ((struct SharedPlayer *)player)->zoom = 0;
    Particle_ReleaseOwnerListTwoEffects(&g_actorParticleEffectSystem, ((s32)(player)));
#line 163
    flow = &g_gameSettings.counters;
    if ((flow->enabled != 0)
        && gameplayTransitionEnabled(((struct Shared_ControlView *)(player->record))->germanActive)
#line 166
        && (i = 0, (((struct Shared_ControlView *)(((struct SharedPlayer *)player)->record))->mode == 14))) {
#line 167
        flow->m_nTalsetLives = (s32) (flow->m_nTalsetLives + 1);
        playersGlobal = g_gameSession.menu;
        if (playersGlobal->count > 0) {
            settingsBase = (s8 *)&g_gameSettings.playerSettings[0];
            playerSettingsRecord = (struct Shared_PlayerSettingsRecord *)settingsBase;
            playerArrayOffset = 0;
settings_loop:
            do {
                roundPlayer = ((char *)(playersGlobal->m_Players))+ playerArrayOffset;
#line 176
                if (playerSettingsRecord->active != 0) {
                    if (((struct Shared_PlayerSettingsView *)settingsBase)->state == 1) {
                    ((struct SharedPlayer *)roundPlayer)->controlKind = (s32) ((struct Shared_PlayerSettingsView *)settingsBase)->state;
                    Player_ResetPlayerForRound(roundPlayer, playerSettingsRecord->character);
                    roundPlayerModel = ((void *)(((struct SharedPlayer *)roundPlayer)->actor.definition));
#line 181
                    ((struct Shared_ModelView *)roundPlayerModel)->flags = (s32) (((struct Shared_ModelView *)roundPlayerModel)->flags & ~4);
                    Actor_RequestActorState(&((struct SharedPlayer *)roundPlayer)->weapon, &((struct SharedPlayer *)roundPlayer)->weapon.behavior.flags, 2);
                    Player_PlacePlayerAtSpawnPoint(roundPlayer, ((struct Shared_PlayerSettingsView *)settingsBase)->effect, 0, 0);
                    List_RemoveIntrusive(&playersGlobal->m_FreeList, roundPlayer);
                    List_PrependIntrusive(&playersGlobal->m_ActiveList, roundPlayer);
                    } else if (((struct Shared_PlayerSettingsView *)settingsBase)->state < 3) {
                        Player_PlacePlayerForRound(roundPlayer);
                    }
                }
block_13:
                do {
                    playerSettingsRecord++;
                } while (0);
                loopLimit = playersGlobal->count;
                do {
                    i += 1;
                } while (0);
                playerArrayOffset += sizeof(SharedPlayer);
                if (i < loopLimit) goto settings_loop;
            } while (0);
        }
        if (g_gameSettings.counters.m_nTalsetLives < 3) {
            ((struct SharedPlayer *)player)->roundResetWordB = 0;
            Player_SetPlayerState(player, attacker, 46);
            return;
        } else {
            goto block_17;
        }
    } else {
block_17:
        if (g_frontendScreenStatus.settings.local != 0) {
            if ((((struct SharedPlayer *)player)->ammo[0] > 0) || (((struct SharedPlayer *)player)->ammo[1] > 0) || (((struct SharedPlayer *)player)->ammo[2] > 0)) {
                ammoPickupMode = ((struct SharedPlayer *)player)->playerIndex;
                hasAmmoDrop = 0;
                switch (ammoPickupMode) {
case 0:
default:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3033;
                    break;
case 1:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3035;
                    break;
case 2:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3037;
                    break;
case 3:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3039;
                    break;
case 4:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3041;
                    break;
case 5:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3043;
                    break;
case 6:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3045;
                    break;
case 7:
                    ammoPickupType = ((struct SharedPlayer *)player)->projectileIndex + 3047;
                    break;
                }
                Scene_FindModelIdIndex(&g_world, ammoPickupType);
                existingAmmoPickup = ((void *)(((struct SharedPlayer *)player)->projectiles[((struct SharedPlayer *)player)->projectileIndex]));
#line 244
                if (existingAmmoPickup != 0) {
                    ((struct Shared_ProjectileView *)existingAmmoPickup)->flags = (u16) (((struct Shared_ProjectileView *)existingAmmoPickup)->flags | 1);
                    retiredAmmoPickup = ((void *)(((struct SharedPlayer *)player)->projectiles[((struct SharedPlayer *)player)->projectileIndex]));
#line 247
                    if (((struct Shared_ProjectileView *)retiredAmmoPickup)->flags & 8) {
                        RecycleGlobalEffectNode(retiredAmmoPickup);
                    } else {
                        Scene_SetLevelRecordStateBit(&g_world, retiredAmmoPickup, 1);
                        Link_DispatchObjectLinks(((void *)((((struct Shared_ProjectileView *)(((struct SharedPlayer *)player)->projectiles[((struct SharedPlayer *)player)->projectileIndex])))->source)), 0x400, player);
#line 252
                    }
                }
                ammoDropActorKind = ((struct SharedPlayer *)player)->actor.type;
                if (ammoDropActorKind == g_playerSpecialModelIds[0]) {
                    hasAmmoDrop = 0;
                } else if (ammoDropActorKind == g_playerSpecialModelIds[1]) {
                    hasAmmoDrop = 0;
                } else {
                    switch (Graphu64_NextRandom() % 3) {            /* switch 2; irregular */
                    case 0:                         /* switch 2 */
                        firstAmmoCount = ((struct SharedPlayer *)player)->ammo[0];
                        firstAmmoDrop = 0;
                        if (firstAmmoCount != 0) {
                            firstAmmoRandom = Graphu64_NextRandom();
                            firstAmmoQuotient = firstAmmoRandom / firstAmmoCount;
                            if (firstAmmoCount == 0) {

                            }
                            if ((firstAmmoCount == -1) && (firstAmmoQuotient == 0x80000000)) {

                            }
                            firstAmmoDrop = firstAmmoRandom % firstAmmoCount;
                        }
                        if (firstAmmoDrop != 0) {
                            hasAmmoDrop = 1;
                            firstAmmoDropRecord = &g_pickupAmmoDefinitions[((struct SharedPlayer *)player)->projectileBase + ((struct SharedPlayer *)player)->projectileIndex];
                            firstAmmoDropRecord->h1[4] = (s16) firstAmmoDrop;
                            firstAmmoDropRecord->h1[5] = 0;
                            firstAmmoDropRecord->h1[6] = 0;
                        }
                        break;
                    case 1:                         /* switch 2 */
                        secondAmmoCount = ((struct SharedPlayer *)player)->ammo[1];
                        secondAmmoDrop = 0;
                        if (secondAmmoCount != 0) {
                            secondAmmoRandom = Graphu64_NextRandom();
                            secondAmmoQuotient = secondAmmoRandom / secondAmmoCount;
                            if (secondAmmoCount == 0) {

                            }
                            if ((secondAmmoCount == -1) && (secondAmmoQuotient == 0x80000000)) {

                            }
                            secondAmmoDrop = secondAmmoRandom % secondAmmoCount;
                        }
                        if (secondAmmoDrop != 0) {
                            hasAmmoDrop = 1;
                            secondAmmoDropRecord = &g_pickupAmmoDefinitions[((struct SharedPlayer *)player)->projectileBase + ((struct SharedPlayer *)player)->projectileIndex];
                            secondAmmoDropRecord->h1[5] = (s16) secondAmmoDrop;
                            secondAmmoDropRecord->h1[4] = 0;
                            secondAmmoDropRecord->h1[6] = 0;
                        }
                        break;
                    case 2:                         /* switch 2 */
                        thirdAmmoCount = ((struct SharedPlayer *)player)->ammo[2];
                        thirdAmmoDrop = 0;
                        if (thirdAmmoCount != 0) {
                            thirdAmmoRandom = Graphu64_NextRandom();
                            thirdAmmoQuotient = thirdAmmoRandom / thirdAmmoCount;
                            if (thirdAmmoCount == 0) {

                            }
                            if ((thirdAmmoCount == -1) && (thirdAmmoQuotient == 0x80000000)) {

                            }
                            thirdAmmoDrop = thirdAmmoRandom % thirdAmmoCount;
                        }
                        if (thirdAmmoDrop != 0) {
                            hasAmmoDrop = 1;
                            thirdAmmoDropRecord = &g_pickupAmmoDefinitions[((struct SharedPlayer *)player)->projectileBase + ((struct SharedPlayer *)player)->projectileIndex];
                            thirdAmmoDropRecord->h1[6] = (s16) thirdAmmoDrop;
                            thirdAmmoDropRecord->h1[4] = 0;
                            thirdAmmoDropRecord->h1[5] = 0;
                        }
                        break;
                    }
                }
                if (hasAmmoDrop != 0) {
                    nearestSpawnPoint = Portal_GetGraphPoint(&g_navigationGraph, Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0));
                    InstHdr_CopyActorPositionAndModel(player, *(Triple *)&player->actor.position0, &spawnPosition, &spawnProbeResult, 0, 0);
                    if (nearestSpawnPoint != 0) {
                        spawnPosition = *(CVector3 *)nearestSpawnPoint;
                    }
                    spawnVector.x = 0;
                    spawnVector.y = 0.0f;
                    spawnVector.z = 0;
                    spawnedAmmoPickup = SpawnModelEffect(&g_modelEffectPool, 0, ammoPickupType, spawnVector, spawnPosition, 0, 0);
                    if (spawnedAmmoPickup != 0) {
                        spawnPosition.y += g_playerDeathHeightOffsets.spawn;
                        ((((struct SharedPlayer *)player)->projectiles[((struct SharedPlayer *)player)->projectileIndex]) = ((void *)spawnedAmmoPickup));
#line 342
                    }
                } else {
                    ((((struct SharedPlayer *)player)->projectiles[((struct SharedPlayer *)player)->projectileIndex]) = (void *)(0));
#line 345
                }
                ((struct SharedPlayer *)player)->projectileIndex = (s32) (((struct SharedPlayer *)player)->projectileIndex == 0);
            }
            if ((((struct Shared_ControlView *)(((struct SharedPlayer *)player)->record))->transientFlag != 0) && (laterFlow = &g_gameSettings.counters, laterFlow->m_bCTFOn != 0)) {
#line 349
                if (((void *)(g_fragTagObjectiveActor)) != 0) {
                    Actor_RequestActorState(((void *)(g_fragTagObjectiveActor)), ((struct Shared_SpecialObjectView *)((void *)(g_fragTagObjectiveActor)))->segment, 1);
                    ((struct Shared_SpecialObjectView *)((void *)(g_fragTagObjectiveActor)))->reset = 0;
                    laterFlow->m_CTFPlayerWithFlag = 0;
                    G_SoundFlat(720);
                    resetMessageActor = ((void *)(g_transientPlayerList));
#line 355
                    if (resetMessageActor != 0) {
                        messageContext = (s32 *)&g_frontendScreenStatus;
                        localization = &g_gameSettings;
                        do {
                            resetMessageTarget = ((void *)(((struct SharedPlayer *)resetMessageActor)->view));
#line 360
                            if (resetMessageTarget != 0) {
                                Camera_PostScreenMessage(gameplayMessageContext(messageContext), resetMessageTarget, gameplayResetMessage(localization->language));
                            }
                            resetMessageActor = ((void *)(((struct SharedPlayer *)resetMessageActor)->next));
#line 364
                        } while (resetMessageActor != 0);
                    }
                }
                ((struct Shared_ControlView *)(((struct SharedPlayer *)player)->record))->transientFlag = 0U;
#line 368
                ((struct Shared_ControlView *)(((struct SharedPlayer *)player)->record))->resetFlag = 0;
#line 369
            }
            childActor = ((void *)(g_transientPlayerList));
#line 371
            if (childActor != 0) {
                messageContext = (s32 *)&g_frontendScreenStatus;
                localization = &g_gameSettings;
                do {
                    if ((childActor != player) && (((struct SharedPlayer *)(((struct SharedPlayer *)childActor)->parent))== player)) {
#line 376
                        releaseMessageTarget = ((void *)(((struct SharedPlayer *)childActor)->view));
#line 377
                        ((struct SharedPlayer *)childActor)->pendingTime = 0;
                        ((((struct SharedPlayer *)childActor)->parent) = (void *)(0));
#line 379
                        if (releaseMessageTarget != 0) {
                            Gsky_PostScaledScreenMessage(gameplayMessageContext(messageContext), releaseMessageTarget, gameplayReleaseMessage(localization->language), 1.0f);
                        }
                    }
                    childActor = ((void *)(((struct SharedPlayer *)childActor)->next));
#line 384
                } while (childActor != 0);
            }
        }
        ((struct SharedPlayer *)player)->fxStage = -1;
        ((struct SharedPlayer *)player)->fxTime = 0;
        ((struct SharedPlayer *)player)->fxSpeed = 0;
        ((struct SharedPlayer *)player)->fxLevel = 0;
        ((struct SharedPlayer *)player)->fxFlags = (s32) (((struct SharedPlayer *)player)->fxFlags & 0xFFFF0000);
        if (damageFlags & 0x4000) {
            if ((u32) (((struct SharedPlayer *)player)->slot - 17) < 2U) {
                ((struct SharedPlayer *)player)->roundResetWordB = 1;
            }
        }
        if (((struct SharedPlayer *)player)->roundResetWordB == 0) {
            deathSound = 700;
            if (state != 31) {
                deathSound = Playerai_SelectCharacterSound(player, 5015);
            }
            G_SoundAt(deathSound, player->actor.position0, -1);
        } else {
            G_SoundAt(2555, player->actor.position0, -1);
#line 405
        }
        G_SoundFlat(530);
        if ((((struct SharedPlayer *)player)->roundResetWordB != 0) || (deathEffectActorKind = ((struct SharedPlayer *)player)->actor.type, (deathEffectActorKind == g_playerDeathEffectModelIds[0])) || (deathEffectActorKind == g_playerDeathEffectModelIds[1])) {
            spawnVector.x = player->actor.position0.x;
            spawnVector.y = player->actor.position0.y + g_playerDeathHeightOffsets.projectile;
            deathEffectFlags = 1;
            spawnVector.z = player->actor.position0.z;
            signedMotionRandomX = Graphu64_NextRandom();
            motionRandomX = signedMotionRandomX;
            if (motionRandomX < 0) {
                signedMotionRandomX = motionRandomX + 1023;
            }
            motionVector.x = (f32) (motionRandomX - ((signedMotionRandomX >> 10) << 10)) - g_playerDeathMotionCenter;
            signedMotionRandomY = Graphu64_NextRandom();
            motionRandomY = signedMotionRandomY;
            if (motionRandomY < 0) {
                signedMotionRandomY = motionRandomY + 1023;
            }
            motionVector.y = (f32) (motionRandomY - ((signedMotionRandomY >> 10) << 10)) - g_playerDeathMotionCenter;
            signedMotionRandomZ = Graphu64_NextRandom();
            motionRandomZ = signedMotionRandomZ;
            if (motionRandomZ < 0) {
                signedMotionRandomZ = motionRandomZ + 1023;
            }
            motionVector.z = (f32) (motionRandomZ - ((signedMotionRandomZ >> 10) << 10)) - g_playerDeathMotionCenter;
            motionOutput = Gobjinst_BuildActorAimQuaternion((char *)player);
            deathEffectFrame = ((struct SharedPlayer *)player)->actor.behavior.positionA0.z;
            if (Gobjinst_GetModelRenderMode(player) == 5) {
                deathEffectFlags = 3;
            }
            Particle_SpawnEffectGroup(&g_actorParticleEffectSystem, player, player, 0, deathEffectFrame, 100, motionVector, motionOutput, spawnVector, 0, -1, deathEffectFlags);
        }
        if (state != -1) {
            Player_SetPlayerState(player, attacker, state);
            return;
        }
        if (((struct SharedPlayer *)player)->slot != 17) {
            if (((struct SharedPlayer *)player)->actionState == 10 && (damageFlags & 0x4000)) {
                Player_SetPlayerState(player, attacker, 42);
                return;
            }
            if (damageFlags & 0x4000) {
                Player_SetPlayerState(player, attacker, 41);
                return;
            }
        }
        movingAtDeath = 1;
        if (!(((struct SharedPlayer *)player)->crouch > g_playerDeathMovingSpeed)) {
            movingAtDeath = 0;
        }
        if (movingAtDeath != 0) {
            Player_SetPlayerState(player, attacker, 28);
            return;
        }
        previousAction = ((struct SharedPlayer *)player)->actionState;
        if ((previousAction ^ 0xF) == 0) {
            Player_SetPlayerState(player, attacker, 33);
            return;
        }
        if (previousAction == 9) {
            Player_SetPlayerState(player, attacker, 31);
            return;
        }
        if (previousAction == 10) {
            Player_SetPlayerState(player, attacker, 31);
            return;
        }
        if (previousAction == 11) {
            Player_SetPlayerState(player, attacker, 31);
            return;
        }
        if (previousAction == 12) {
            Player_SetPlayerState(player, attacker, 31);
            return;
        }
        if (damageFlags & 0x1000) {
            Player_SetPlayerState(player, attacker, 31);
            return;
        }
        if (damageFlags & 0x200) {
            Player_SetPlayerState(player, attacker, 25);
            return;
        }
        if ((((struct SharedPlayer *)player)->slot != 17) && (((struct SharedPlayer *)player)->specialState == 1)) {
            Player_SetPlayerState(player, attacker, 30);
            return;
        }
        if (((struct SharedPlayer *)player)->specialState == 2) {
            Player_SetPlayerState(player, attacker, 29);
            return;
        }
        Player_SetPlayerState(player, attacker, 22);
        return;
    }
}

extern f32 g_playerDamageRumbleScale, g_playerDamageRumbleMaximum;
extern unsigned char * g_playerHealthDropMessage;
extern s32 Playerai_IsRoundEndState(void *);
extern s32 Player_GetMaxHealth(void *);
extern void CScene_StartEventClips(void *, void *, s32, CVector3, f32, f32);
extern void Gsky_SetDamageEffect(void *, signed char, signed char);
extern void Playerai_AddCappedEventCounter(void *, int);
/* Applies damage to a player: ignored while the game is paused, the player is protected or the damage
 * source is not allowed; scales the amount by one fifth with armour (0x80C); when the health stays above
 * zero and drops through half of the maximum it respawns the weapon (Player_PlacePlayerAtSpawnPoint); lowers the health
 * (with a flash sound at random), starts the knock-back and the hit effect scaled by the damage, and on death
 * reports the kill through Playerai_HandlePlayerDeath. */
/* Exact for us and us-rev1; de/eu/eu-x add extra checks (0x1450, 0x94) and keep their asm. */
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    s32 oldHealth = ((SharedPlayer *)player)->health;
    s32 health;
    s32 threshold;
    s32 step;
    s32 found;
    s32 dead;
    s32 wasDead;
    s32 intensity;
    s32 delay;
    s32 roll;
    s32 shifted;
    CGameStatus *state;
    s32 remaining;
    if (Cinema_IsSequenceActive() != 0 || Playerai_IsRoundEndState(player) != 0 || g_world.frozen != 0) {
        return;
    }
    if ((g_gameSettings.flags & 1) && kind != 32) {
        return;
    }
    if (((SharedPlayer *)player)->actionState < 2) {
        return;
    }
    if (((SharedPlayer *)player)->mount != 0) {
        amount = amount / 5;
    }
    if (0.0f < ((SharedPlayer *)player)->shield && kind != 32) {
        return;
    }
    wasDead = ((SharedPlayer *)player)->health == 0;
    if (((SharedPlayer *)player)->fxFlags & 0x100) {
        health = ((SharedPlayer *)player)->health - amount;
        if (health < 0) {
            health = 0;
        }
        step = Player_GetMaxHealth(player);
        found = 0;
        for (threshold = 2; threshold < 5; threshold++) {
            step = step - step / 2;
            if (step < ((SharedPlayer *)player)->health && health < step && health > 0) {
                found = 1;
                break;
            }
        }
        if (found != 0) {
            Player_PlacePlayerAtSpawnPoint(player, ((SharedPlayer *)player)->currentItem, 0, 1);
        }
    }
#if defined(VERSION_DE) || defined(VERSION_EU_X)
    if (((SharedPlayer *)player)->computerControlled != 0 && (state = &g_gameSettings.counters)->enabled != 0 &&
#else
    state = &g_gameSettings.counters;
    if (state->enabled != 0 &&
#endif
#if defined(VERSION_DE) || defined(VERSION_EU_X)
        ((struct Record *)(((SharedPlayer *)player)->record))->display != 0 &&
#endif
        ((struct Record *)(((SharedPlayer *)player)->record))->characterId == 11 && state->m_nBastilleShield > 0) {
#line 576
        state->m_nBastilleShield -= amount >> 8;
        if (state->m_nBastilleShield <= 0) {
            state->m_nBastilleShield = 0;
            switch (((struct Record *)(((SharedPlayer *)player)->record))->difficulty) {
#line 580
            case 0:
                state->m_nBastilleTimer = 75;
                break;
            case 1:
                state->m_nBastilleTimer = 60;
                break;
            case 2:
                state->m_nBastilleTimer = 60;
                break;
            }
            Player_SetPlayerState(player, player, 45);
        }
        amount = 0;
    }
    if (((SharedPlayer *)player)->health != 0) {
        ((SharedPlayer *)player)->roundResetWordB = ((SharedPlayer *)player)->health - amount < -7679;
    }
    remaining = ((SharedPlayer *)player)->health - amount;
    if (remaining < 0) {
        remaining = 0;
    }
    ((SharedPlayer *)player)->health = remaining;
    roll = Graphu64_NextRandom();
    if ((roll % 2) == 1) {
        if (((SharedPlayer *)player)->health > 0) {
            s32 id = Playerai_SelectCharacterSound((struct SharedPlayer *)player, 5005);
            if (G_SoundPlaying(id) == 0) {
                G_SoundAt((s16)id, ((SharedPlayer *)player)->actor.position0, -1);
#line 608
            }
        }
    }
    ((LevelActor *)player)->behavior.health = ((SharedPlayer *)player)->health;
    ((SharedPlayer *)player)->weapon.behavior.health = ((SharedPlayer *)player)->health;
    dead = ((SharedPlayer *)player)->health == 0;
    if (dead != 0) {
        if (wasDead == 0) {
            Playerai_HandlePlayerDeath((struct SharedPlayer *)player, attacker, damageFlags, kind);
        }
        intensity = 0xFF;
        delay = 12;
    } else {
        shifted = amount >> 8;
        intensity = shifted * 255 / 20;
        intensity = ((intensity > 0xFF ? 0xFF : intensity) < 128) ? 128 : (intensity > 0xFF ? 0xFF : intensity);
        delay = 30;
        if (((SharedPlayer *)player)->view != 0) {
#line 626
            if (oldHealth > 3840 && ((SharedPlayer *)player)->health <= 3840 && g_frontendScreenStatus.settings.local == 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                Camera_PostScreenMessage(&g_frontendScreenStatus, ((SharedPlayer *)player)->view, ((u8 **)&g_playerHealthDropMessage)[g_frontendScreenStatus.settings.language]);
#else
                Camera_PostScreenMessage(&g_frontendScreenStatus, ((SharedPlayer *)player)->view, ((u8 *)(g_playerHealthDropMessage)));
#line 631
#endif
            }
        }
        if ((amount >> 8) != 0) {
            f32 strength;
            CVector3 zero;
            strength = ((f32)(amount >> 8) * g_playerDamageRumbleScale > g_playerDamageRumbleMaximum) ? g_playerDamageRumbleMaximum : (f32)(amount >> 8) * g_playerDamageRumbleScale;
            zero.x = 0;
            zero.y = 0;
            zero.z = 0;
            CScene_StartEventClips(&g_world, (char *)&((ControllerProfile *)(((SharedPlayer *)player)->controller))->effectPool, 17, zero, g_playerHeightScalePair_us[0], strength);
#line 643
        }
    }
    if (dead == 0 && ((SharedPlayer *)player)->actionState != 18 && ((SharedPlayer *)player)->view != 0) {
#line 646
        s32 hit;
        if (((SharedPlayer *)player)->score == 0) {
            Gsky_SetDamageEffect(((SharedPlayer *)player)->view, intensity & 0xFF, delay);
#line 649
        }
        hit = amount * 15;
        if (hit > 100) {
            hit = 100;
        }
        Playerai_AddCappedEventCounter(player, (u16)hit);
    }
    return;
}

#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"
extern int Graphu64_NextRandom(void);


extern s32 Playerai_IsRoundEndState(void *actorObject);
extern void Player_DrainReserveAndDamage(void *actor, f32 amount, void *damageSource);
extern void Playerai_StartDamageTimer(void *obj, f32 target, f32 rate, int kind,
                          s32 tag);
extern void Playerai_AddReactionReserve(void *actor, f32 amount, void *source);
extern void Player_StartSourceEffect(void *actor, void *effectSource);

void Playerai_ApplyProjectileStatus(void *playerObject, void *unused1, s32 unused2, void *projectileEvent) {
    SharedPlayer *actor = playerObject;
    Shared_Particle *event = projectileEvent;
    CGameStatus *audio;
    u16 type;

    if (actor->health == 0) {
        return;
    }
    if (Playerai_IsRoundEndState(actor) != 0) {
        return;
    }
    if (actor->shield > 0.0f) {
        return;
    }
    audio = &g_gameSettings.counters;
    if (audio->enabled != 0 &&
#if defined(VERSION_DE) || defined(VERSION_EU_X)
        ((AiProfile *)(actor->record))->enabled != 0 &&
#endif
        ((AiProfile *)(actor->record))->character == 11 &&
#line 692
        audio->m_nBastilleShield > 0) {
        return;
    }
    if (actor->fxFlags & 0x8000) {
        return;
    }

    type = event->inst.type;
    switch (type) {
    case 1019:
    case 1229:
        Player_DrainReserveAndDamage(actor, 0.1f, ((void *)(event->owner)));
#line 704
        return;
    case 1021:
    case 1231:
        Player_DrainReserveAndDamage(actor, 0.125f, ((void *)(event->owner)));
#line 708
        return;
    case 1022:
    case 1232:
        Player_DrainReserveAndDamage(actor, 0.3f, ((void *)(event->owner)));
#line 712
        return;
    case 1074:
    case 1251:
        Playerai_StartDamageTimer(actor, 80.0f, 2.0f, ((uintptr_t)(event->owner)), 1);
#line 716
        return;
    case 1032:
    case 1248:
        Playerai_AddReactionReserve(actor, 0.25f, ((void *)(event->owner)));
#line 720
        return;
    case 1049:
    case 1235:
        Player_StartSourceEffect(actor, ((void *)(event->owner)));
#line 724
        return;
    case 297:
        actor->jumpCooldown = 0;
        actor->pendingTime = 0;
        if (!(actor->fxFlags & 0x8000)) {
            if (((uintptr_t)(actor->held))== 0) {
#line 730
                actor->held = event->owner;
            }
            Player_SetPlayerState(actor, actor, 38);
        }
        return;
    }
}
