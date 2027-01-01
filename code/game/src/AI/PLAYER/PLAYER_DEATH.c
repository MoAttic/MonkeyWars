#include "PORT/DEPARTURE_FLASH.H"
#include "PORT/NET_SEAM.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/FIGHTER_BODY.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/ACTOR_HEIGHT_CALL.H"
#include "COMMON/COPY_ACTOR_POSITION_CALL.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "COMMON/GEOMETRY_CALLS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/SCENE_CALLS.H"
#include "COMMON/TRIPLE_VECTOR.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/BOSS_STATE.H"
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
#include "COMMON/INTEGERSTATE244.H"
#include "AI/PLAYER/PLAYER_DEATH.H"
/* Apply player transitions, regional control gates, and localized linked-actor notifications. */






extern const Shared_HeightBonuses g_playerDeathHeightOffsets;
extern const f32 g_playerDeathMotionCenter;
extern const f32 g_playerDeathMovingSpeed;



                                                  /* size = 0x18 */




#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"














 /* unable to generate initializer: non-zero padding; const */








/* Clears what a dying player holds and does before its death plays. */
static void reset_dying_player(struct SharedPlayer *player, void *attacker) {
    Control_SetProfileMode(player->controller, 0);
    if (player->actionState == 39) {
        Player_SetPlayerState(player, attacker, 2);
    }
    ((SharedPlayer *)player)->impactTwistPending = 0;
    Link_DispatchActorLinks(attacker, 1, attacker);
    Player_ReleaseObjectHandles(player);
    Playerai_ResetDamageTimers(player);
    player->jumpCooldown = 0;
    player->zoom = 0;
    Particle_ReleaseOwnerListTwoEffects(&g_world.batchSlotPool, player);
}

/* Brings a player that sat out back into the fight against the risen Talset. */
static void revive_for_talset(CPlayerPool *players, struct SharedPlayer *revived, s32 character) {
    revived->controlKind = g_gameSettings.counters.m_nTalsetLives;
    Player_ResetPlayerForRound(revived, character);
    struct Shared_ModelView *const model = (void *)revived->actor.definition;
    model->flags = (s32)((u32)model->flags & ~4u);
    Actor_RequestActorState(&revived->weapon, &revived->weapon.behavior.flags, 2);
    Player_PlacePlayerAtSpawnPoint(revived, 0, 0, 0);
    List_RemoveIntrusive(&players->m_FreeList, revived);
    List_PrependIntrusive(&players->m_ActiveList, revived);
}

static void gather_for_talset(CPlayerPool *players, bool talsetRises) {
    for (s32 i = 0; i < players->count; i++) {
        const struct Shared_PlayerSettingsRecord *const settings = &g_gameSettings.playerSettings[i];
        struct SharedPlayer *const gathered = (void *)((char *)players->m_Players + (size_t)i * sizeof(SharedPlayer));
        if (settings->active == 0) {
            continue;
        }
        if (g_gameSettings.counters.m_nTalsetLives == 1) {
            revive_for_talset(players, gathered, settings->character);
        } else if (talsetRises) {
            Player_PlacePlayerForRound(gathered);
        }
    }
}

/* Handles the death of a Talset fighter. Returns true when the Talset rises again, which ends the death there. */
static bool talset_rises(struct SharedPlayer *player, void *attacker) {
    CGameStatus *const flow = &g_gameSettings.counters;
    const struct Shared_PlayerSettingsRecord *const settings = (const void *)player->record;
    if (flow->enabled == 0 || !gameplayTransitionEnabled(settings->controlMode) || settings->character != 14) {
        return false;
    }
    const bool rises = Boss_TalsetFall(flow);
    gather_for_talset(g_gameSession.menu, rises);
    if (!rises) {
        return false;
    }
    player->roundResetWordB = 0;
    Player_SetPlayerState(player, attacker, 46);
    return true;
}

static bool carries_ammo(const struct SharedPlayer *player) {
    for (int kind = 0; kind < 3; kind++) {
        if (player->ammo[kind] > 0) {
            return true;
        }
    }
    return false;
}

/* Takes the pickup this player dropped before out of the level, to make room for the next. */
static void retire_ammo_pickup(struct SharedPlayer *player) {
    struct EffectSlot *const pickup = player->projectiles[player->projectileIndex];
    if (pickup == 0) {
        return;
    }
    pickup->flags = (u16)((u32)pickup->flags | 1u);
    if ((u32)pickup->flags & 8u) {
        RecycleGlobalEffectNode((SceneEffect *)pickup);
        return;
    }
    Scene_SetLevelRecordStateBit(&g_world, (struct StaticObject *)pickup, 1);
    Link_DispatchObjectLinks((void *)player->projectiles[player->projectileIndex]->room, 0x400, player);
}

/* Fills the pickup row with a random share of one random kind of ammo. Returns false when nothing drops. */
static bool roll_ammo_drop(const struct SharedPlayer *player, s32 row) {
    const u16 type = player->actor.type;
    if (type == g_playerSpecialModelIds[0] || type == g_playerSpecialModelIds[1]) {
        return false;
    }
    const s32 kind = Graphu64_NextEventRandom() % 3;
    if (kind < 0) {
        return false;
    }
    const s16 count = player->ammo[kind];
    s32 drop = 0;
    if (count != 0) {
        drop = Graphu64_NextEventRandom() % count;
    }
    if (drop == 0) {
        return false;
    }
    PickupBundleRow *const record = &g_pickupAmmoDefinitions[row];
    for (s32 i = 0; i < 3; i++) {
        record->ammo[i] = (s16)(i == kind ? drop : 0);
    }
    return true;
}

/* Lays the ammo pickup at the navigation point nearest to the dead player. */
static void place_ammo_pickup(struct SharedPlayer *player, s32 pickupType) {
    CVector3 position;
    void *probe;
    void *const nearest =
        Portal_GetGraphPoint(&g_navigationGraph, Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0));
    InstHdr_CopyActorPositionAndModel((LevelActor *)player, Vector_ToTriple(player->actor.position0), &position, &probe, 0, 0);
    if (nearest != 0) {
        position = *(CVector3 *)nearest;
    }
    const struct CVector3_t still = {0};
    void *const pickup = SpawnModelEffect(&g_world.system11778, 0, pickupType, still, position, NULL, 0);
    if (pickup != 0) {
        player->projectiles[player->projectileIndex] = pickup;
    }
}

/* A player of a shared match leaves some of its ammo behind. */
static void drop_ammo(struct SharedPlayer *player) {
    if (!carries_ammo(player)) {
        return;
    }
    /* The cartridge has 16 ammo packs, two for each of eight players, so more players share them. */
    const s32 pickupType = 3033 + 2 * (player->playerIndex % 8) + player->projectileIndex;
    const s32 row = (player->projectileBase + player->projectileIndex) % PICKUP_BUNDLE_COUNT;
    Scene_FindModelIdIndex(&g_world, pickupType);
    retire_ammo_pickup(player);
    if (roll_ammo_drop(player, row)) {
        place_ammo_pickup(player, pickupType);
    } else {
        player->projectiles[player->projectileIndex] = 0;
    }
    player->projectileIndex = (s32)(player->projectileIndex == 0);
}

/* Returns the flag to its stand and tells every player with a view. */
static void return_flag(void) {
    if ((void *)g_fragTagObjectiveActor == 0) {
        return;
    }
    Actor_RequestActorState((void *)g_fragTagObjectiveActor, &g_fragTagObjectiveActor->behavior, 1);
    g_fragTagObjectiveActor->behavior.cueTimer = 0;
    G_SoundFlat(720);
    for (struct SharedPlayer *other = (void *)g_transientPlayerList; other != 0; other = (void *)other->next) {
        void *const view = (void *)other->view;
        if (view != 0) {
            Camera_PostScreenMessage(gameplayMessageContext((s32 *)g_gameSession.players), view,
                                     gameplayResetMessage(g_gameSettings.language));
        }
    }
}

static void drop_flag(struct SharedPlayer *player) {
    if (!G_HasFlag(player->record)) {
        return;
    }
    return_flag();
    G_RolesClear(player->record);
    ((Shared_PlayerSettingsRecord *)player->record)->assigned = 0;
}

/* Frees every player that follows the dead one. */
static void release_followers(struct SharedPlayer *player) {
    for (struct SharedPlayer *other = (void *)g_transientPlayerList; other != 0; other = (void *)other->next) {
        if (other == player || (struct SharedPlayer *)other->parent != player) {
            continue;
        }
        void *const view = (void *)other->view;
        other->pendingTime = 0;
        other->parent = 0;
        if (view != 0) {
            Gsky_PostScaledScreenMessage(gameplayMessageContext((s32 *)g_gameSession.players), view,
                                         gameplayReleaseMessage(g_gameSettings.language), 1.0f);
        }
    }
}

static void clear_effects(struct SharedPlayer *player, s32 damageFlags) {
    player->fxStage = -1;
    player->fxTime = 0;
    player->fxSpeed = 0;
    player->fxLevel = 0;
    player->fxFlags = (u32)player->fxFlags & 0xFFFF0000u;
    if (((u32)damageFlags & 0x4000u) && (u32)(player->slot - 17) < 2U) {
        player->roundResetWordB = 1;
    }
}

/* The last sound of a player: its death cry, or the sound of its body coming apart. */
static void cry_out(struct SharedPlayer *player, s32 state) {
    if (player->roundResetWordB == 0) {
        s16 sound = 700;
        if (state != 31) {
            sound = (s16)Playerai_SelectCharacterSound(player, 5015);
        }
        if (!Fighter_PlayCue(player, "death")) {
            G_SoundAt((uint32_t)sound, player->actor.position0, -1);
        }
    } else if (!Fighter_PlayContact(player, "gib")) {
        G_SoundAt(2555, player->actor.position0, -1);
    }
    G_SoundFlat(530);
}

static bool bursts(const struct SharedPlayer *player) {
    const u16 type = player->actor.type;
    if (player->roundResetWordB != 0 && Fighter_KeepsGibBurst(player)) {
        return true;
    }
    return type == g_playerSpecialModelIds[1] || type == g_playerSpecialModelIds[2];
}

/* Throws the pieces of a bursting body in a random direction. */
static void burst(struct SharedPlayer *player) {
    struct CVector3_t origin;
    struct CVector3_t motion;
    s32 effectFlags = 1;

    if (!bursts(player)) {
        return;
    }
    origin.x = player->actor.position0.x;
    origin.y = player->actor.position0.y + g_playerDeathHeightOffsets.projectile;
    origin.z = player->actor.position0.z;
    motion.x = (f32)(Graphu64_NextEventRandom() % 1024) - g_playerDeathMotionCenter;
    motion.y = (f32)(Graphu64_NextEventRandom() % 1024) - g_playerDeathMotionCenter;
    motion.z = (f32)(Graphu64_NextEventRandom() % 1024) - g_playerDeathMotionCenter;
    const CQuatern aim = Gobjinst_BuildActorAimQuaternion((char *)player);
    if (Gobjinst_GetModelRenderMode(player) == 5) {
        effectFlags = 3;
    }
    Particle_SpawnEffectGroup(&g_world.batchSlotPool, player, player, 0, NULL, 100, motion, aim, origin, 0, -1, effectFlags);
}

/* The death state of a player killed by force, or -1 when the way it moved decides. */
static s32 forced_death_state(const struct SharedPlayer *player, s32 damageFlags) {
    if (player->slot == 17 || !((u32)damageFlags & 0x4000u)) {
        return -1;
    }
    return player->actionState == 10 ? 42 : 41;
}

/* The death state that suits how the player moved and what killed it. */
static s32 death_state(const struct SharedPlayer *player, s32 damageFlags) {
    const s32 forced = forced_death_state(player, damageFlags);
    if (forced != -1) {
        return forced;
    }
    if (player->crouch > g_playerDeathMovingSpeed) {
        return 28;
    }
    switch (player->actionState) {
    case 15:
        return 33;
    case 9:
    case 10:
    case 11:
    case 12:
        return 31;
    default:
        break;
    }
    if ((u32)damageFlags & 0x1000u) {
        return 31;
    }
    if ((u32)damageFlags & 0x200u) {
        return 25;
    }
    if (player->slot != 17 && player->specialState == 1) {
        return 30;
    }
    return player->specialState == 2 ? 29 : 22;
}

void Playerai_HandlePlayerDeath(struct SharedPlayer *player, void *attacker, s32 damageFlags, s32 state) {
    reset_dying_player(player, attacker);
    if (talset_rises(player, attacker)) {
        return;
    }
    if (g_gameSettings.local != 0) {
        drop_ammo(player);
        drop_flag(player);
        release_followers(player);
    }
    clear_effects(player, damageFlags);
    cry_out(player, state);
    burst(player);
    s32 next = state;
    if (next == -1) {
        next = death_state(player, damageFlags);
    }
    Player_SetPlayerState(player, attacker, next);
}

extern f32 g_playerDamageRumbleScale, g_playerDamageRumbleMaximum;
extern unsigned char * g_playerHealthDropMessage;
extern void *g_pickupTeleportedText;

/* Whether nothing can hurt the player now. */
static bool damage_ignored(SharedPlayer *player, s32 kind) {
    if (Cinema_IsSequenceActive() != 0 || Playerai_IsRoundEndState(player) != 0 || g_world.frozen != 0) {
        return true;
    }
    if (Net_SeamShadow()) {
        return true; /* the host alone hurts a fighter */
    }
    if (((u32)g_gameSettings.flags & 1u) && kind != 32) {
        return true;
    }
    return player->actionState < 2;
}

/* Carries a player off to a spawn point. The place it left sounds and flashes, and the player it saved is told. */
static void teleport_to_safety(SharedPlayer *player) {
    enum { SOUND_TELEPORT_ENTER = 560 };
    const CVector3 left = player->actor.position0;
    const f32 height = Gobjinst_GetActorHeight(&player->actor);
    CVector3 chest = left;
    chest.y += height * 0.65f;
    G_SoundAt(SOUND_TELEPORT_ENTER, left, -1);
    Particle_SpawnDepartureFlash(chest, height);
    Player_PlacePlayerAtSpawnPoint(player, player->currentItem, 0, 1);
    if (player->view != 0) {
        Camera_PostScreenMessage(g_gameSession.players, player->view, (u8 *)g_pickupTeleportedText);
    }
}

/* Carries off a player whose health drops through one of the fractions of its maximum. */
static void respawn_on_threshold(SharedPlayer *player, s32 amount) {
    s32 health = player->health - amount;
    if (health < 0) {
        health = 0;
    }
    s32 step = Player_GetMaxHealth(player);
    for (s32 threshold = 2; threshold < 5; threshold++) {
        step = step - step / 2;
        if (step < player->health && health < step && health > 0) {
            teleport_to_safety(player);
            return;
        }
    }
}

/* Lets the shield of the Bastille boss take a hit. Returns the damage left over. */
static s32 bastille_absorbs(SharedPlayer *player, s32 amount) {
    CGameStatus *const state = &g_gameSettings.counters;
    const Shared_PlayerSettingsRecord *const settings = (const void *)player->record;
    if (state->enabled == 0 || settings->character != 11 || state->m_nBastilleShield <= 0) {
        return amount;
    }
    if (Boss_BastilleHit(state, settings->team, amount)) {
        Player_SetPlayerState(player, player, 45);
    }
    return 0;
}

static void lose_health(SharedPlayer *player, s32 amount) {
    if (player->health != 0) {
        player->roundResetWordB = player->health - amount < -7679;
    }
    s32 remaining = player->health - amount;
    if (remaining < 0) {
        remaining = 0;
    }
    player->health = remaining;
}

/* Half of the hits on a living player draw a cry of pain. */
static void cry_in_pain(SharedPlayer *player) {
    const s32 roll = Graphu64_NextRandom();
    if ((roll % 2) != 1 || player->health <= 0) {
        return;
    }
    const s32 id = Playerai_SelectCharacterSound((struct SharedPlayer *)player, 5005);
    if (!Fighter_PlayCue((struct SharedPlayer *)player, "pain") && G_SoundPlaying((uint32_t)id) == 0) {
        G_SoundAt((uint32_t)(s16)id, player->actor.position0, -1);
    }
}

static void rumble_hit(SharedPlayer *player, s32 shifted) {
    if (shifted == 0) {
        return;
    }
    const f32 raw = (f32)shifted * g_playerDamageRumbleScale;
    const f32 strength = raw > g_playerDamageRumbleMaximum ? g_playerDamageRumbleMaximum : raw;
    const CVector3 zero = {0};
    CScene_StartEventClips(&g_world, (char *)&((ControllerProfile *)player->controller)->effectPool, 17, zero,
                           g_playerHeightScalePair_us[0], strength);
}

/* Flashes the view of a surviving player and counts the hit. */
static void flash_damage(SharedPlayer *player, s32 amount) {
    if (player->actionState == 18 || player->view == 0) {
        return;
    }
    if (player->score == 0) {
        s32 intensity = amount / 256 * 255 / 20;
        if (intensity > 0xFF) {
            intensity = 0xFF;
        } else if (intensity < 128) {
            intensity = 128;
        }
        Gsky_SetDamageEffect(player->view, (signed char)intensity, (signed char)30);
    }
    /* 7 * 15 already passes the cap, so larger amounts are not multiplied. */
    const s32 hit = amount > 6 ? 100 : amount * 15;
    Playerai_AddCappedEventCounter(player, (u16)hit);
}

/* Warns the player whose health crosses the low mark, shakes its pad and flashes its view. */
static void feel_hit(SharedPlayer *player, s32 amount, s32 oldHealth) {
    const bool crossed = oldHealth > 3840 && player->health <= 3840;
    if (player->view != 0 && crossed && g_gameSettings.local == 0) {
        Camera_PostScreenMessage(g_gameSession.players, player->view, (u8 *)g_playerHealthDropMessage);
    }
    rumble_hit(player, amount / 256);
    flash_damage(player, amount);
}

/* Applies damage to a player: ignored while the game is paused, the player is protected or the damage
 * source is not allowed; scales the amount by one fifth with armour (0x80C); when the health stays above
 * zero and drops through half of the maximum the Teleportation power carries the player off; lowers the health
 * (with a flash sound at random), starts the knock-back and the hit effect scaled by the damage, and on death
 * reports the kill through Playerai_HandlePlayerDeath. */
/* Exact for us and us-rev1; de/eu/eu-x add extra checks (0x1450, 0x94) and keep their asm. */
void Player_ApplyPlayerDamage(void *target, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    SharedPlayer *const player = target;
    const s32 oldHealth = player->health;
    if (damage_ignored(player, kind)) {
        return;
    }
    if (player->mount != 0) {
        amount = amount / 5;
    }
    if (0.0f < player->shield && kind != 32) {
        return;
    }
    const bool wasDead = player->health == 0;
    if ((u32)player->fxFlags & 0x100u) {
        respawn_on_threshold(player, amount);
    }
    amount = bastille_absorbs(player, amount);
    lose_health(player, amount);
    cry_in_pain(player);
    ((LevelActor *)player)->behavior.health = player->health;
    player->weapon.behavior.health = player->health;
    if (player->health != 0) {
        feel_hit(player, amount, oldHealth);
    } else if (!wasDead) {
        Playerai_HandlePlayerDeath((struct SharedPlayer *)player, attacker, damageFlags, kind);
    }
}

#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"

/* Whether a player takes no status from a projectile at this moment. */
static bool Playerai_ShrugsOffStatus(SharedPlayer *actor) {
    if (actor->health == 0 || Playerai_IsRoundEndState(actor) != 0 || actor->shield > 0.0f) {
        return true;
    }
    const CGameStatus *status = &g_gameSettings.counters;
    const bool bastion = status->enabled != 0 && ((Shared_PlayerSettingsRecord *)(actor->record))->character == 11;
    if (bastion && status->m_nBastilleShield > 0) {
        return true;
    }
    return ((u32)actor->fxFlags & 0x8000u) != 0;
}

/* Lets the owner of a holding projectile take hold of a player. */
static void Playerai_HoldByProjectile(SharedPlayer *actor, const Shared_Particle *event) {
    actor->jumpCooldown = 0;
    actor->pendingTime = 0;
    if ((u32)actor->fxFlags & 0x8000u) {
        return;
    }
    if (((uintptr_t)(actor->held))== 0) {
        actor->held = event->owner;
    }
    Player_SetPlayerState(actor, actor, 38);
}

void Playerai_ApplyProjectileStatus(void *playerObject, void *projectileEvent) {
    SharedPlayer *actor = playerObject;
    Shared_Particle *event = projectileEvent;
    u16 type;

    if (Playerai_ShrugsOffStatus(actor)) {
        return;
    }

    type = event->inst.type;
    switch (type) {
    case 1019:
    case 1229:
        Player_DrainReserveAndDamage(actor, 0.1f, ((void *)(event->owner)));
        return;
    case 1021:
    case 1231:
        Player_DrainReserveAndDamage(actor, 0.125f, ((void *)(event->owner)));
        return;
    case 1022:
    case 1232:
        /* The charged shot: its victim is heard shrinking, a cue that the cartridge holds and never plays. */
        G_SoundAt(2470, actor->actor.position0, -1);
        Player_DrainReserveAndDamage(actor, 0.3f, ((void *)(event->owner)));
        return;
    case 1074:
    case 1251:
        Playerai_StartDamageTimer(actor, 80.0f, 2.0f, event->owner, 1);
        return;
    case 1032:
    case 1248:
        Playerai_AddReactionReserve(actor, 0.25f, ((void *)(event->owner)));
        return;
    case 1049:
    case 1235:
        Player_StartSourceEffect(actor, ((void *)(event->owner)));
        return;
    case 297:
        Playerai_HoldByProjectile(actor, event);
        return;
    default:
        return;
    }
}
