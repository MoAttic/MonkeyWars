#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "PORT/STORAGE_VIEW.H"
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

extern float g_playerDamageAndDistanceConstants;
#define g_playerDamageAndDistanceConstants STORAGE_VIEW(g_playerDamageAndDistanceConstants, f32 [2])

/** Start the round-end sequence once no menu or transition is active and any player is flagged. */
extern int Cinema_IsSequenceInWindow(void);


extern struct MemoryUsageStats g_playerRoundEndSignal;


extern void Rumble_FreeAllPoolNodes(s32 *);


extern void Gobjinst_UpdateActorController(void *base);

extern void Gobjinst_UpdateActorRootDisplacement(char *);






/** Return the capacity for an item slot: the player's own value, or in mode 1 the base value plus the character's bonus. */









extern f32 Gobjinst_GetActorHeight(Actor_u1 *actor);


void *Playerai_FindNearestPlayer(void *world, CVector3 point) {
    f32 nearestDistanceSquared;
    PlayerPositionListNode *candidatePlayer;
    void *result;
    f32 dx, dy, dz, distSq;

    WorldPlayerHeadView *object;

    nearestDistanceSquared = g_playerDamageAndDistanceConstants[1];
    object = world;
    candidatePlayer = ((PlayerPositionListNode *)(object->players));
    result = 0;
    if (candidatePlayer != 0) {
        do {
            dx = candidatePlayer->positionX - point.x;
            dx = dx * dx;
            dy = candidatePlayer->positionY - point.y;
            dy = dy * dy;
            dz = candidatePlayer->positionZ - point.z;
            dz = dz * dz;
            distSq = (dx + dy) + dz;
            if (distSq < nearestDistanceSquared) {
                nearestDistanceSquared = distSq;
                result = candidatePlayer;
            }
            candidatePlayer = ((PlayerPositionListNode *)(candidatePlayer->next));
        } while (candidatePlayer != 0);
    }
    return result;
}

void *Playerai_FindNearestLivePlayer(struct Context *context, CVector3 position, void *excludedPlayer) {
    f32 nearestDistanceSquared;
    Shared_ActorView *actor;
    void *nearestPlayer;
    f32 dx, dy, dz, distSq;

    nearestDistanceSquared = g_playerNearestLiveDistanceLimit;
    actor = ((void *)(context->head));
#line 98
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
            actor = ((Shared_ActorView *)(actor->next));
#line 115
        } while (actor != 0);
    }
    return nearestPlayer;
}

s32 Player_GetPlayerIndex(void *world, void *playerAddress)
{
    CPlayerPool *pool = world;
    return (s32)((Shared_ActorView *)playerAddress - (Shared_ActorView *)pool->m_Players);
}

void *Playerai_FindPlayerByController(char *object, void *controllerAddress) {
    Round *round = (Round *)object;
    Shared_ActorView *record = ((Shared_ActorView *)(round->players));
#line 129
    if (record != 0) {
        do {
            if (((void *)(record->controller)) == controllerAddress) {
#line 132
                return record;
            }
            record = ((Shared_ActorView *)(record->next));
#line 135
        } while (record != 0);
    }
    return 0;
}

void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex) {
    CPlayerPool *pool = world;
    if (playerIndex >= (u32)pool->m_ActiveList.count) return 0;
    SharedPlayer *player = pool->m_ActiveList.head;
    for (u32 i = 0; i < playerIndex; ++i)
        player = ((Shared_ActorView *)player)->next;
    return player;
}

void *Playerai_GetPlayerByViewIndex(struct Context *context, u32 viewPlayerIndex) {
    void *result;
    void *playerView;
    s32 currentViewIndex;

    result = 0;
    currentViewIndex = 0;
    if (viewPlayerIndex < 8U) {
        result = ((void *)(context->head));
#line 170
        if (result != 0) {
            do {
                playerView = ((void *)(((Shared_ActorView *)result)->message));
#line 173
                if (playerView != 0 && ((GameplayCamera *)playerView)->messageList.flag == 0) {
                    if (currentViewIndex == (s32) viewPlayerIndex) {
                        return result;
                    }
                    currentViewIndex += 1;
                }
                result = ((void *)(((Shared_ActorView *)result)->next));
#line 180
            } while (result != 0);
        }
    }
    return result;
}

int Playerai_BeginRoundEnd(char *forcePlayerList) {
    Shared_ActorView *p;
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
    for (p = ((Shared_ActorView *)(((ForcePlayerList *)forcePlayerList)->head)); p != 0; p = ((Shared_ActorView *)(p->next))) {
#line 201
        if (((struct Shared_ControlView *)(p->controls))->roundEnded == 1) {
#line 202
            count++;
        }
    }
    if (count <= 0) {
        return 0;
    }
    s = &g_gameSettings.counters;
    s->state = 1;
    s->elapsed = 0;
    return 1;
}

void Playerai_EndRound(void *roundContext) {
    CGameStatus *state;
    Round *round = roundContext;
    Node_Weapons_EndRound *node;

    state = &g_gameSettings.counters;
    if ((state->elapsed != 0) || (state->state != 0)) {
        return;
    }

    Control_SetControllerMode(0);
    if (state->teams != 0) {
        if (state->round == 0) {
            state->round = 1;
            node = ((Node_Weapons_EndRound *)(round->players));
#line 229
            while (node != 0) {
                Player_SetPlayerState(node, node, 21);
                node = ((Node_Weapons_EndRound *)(node->next));
#line 232
            }
        }
    } else {
        state->elapsed = 1;
        node = ((Node_Weapons_EndRound *)(round->players));
#line 237
        while (node != 0) {
            Player_SetPlayerState(node, node, 21);
            node = ((Node_Weapons_EndRound *)(node->next));
#line 240
        }
    }

    g_playerRoundEndSignal.value = 1;
    node = ((Node_Weapons_EndRound *)(round->players));
#line 245
    while (node != 0) {
        node->roundEndTimer = 0;
        ((u8 *)(node->state))[142] = 1;
#line 248
        node = ((Node_Weapons_EndRound *)(node->next));
#line 249
    }
}

/** Find the first linked record whose nested flags include either type marker. */
void *Playerai_FindPlayerWithMarker(char *object) {
    Shared_ActorView *record = ((void *)(((CPlayerPool *)object)->m_ActiveList.head));
#line 255
    while (record != 0) {
        Shared_ControlView *nested = ((Shared_ControlView *)(record->controls));
#line 257
        if (nested->transientFlag == 1 ||
            (u8)nested->resetFlag == 1) {
            return record;
        }
        record = ((Shared_ActorView *)(record->next));
#line 262
    }
    return record;
}

void Playerai_ResetPlayerControllers(struct Context *object) {
    Shared_ActorView *record = ((void *)(object->head));
#line 268
    if (record != 0) {
        do {
            Rumble_FreeAllPoolNodes(&(((ControllerProfile *)(record->controller)))->effectPool);
#line 271
            (((struct IntegerStateD4 *)(record->controller)))->clearedWord = 0;
#line 272
            record = ((Shared_ActorView *)(record->next));
#line 273
        } while (record != 0);
    }
}

void Playerai_SetAllPlayerTimeScales(char *object, f32 timeScale) {
    GamePlayerListView *object_record = (void *)object;
    PlayerTimeScaleListNode *record = ((PlayerTimeScaleListNode *)(object_record->players));
#line 280
    if (record != 0) {
        do {
            record->timeScale = timeScale;
            record = ((PlayerTimeScaleListNode *)(record->next));
#line 284
        } while (record != 0);
    }
}

s32 Playerai_CountLocalActivePlayers(struct Context *context) {
    Shared_ActorView *record = ((void *)(context->head));
#line 290
    s32 count = 0;
    if (record != 0) {
        do {
            if (record->actionEnabled != 0 && record->remote == 0) {
                count += 1;
            }
            record = ((Shared_ActorView *)(record->next));
#line 297
        } while (record != 0);
    }
    return count;
}

void Playerai_SetTrackedRecordValue(TrackedRecordValueView *record, int newValue) {
    if (record->value == newValue) {
        record->repeatedValue = 1;
    }
    record->value = newValue;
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
    f32 saved_value;

    base = &((Shared_ActorView *)player)->weapon;
    old_value = ((Shared_ActorView *)player)->effectId;
    saved_value = g_frameElapsedTime;
    base->renderFlags = 0x10;
    base->flags &= 0xFFFDFFFF;
    Gobjinst_UpdateActorController(base);
    if (((Shared_ActorView *)player)->stun <= 0.0f) {
        Gobjinst_UpdateActorRootDisplacement(base);
    }
    new_value = ((Shared_ActorView *)player)->effectId;
    g_frameElapsedTime = saved_value;
    if (old_value != new_value) {
        ((LevelActor *)player)->animationPending = 0;
    }
    ((Shared_ActorView *)player)->weapon.position0 = ((LevelActor *)player)->position0;
    ((Shared_ActorView *)player)->weapon.yaw = ((LevelActor *)player)->yaw;
    ((Shared_ActorView *)player)->weapon.model = ((LevelActor *)player)->model;
    ((Shared_ActorView *)player)->weapon.rotation = ((LevelActor *)player)->rotation;
}

f32 Playerai_GetSequenceFade(PlayerSequenceFadeView *rampState) {
    f32 value;
    f32 scaled;
    f32 initial;
    initial = rampState->value - 285.0f;
    if (rampState->override != 0) {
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

s32 Playerai_GetWeaponFireMode(AimPlayer *aimPlayer, s32 weaponId) {
    void *p = ((void *)(g_weaponInfoByType[weaponId]));
    if (((Shared_ActorView *)aimPlayer)->weapon.gear == 1) {
        return ((GlobalState *)p)->primaryFireMode;
    }
    return ((GlobalState *)p)->alternateFireMode;
}

s16 Playerai_GetWeaponClassId(Player *player, s32 weaponId) {
    s16 *selectedClassEntry;
    WeaponInfo *weaponDefinition;

    weaponDefinition = ((void *)(g_weaponInfoByType[weaponId]));
    if (((Shared_ActorView *)player)->weapon.gear == 1) {
        selectedClassEntry = ((s16 *)(weaponDefinition->weaponClass));
#line 375
    } else {
        selectedClassEntry = ((s16 *)(weaponDefinition->alternateClass));
#line 377
    }
    if (selectedClassEntry != 0) {
        return *selectedClassEntry;
    }
    return -1;
}

s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId) {
    s16 *selectedClassEntry;
    s32 ammoSlot;
    WeaponInfo *weapon;

    if ((weaponId == 1) && (((Shared_ActorView *)actor)->actions[1].kind != 0)) {
        return -1;
    }
    weapon = ((void *)(g_weaponInfoByType[weaponId]));
    if (((Player *)actor)->gear == 1) {
        selectedClassEntry = ((s16 *)(weapon->weaponClass));
#line 395
    } else {
        selectedClassEntry = ((s16 *)(weapon->alternateClass));
#line 397
    }
    if (selectedClassEntry != 0) {
        ammoSlot = *selectedClassEntry;
    } else {
        ammoSlot = -1;
    }
    if (ammoSlot != -1) {
        return ((Shared_ActorView *)actor)->ammo[ammoSlot];
    }
    return -1;
}

s32 Playerai_GetSelectedAmmoIcon(void *player) {
    s16 *selectedClassEntry;
    s32 ammoClassId;
    WeaponInfo *weapon;

    weapon = ((void *)(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction]));
    if (((Player *)player)->gear == 1) {
        selectedClassEntry = ((s16 *)(weapon->weaponClass));
#line 417
    } else {
        selectedClassEntry = ((s16 *)(weapon->alternateClass));
#line 419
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

    if (g_gameSettings.counters.enabled != 0 && (((struct PlayerProfileStatusView *)(((Shared_ActorView *)o)->controls)))->display != 0) {
#line 437
        type = (((struct PlayerProfileStatusView *)(((Shared_ActorView *)o)->controls)))->kind;
#line 438
        if (type == 11) {
            value = 0x19000;
        } else if (type == 12) {
            value = 0x19000;
        } else if (type == 14) {
            value = 76800;
        } else if (type == 13) {
            value = 76800;
        } else {
            value = (((ActorHealthDefinition *)(((LevelActor *)o)->definition)))->health << 8;
#line 448
        }
    } else {
        value = (((ActorHealthDefinition *)(((LevelActor *)o)->definition)))->health << 8;
#line 451
    }
    if (g_gameSettings.controllerMode == 1 && ((Shared_ActorView *)o)->remote == 0) {
        value += g_characterHealthBonuses[((Shared_ActorView *)o)->mode].value;
    }
    return value;
}

int Player_GetAmmoCapacity(PlayerWeaponsGetAmmoCapacity *player, int slot) {
    int value;

    if (slot == -1) {
        return 0;
    }
    if (g_gameSettings.controllerMode != 1) {
        value = ((struct Loadout *)(player->loadout))->capacity[slot];
#line 466
    } else {
        value = g_baseAmmoCapacities[slot];
        if (player->isBot == 0) {
            if (slot == 0) {
                value += g_localPlayerProfiles[player->character].bonus0;
            } else if (slot == 1) {
                value += g_localPlayerProfiles[player->character].bonus1;
            } else if (slot == 2) {
                value += g_localPlayerProfiles[player->character].bonus2;
            }
        }
    }
    return value;
}

/** Report whether the signed word at byte offset 0x5E4 is below 0x6400. */
int Playerai_IsHealthBelowThreshold(struct SharedPlayer *object, s32 unused1) {
    return object->views5E4.view5E4_0.health < 25600;
}

f32 Playerai_GetObjectOwnerHeight(void *actorObject) {
    struct EffectOwnerObject *object = actorObject;
    struct ModelBlend *owner;

    owner = ((struct ModelBlend *)(object->owner));
#line 491
    if (owner != 0) {
        return owner->height * g_playerOwnerHeightScale;
    }
    return g_playerDefaultOwnerHeight;
}

f32 Playerai_GetDefinedActorHeight(LevelActor *actor) {
    if (((uintptr_t)(actor->definition))!= 0) {
#line 499
        return Gobjinst_GetActorHeight((Actor_u1 *)actor);
    } else {
        return g_playerUndefinedActorHeight;
    }
}

int Playerai_SetPositionAndFloor(void *player, void *newPosition) {
    int flag;
    CVector3 *src;
    src = newPosition;
    flag = Scene_FindFloorPolygon(&g_world, src);
    ((LevelActor *)player)->position0 = *src;
    ((LevelActor *)player)->model = flag;
    ((Shared_ActorView *)player)->weapon.position0 = *src;
    ((Shared_ActorView *)player)->weapon.model = flag;
    return flag != 0;
}
