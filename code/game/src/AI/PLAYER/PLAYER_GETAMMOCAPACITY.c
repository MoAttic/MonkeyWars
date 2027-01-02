#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/WORLD.H"
#include "COMMON/PROBE.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ACTOR_HEADER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/PLAYERPROFILES.H"
#include "PORT/QUICKMATCH.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "PORT/BOSS_GAUGES.H"


/** Start the round-end sequence once no menu or transition is active and any player is flagged. */
#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/ACTOR_HEIGHT_CALL.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/SCENE_CALLS.H"
#include "AI/PLAYER/PLAYER_GETAMMOCAPACITY.H"











/** Return the capacity for an item slot: the player's own value, or in mode 1 the base value plus the character's bonus. */











void *Playerai_FindNearestPlayer(void *world, CVector3 point) {
    f32 nearestDistanceSquared;
    SharedPlayer *candidatePlayer;
    void *result;
    f32 dx, dy, dz, distSq;

    nearestDistanceSquared = g_playerDamageTimerDurationScale;
    candidatePlayer = (SharedPlayer *)(((CPlayerPool *)world)->m_ActiveList.head);
    result = 0;
    if (candidatePlayer != 0) {
        do {
            dx = candidatePlayer->actor.position0.x - point.x;
            dx = dx * dx;
            dy = candidatePlayer->actor.position0.y - point.y;
            dy = dy * dy;
            dz = candidatePlayer->actor.position0.z - point.z;
            dz = dz * dz;
            distSq = (dx + dy) + dz;
            if (distSq < nearestDistanceSquared) {
                nearestDistanceSquared = distSq;
                result = candidatePlayer;
            }
            candidatePlayer = ((SharedPlayer *)(candidatePlayer->next));
        } while (candidatePlayer != 0);
    }
    return result;
}

void *Playerai_FindNearestLivePlayer(CPlayerPool *context,CVector3 position, void *excludedPlayer) {
    f32 nearestDistanceSquared;
    SharedPlayer *actor;
    void *nearestPlayer;
    f32 dx, dy, dz, distSq;

    nearestDistanceSquared = g_playerNearestLiveDistanceLimit;
    actor = (SharedPlayer *)context->m_ActiveList.head;
    nearestPlayer = 0;
    if (actor != 0) {
        do {
            if (actor->health != 0 && actor != excludedPlayer) {
                dx = ((LevelActor *)actor)->position0.x - position.x;
                dx = dx * dx;
                dy = ((LevelActor *)actor)->position0.y - position.y;
                dy = dy * dy;
                dz = ((LevelActor *)actor)->position0.z - position.z;
                dz = dz * dz;
                distSq = (dx + dy) + dz;
                if (distSq < nearestDistanceSquared) {
                    nearestDistanceSquared = distSq;
                    nearestPlayer = actor;
                }
            }
            actor = ((SharedPlayer *)(actor->next));
        } while (actor != 0);
    }
    return nearestPlayer;
}

s32 Player_GetPlayerIndex(void *world, void *playerAddress)
{
    CPlayerPool *pool = world;
    return (s32)((SharedPlayer *)playerAddress - (SharedPlayer *)pool->m_Players);
}

void *Playerai_FindPlayerByController(char *object, void *controllerAddress) {
    SharedPlayer *record = (SharedPlayer *)(((CPlayerPool *)(void *)object)->m_ActiveList.head);
    if (record != 0) {
        do {
            if (((void *)(record->controller)) == controllerAddress) {
                return record;
            }
            record = ((SharedPlayer *)(record->next));
        } while (record != 0);
    }
    return 0;
}

void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex) {
    CPlayerPool *pool = world;
    if (playerIndex >= (u32)pool->m_ActiveList.count) return 0;
    SharedPlayer *player = pool->m_ActiveList.head;
    for (u32 i = 0; i < playerIndex; ++i)
        player = ((SharedPlayer *)player)->next;
    return player;
}

int Playerai_BeginRoundEnd(char *forcePlayerList) {
    SharedPlayer *p;
    int count;
    CGameStatus *s;
    CGameStatus *t;

    if (Cinema_IsSequenceInWindow() != 0 || Cinema_IsSequenceActive() != 0 || g_world.frozen != 0) {
        return 0;
    }
    t = &g_gameSettings.counters;
    if (t->state != 0 || t->elapsed == 0) {
        return 0;
    }
    count = 0;
    for (p = (SharedPlayer *)(((CPlayerPool *)(void *)forcePlayerList)->m_ActiveList.head); p != 0; p = ((SharedPlayer *)(p->next))) {
        if (((Shared_PlayerSettingsRecord *)(p->record))->roundEnded == 1) {
            count++;
        }
    }
    if (count <= 0) {
        return 0;
    }
    s = &g_gameSettings.counters;
    s->state = 1;
    s->elapsed = 0;
    /* The results open in this frame, so the gauges have no frames left to walk. */
    Nav_SettleBossGauges((const CPlayerPool *)(void *)forcePlayerList);
    return 1;
}

void Playerai_EndRound(void *roundContext) {
    CGameStatus *state;
    CPlayerPool *pool = (CPlayerPool *)roundContext;
    SharedPlayer *node;

    state = &g_gameSettings.counters;
    if ((state->elapsed != 0) || (state->state != 0)) {
        return;
    }

    Control_SetControllerMode(0);
    if (state->teams != 0) {
        if (state->round == 0) {
            state->round = 1;
            node = (SharedPlayer *)(pool->m_ActiveList.head);
            while (node != 0) {
                Player_SetPlayerState(node, node, 21);
                node = ((SharedPlayer *)(node->next));
            }
        }
    } else {
        state->elapsed = 1;
        node = (SharedPlayer *)(pool->m_ActiveList.head);
        while (node != 0) {
            Player_SetPlayerState(node, node, 21);
            node = ((SharedPlayer *)(node->next));
        }
    }

    g_gameSettings.counters.elapsed = 1;
    node = (SharedPlayer *)(pool->m_ActiveList.head);
    while (node != 0) {
        node->roundResetWordA = 0;
        node->record->roundEnded = 1;
        node = ((SharedPlayer *)(node->next));
    }
}

/** Find the first linked record whose nested flags include either type marker. */
void *Playerai_FindPlayerWithMarker(char *object) {
    SharedPlayer *record = ((void *)(((CPlayerPool *)(void *)object)->m_ActiveList.head));
    while (record != 0) {
        Shared_PlayerSettingsRecord *nested = ((Shared_PlayerSettingsRecord *)(record->record));
        if (G_IsHunted(nested) ||
            (u8)nested->assigned == 1) {
            return record;
        }
        record = ((SharedPlayer *)(record->next));
    }
    return record;
}

void Playerai_ResetPlayerControllers(CPlayerPool *object) {
    SharedPlayer *record = (SharedPlayer *)object->m_ActiveList.head;
    if (record != 0) {
        do {
            Rumble_FreeAllPoolNodes(&(((ControllerProfile *)(record->controller)))->effectPool);
            (((ControllerProfile *)(record->controller)))->pakAmount = 0.0f;
            record = ((SharedPlayer *)(record->next));
        } while (record != 0);
    }
}

void Playerai_SetAllPlayerShields(char *object, f32 shield) {
    SharedPlayer *record = (SharedPlayer *)(((CPlayerPool *)(void *)object)->m_ActiveList.head);
    if (record != 0) {
        do {
            record->shield = shield;
            record = ((SharedPlayer *)(record->next));
        } while (record != 0);
    }
}

s32 Playerai_CountLocalActivePlayers(CPlayerPool *context) {
    SharedPlayer *record = (SharedPlayer *)context->m_ActiveList.head;
    s32 count = 0;
    if (record != 0) {
        do {
            if (record->ammo[5] != 0 && Player_IsHumanSeat(record)) {
                count += 1;
            }
            record = ((SharedPlayer *)(record->next));
        } while (record != 0);
    }
    return count;
}

void Playerai_StopActiveEffect(Shared_Effect *effect) {
    s32 val = effect->state;
    if (val != 0 && val != 3) {
        effect->state = 3;
    }
}

void Playerai_UpdateHeldWeaponPose(void *player) {
    LevelActor *base;
    s32 old_value;
    s32 new_value;
    f32 animationStep;

    base = &((SharedPlayer *)player)->weapon;
    old_value = ((SharedPlayer *)player)->animationId;
    base->renderFlags = 0x10;
    base->flags = (s32)((u32)base->flags & 0xFFFDFFFFu);
    animationStep = Gobjinst_UpdateActorController(base, Player_WeaponFrameStep(player, g_frameElapsedTime));
    if (((SharedPlayer *)player)->jumpCooldown <= 0.0f) {
        Gobjinst_UpdateActorRootDisplacement(base, animationStep);
    }
    new_value = ((SharedPlayer *)player)->animationId;
    if (old_value != new_value) {
        ((LevelActor *)player)->currentTrack.blending = 0;
    }
    ((SharedPlayer *)player)->weapon.position0 = ((LevelActor *)player)->position0;
    ((SharedPlayer *)player)->weapon.yaw = ((LevelActor *)player)->yaw;
    ((SharedPlayer *)player)->weapon.model = ((LevelActor *)player)->model;
    ((SharedPlayer *)player)->weapon.rotation = ((LevelActor *)player)->rotation;
}

f32 Playerai_GetSequenceFade(SharedPlayer *rampState) {
    f32 value;
    f32 scaled;
    f32 initial;
    initial = rampState->surfaced - 285.0f;
    if (rampState->collisionState != 0) {
        value = 1.0f;
    } else {
        scaled = initial * 0.06666667f;
        if (scaled > 1.0f) {
            value = 1.0f;
        } else {
            value = scaled;
        }
    }
    return 1.0f - value;
}

void *Playerai_GetWeaponFireMode(SharedPlayer *aimPlayer, s32 weaponId) {
    WeaponRecord *p;
    p = Weapon_Info(aimPlayer, weaponId);
    if (p == NULL) {
        return 0;
    }
    if (aimPlayer->weapon.behavior.fireMode == 1) {
        return p->classes.weaponClass;
    }
    return p->classes.alternateClass;
}

s16 Playerai_GetWeaponClassId(SharedPlayer *player, s32 weaponId) {
    s16 *selectedClassEntry;
    WeaponRecord *weaponDefinition;

    weaponDefinition = Weapon_Info(player, weaponId);
    if (weaponDefinition == NULL) {
        return -1;
    }
    if (player->weapon.behavior.fireMode == 1) {
        selectedClassEntry = ((s16 *)(weaponDefinition->classes.weaponClass));
    } else {
        selectedClassEntry = ((s16 *)(weaponDefinition->classes.alternateClass));
    }
    if (selectedClassEntry != 0) {
        return *selectedClassEntry;
    }
    return -1;
}

s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId) {
    s16 *selectedClassEntry;
    s32 ammoSlot;
    WeaponRecord *weapon;

    if ((weaponId == 1) && (((SharedPlayer *)actor)->slots[1].kind != 0)) {
        return -1;
    }
    weapon = Weapon_Info(actor, weaponId);
    if (weapon == NULL) {
        return -1;
    }
    if (weapon->operations != NULL) {
        return (s16)weapon->operations->rounds(actor, weapon, ((SharedPlayer *)actor)->weapon.behavior.fireMode == 2 ? 2 : 1);
    }
    if (((SharedPlayer *)actor)->weapon.behavior.fireMode == 1) {
        selectedClassEntry = ((s16 *)(weapon->classes.weaponClass));
    } else {
        selectedClassEntry = ((s16 *)(weapon->classes.alternateClass));
    }
    if (selectedClassEntry != 0) {
        ammoSlot = *selectedClassEntry;
    } else {
        ammoSlot = -1;
    }
    if (ammoSlot != -1) {
        return ((SharedPlayer *)actor)->ammo[ammoSlot];
    }
    return -1;
}

s32 Playerai_GetSelectedAmmoIcon(void *player) {
    s16 *selectedClassEntry;
    s32 ammoClassId;
    WeaponRecord *weapon;

    weapon = Weapon_Info(player, ((SharedPlayer *)player)->selectedWeapon);
    if (weapon == NULL) {
        return -1;
    }
    if (weapon->operations != NULL) {
        return weapon->operations->ammoIcons[((SharedPlayer *)player)->weapon.behavior.fireMode == 2 ? 1 : 0];
    }
    if (((SharedPlayer *)player)->weapon.behavior.fireMode == 1) {
        selectedClassEntry = ((s16 *)(weapon->classes.weaponClass));
    } else {
        selectedClassEntry = ((s16 *)(weapon->classes.alternateClass));
    }
    if (selectedClassEntry != 0) {
        ammoClassId = *selectedClassEntry;
    } else {
        ammoClassId = -1;
    }
    if (ammoClassId != -1) {
        return g_ammoClassIconIds[ammoClassId];
    }
    return -1;
}

s32 Player_GetMaxHealth(void *player) {
    char *o = (char *)player;
    s32 value;
    s8 type;

    if (g_gameSettings.counters.enabled != 0 && (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)(void *)o)->record)))->controlMode != 0) {
        type = (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)(void *)o)->record)))->character;
        if (type == 11 || type == 12) {
            value = 0x19000;
        } else if (type == 14 || type == 13) {
            value = 76800;
        } else {
            value = (((ActorHealthDefinition *)(((LevelActor *)(void *)o)->definition)))->health * 256;
        }
    } else {
        value = (((ActorHealthDefinition *)(((LevelActor *)(void *)o)->definition)))->health * 256;
    }
    value += value * ((SharedPlayer *)(void *)o)->record->stamina;
    if (g_gameSettings.controllerMode == 1 && Player_IsHumanSeat((SharedPlayer *)(void *)o)) {
        value += g_localPlayerProfiles[((SharedPlayer *)(void *)o)->playerIndex].progress;
    }
    return value;
}

int Player_GetAmmoCapacity(SharedPlayer *player, int slot) {
    int value;

    if ((u32)slot >= (u32)AMMO_CLASS_COUNT) {
        return 0;
    }
    if (g_gameSettings.controllerMode != 1) {
        value = ((struct Character *)(player->actor.definition))->caps[slot];
    } else {
        value = g_baseAmmoCapacities[slot];
        if (Player_IsHumanSeat(player)) {
            if (slot == 0) {
                value += g_localPlayerProfiles[player->playerIndex].bonus0;
            } else if (slot == 1) {
                value += g_localPlayerProfiles[player->playerIndex].bonus1;
            } else if (slot == 2) {
                value += g_localPlayerProfiles[player->playerIndex].bonus2;
            }
        }
    }
    return value;
}

/** Report whether the signed word at byte offset 0x5E4 is below 0x6400. */
int Playerai_IsHealthBelowThreshold(struct SharedPlayer *object, s32 unused1) {
    (void)unused1;
    return object->health < 25600;
}

f32 Playerai_GetObjectOwnerHeight(SharedPlayer *player) {
    struct ModelBlend *owner;

    owner = ((struct ModelBlend *)(player->actor.definition));
    if (owner != 0) {
        return owner->height * g_playerOwnerHeightScale;
    }
    return g_playerDefaultOwnerHeight;
}

f32 Playerai_GetDefinedActorHeight(LevelActor *actor) {
    if (((uintptr_t)(actor->definition))!= 0) {
        return Gobjinst_GetActorHeight(actor);
    } else {
        return g_playerUndefinedActorHeight;
    }
}

int Playerai_SetPositionAndFloor(void *player, void *newPosition) {
    void *room;
    CVector3 *src;
    src = newPosition;
    room = Scene_FindFloorPolygon(&g_world, src);
    ((LevelActor *)player)->position0 = *src;
    ((LevelActor *)player)->model = room;
    ((SharedPlayer *)player)->weapon.position0 = *src;
    ((SharedPlayer *)player)->weapon.model = room;
    return room != 0;
}
