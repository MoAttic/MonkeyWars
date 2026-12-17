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
    candidatePlayer = GUEST_GET(object->players, PlayerPositionListNode *);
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
            candidatePlayer = GUEST_GET(candidatePlayer->next, PlayerPositionListNode *);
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
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(context->head, void *);
#else
#line 97
    actor = (void *)context->head;
#endif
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
#if __SIZEOF_POINTER__ > 4
            actor = GUEST_GET(actor->next, Shared_ActorView *);
#else
#line 114
            actor = actor->next;
#endif
#line 115
        } while (actor != 0);
    }
    return nearestPlayer;
}

s32 Player_GetPlayerIndex(void *world, void *playerAddress)
{
    ResourceKeyView *playerArrayRecord = world;
  return (GUEST_WORD(u32, playerAddress) - (playerArrayRecord->key)) / 5864;
}

void *Playerai_FindPlayerByController(char *object, void *controllerAddress) {
    Round *round = (Round *)object;
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *record = GUEST_GET(round->players, Shared_ActorView *);
#else
#line 128
    Shared_ActorView *record = (Shared_ActorView *)round->players;
#endif
#line 129
    if (record != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(record->controller, void *) == controllerAddress) {
#else
#line 131
            if ((void *)record->controller == controllerAddress) {
#endif
#line 132
                return record;
            }
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, Shared_ActorView *);
#else
#line 134
            record = record->next;
#endif
#line 135
        } while (record != 0);
    }
    return 0;
}

void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex) {
    Shared_ActorView *actor;
    s32 currentPlayerIndex;

    actor = 0;
    currentPlayerIndex = 0;
    if (playerIndex < 8U) {
#if __SIZEOF_POINTER__ > 4
        actor = GUEST_GET(((struct Context *)world)->head, Shared_ActorView *);
#else
#line 147
        actor = ((struct Context *)world)->head;
#endif
#line 148
        if (actor != 0) {
            do {
                if (currentPlayerIndex == (s32)playerIndex) {
                    return actor;
                }
#if __SIZEOF_POINTER__ > 4
                actor = GUEST_GET(actor->next, Shared_ActorView *);
#else
#line 153
                actor = actor->next;
#endif
#line 154
                currentPlayerIndex += 1;
            } while (actor != 0);
        }
    }
    return actor;
}

void *Playerai_GetPlayerByViewIndex(struct Context *context, u32 viewPlayerIndex) {
    void *result;
    void *playerView;
    s32 currentViewIndex;

    result = 0;
    currentViewIndex = 0;
    if (viewPlayerIndex < 8U) {
#if __SIZEOF_POINTER__ > 4
        result = GUEST_GET(context->head, void *);
#else
#line 169
        result = context->head;
#endif
#line 170
        if (result != 0) {
            do {
#if __SIZEOF_POINTER__ > 4
                playerView = GUEST_GET(((Shared_ActorView *)result)->message, void *);
#else
#line 172
                playerView = ((Shared_ActorView *)result)->message;
#endif
#line 173
                if (playerView != 0 && ((GameplayCamera *)playerView)->messageList.flag == 0) {
                    if (currentViewIndex == (s32) viewPlayerIndex) {
                        return result;
                    }
                    currentViewIndex += 1;
                }
#if __SIZEOF_POINTER__ > 4
                result = GUEST_GET(((Shared_ActorView *)result)->next, void *);
#else
#line 179
                result = ((Shared_ActorView *)result)->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
    for (p = GUEST_GET(((ForcePlayerList *)forcePlayerList)->head, Shared_ActorView *); p != 0; p = GUEST_GET(p->next, Shared_ActorView *)) {
#else
#line 200
    for (p = (Shared_ActorView *)((ForcePlayerList *)forcePlayerList)->head; p != 0; p = p->next) {
#endif
#line 201
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(p->controls, struct Shared_ControlView *)->roundEnded == 1) {
#else
#line 201
        if (p->controls->roundEnded == 1) {
#endif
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
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(round->players, Node_Weapons_EndRound *);
#else
#line 228
            node = (Node_Weapons_EndRound *)round->players;
#endif
#line 229
            while (node != 0) {
                Player_SetPlayerState(node, node, 21);
#if __SIZEOF_POINTER__ > 4
                node = GUEST_GET(node->next, Node_Weapons_EndRound *);
#else
#line 231
                node = node->next;
#endif
#line 232
            }
        }
    } else {
        state->elapsed = 1;
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(round->players, Node_Weapons_EndRound *);
#else
#line 236
        node = (Node_Weapons_EndRound *)round->players;
#endif
#line 237
        while (node != 0) {
            Player_SetPlayerState(node, node, 21);
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, Node_Weapons_EndRound *);
#else
#line 239
            node = node->next;
#endif
#line 240
        }
    }

    g_playerRoundEndSignal.value = 1;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(round->players, Node_Weapons_EndRound *);
#else
#line 244
    node = (Node_Weapons_EndRound *)round->players;
#endif
#line 245
    while (node != 0) {
        node->roundEndTimer = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->state, u8 *)[142] = 1;
#else
#line 247
        node->state[142] = 1;
#endif
#line 248
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, Node_Weapons_EndRound *);
#else
#line 248
        node = node->next;
#endif
#line 249
    }
}

/** Find the first linked record whose nested flags include either type marker. */
void *Playerai_FindPlayerWithMarker(char *object) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *record = GUEST_GET(((struct Context *)object)->head, void *);
#else
#line 254
    Shared_ActorView *record = (void *)((struct Context *)object)->head;
#endif
#line 255
    while (record != 0) {
#if __SIZEOF_POINTER__ > 4
        Shared_ControlView *nested = GUEST_GET(record->controls, Shared_ControlView *);
#else
#line 256
        Shared_ControlView *nested = record->controls;
#endif
#line 257
        if (nested->transientFlag == 1 ||
            (u8)nested->resetFlag == 1) {
            return record;
        }
#if __SIZEOF_POINTER__ > 4
        record = GUEST_GET(record->next, Shared_ActorView *);
#else
#line 261
        record = record->next;
#endif
#line 262
    }
    return record;
}

void Playerai_ResetPlayerControllers(struct Context *object) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *record = GUEST_GET(object->head, void *);
#else
#line 267
    Shared_ActorView *record = (void *)object->head;
#endif
#line 268
    if (record != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            Rumble_FreeAllPoolNodes(&(GUEST_GET(record->controller, ControllerProfile *))->effectPool);
#else
#line 270
            Rumble_FreeAllPoolNodes(&((ControllerProfile *)record->controller)->effectPool);
#endif
#line 271
#if __SIZEOF_POINTER__ > 4
            (GUEST_GET(record->controller, struct IntegerStateD4 *))->clearedWord = 0;
#else
#line 271
            ((struct IntegerStateD4 *)record->controller)->clearedWord = 0;
#endif
#line 272
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, Shared_ActorView *);
#else
#line 272
            record = record->next;
#endif
#line 273
        } while (record != 0);
    }
}

void Playerai_SetAllPlayerTimeScales(char *object, f32 timeScale) {
    GamePlayerListView *object_record = (void *)object;
#if __SIZEOF_POINTER__ > 4
    PlayerTimeScaleListNode *record = GUEST_GET(object_record->players, PlayerTimeScaleListNode *);
#else
#line 279
    PlayerTimeScaleListNode *record = object_record->players;
#endif
#line 280
    if (record != 0) {
        do {
            record->timeScale = timeScale;
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, PlayerTimeScaleListNode *);
#else
#line 283
            record = record->next;
#endif
#line 284
        } while (record != 0);
    }
}

s32 Playerai_CountLocalActivePlayers(struct Context *context) {
#if __SIZEOF_POINTER__ > 4
    Shared_ActorView *record = GUEST_GET(context->head, void *);
#else
#line 289
    Shared_ActorView *record = (void *)context->head;
#endif
#line 290
    s32 count = 0;
    if (record != 0) {
        do {
            if (record->actionEnabled != 0 && record->remote == 0) {
                count += 1;
            }
#if __SIZEOF_POINTER__ > 4
            record = GUEST_GET(record->next, Shared_ActorView *);
#else
#line 296
            record = record->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
    void *p = GUEST_GET(g_weaponInfoByType[weaponId], void *);
#else
#line 361
    void *p = g_weaponInfoByType[weaponId];
#endif
    if (aimPlayer->weaponActionMode == 1) {
        return ((GlobalState *)p)->primaryFireMode;
    }
    return ((GlobalState *)p)->alternateFireMode;
}

s16 Playerai_GetWeaponClassId(Player *player, s32 weaponId) {
    s16 *selectedClassEntry;
    WeaponInfo *weaponDefinition;

#if __SIZEOF_POINTER__ > 4
    weaponDefinition = GUEST_GET(g_weaponInfoByType[weaponId], void *);
#else
#line 372
    weaponDefinition = g_weaponInfoByType[weaponId];
#endif
    if (player->gear == 1) {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weaponDefinition->weaponClass, s16 *);
#else
#line 374
        selectedClassEntry = weaponDefinition->weaponClass;
#endif
#line 375
    } else {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weaponDefinition->alternateClass, s16 *);
#else
#line 376
        selectedClassEntry = weaponDefinition->alternateClass;
#endif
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
#if __SIZEOF_POINTER__ > 4
    weapon = GUEST_GET(g_weaponInfoByType[weaponId], void *);
#else
#line 392
    weapon = g_weaponInfoByType[weaponId];
#endif
    if (((Player *)actor)->gear == 1) {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weapon->weaponClass, s16 *);
#else
#line 394
        selectedClassEntry = weapon->weaponClass;
#endif
#line 395
    } else {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weapon->alternateClass, s16 *);
#else
#line 396
        selectedClassEntry = weapon->alternateClass;
#endif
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

#if __SIZEOF_POINTER__ > 4
    weapon = GUEST_GET(g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction], void *);
#else
#line 414
    weapon = g_weaponInfoByType[((Shared_ActorView *)player)->selectedAction];
#endif
    if (((Player *)player)->gear == 1) {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weapon->weaponClass, s16 *);
#else
#line 416
        selectedClassEntry = weapon->weaponClass;
#endif
#line 417
    } else {
#if __SIZEOF_POINTER__ > 4
        selectedClassEntry = GUEST_GET(weapon->alternateClass, s16 *);
#else
#line 418
        selectedClassEntry = weapon->alternateClass;
#endif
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

#if __SIZEOF_POINTER__ > 4
    if (g_gameSettings.counters.enabled != 0 && (GUEST_GET(((PlayerHealthDefinitionView *) o)->options, struct PlayerProfileStatusView *))->display != 0) {
#else
#line 436
    if (g_gameSettings.counters.enabled != 0 && ((struct PlayerProfileStatusView *) ((PlayerHealthDefinitionView *) o)->options)->display != 0) {
#endif
#line 437
#if __SIZEOF_POINTER__ > 4
        type = (GUEST_GET(((PlayerHealthDefinitionView *) o)->options, struct PlayerProfileStatusView *))->kind;
#else
#line 437
        type = ((struct PlayerProfileStatusView *) ((PlayerHealthDefinitionView *) o)->options)->kind;
#endif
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
#if __SIZEOF_POINTER__ > 4
            value = (GUEST_GET(((PlayerHealthDefinitionView *)o)->definition, ActorHealthDefinition *))->health << 8;
#else
#line 447
            value = ((ActorHealthDefinition *)((PlayerHealthDefinitionView *)o)->definition)->health << 8;
#endif
#line 448
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        value = (GUEST_GET(((PlayerHealthDefinitionView *)o)->definition, ActorHealthDefinition *))->health << 8;
#else
#line 450
        value = ((ActorHealthDefinition *)((PlayerHealthDefinitionView *)o)->definition)->health << 8;
#endif
#line 451
    }
    if (g_gameSettings.controllerMode == 1 && ((PlayerHealthDefinitionView *)(o))->computerControlled == 0) {
        value += g_characterHealthBonuses[((PlayerHealthDefinitionView *)(o))->playerIndex].value;
    }
    return value;
}

int Player_GetAmmoCapacity(PlayerWeaponsGetAmmoCapacity *player, int slot) {
    int value;

    if (slot == -1) {
        return 0;
    }
    if (g_gameSettings.controllerMode != 1) {
#if __SIZEOF_POINTER__ > 4
        value = GUEST_GET(player->loadout, struct Loadout *)->capacity[slot];
#else
#line 465
        value = player->loadout->capacity[slot];
#endif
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

#if __SIZEOF_POINTER__ > 4
    owner = GUEST_GET(object->owner, struct ModelBlend *);
#else
#line 490
    owner = object->owner;
#endif
#line 491
    if (owner != 0) {
        return owner->height * g_playerOwnerHeightScale;
    }
    return g_playerDefaultOwnerHeight;
}

f32 Playerai_GetDefinedActorHeight(LevelActor *actor) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(actor->definition)!= 0) {
#else
#line 498
    if (actor->definition != 0) {
#endif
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
