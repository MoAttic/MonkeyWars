#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <math.h>
#include "COMMON/BOX_CONTACT.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/TARGET.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/MODEL_TREE_REGION_OPERATIONS.H"
#include "TYPES.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "ENGINE/EVENTS/EVENTS_APPLYDAMAGEEVENT.H"
#include "SYSTEM/EVENTS_COMPUTEDAMAGESCALE.H"
#include "WEAPONS/WEAPON_HOLDER.H"
#include "PORT/MELEE_VOCALS.H"

typedef struct DamageDefinition { s32 kind; } DamageDefinition;

#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"


extern s32 InstHdr_CanActorReceiveInteraction(void *);

/* Whether any bit of mask is set in a flag word. */
static inline int has_any(u32 flags, u32 mask) {
    return (flags & mask) != 0U;
}

s32 Events_CanDamageActor(LevelActor *source, LevelActor *target) {
    LevelActor *owner;
    Shared_Particle *standIn;
    if (source == target) {
        return 0;
    }
    if (has_any((u32)source->flags, 0x300000U) && !InstHdr_CanActorReceiveInteraction(source)) {
        return 0;
    }
    if (target->kind != 1) {
        if (target->kind == 2) {
            standIn = (Shared_Particle *)(void *)target;
            owner = ((LevelActor *)(standIn->owner));
            if (owner) {
                if (owner->kind == 1 && !Events_CanAffectActor((char *)owner, (char *)source)) {
                    return 0;
                }
                if (source == owner && has_any(standIn->desc->flags, 0x40U)) {
                    return 0;
                }
            }
            if (standIn->inst.type == 20 && ((DamageDefinition *)(source->definition))->kind == 1 && source->type == 202) {
                return 0;
            }
        }
    } else if (!Events_CanAffectActor((char *)target, (char *)source)) {
        return 0;
    }
    return 1;
}

#include "TYPES.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/WORLD.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
extern float k_damagePrimaryShakeScale;
extern float k_damagePrimaryShakeLevel;
extern float k_damageSecondaryShakeScale;
extern float k_damageSecondaryShakeLevel;
extern float k_damageEffectHeightOffset;
extern float k_damageEffectFirstScale;
extern float k_damageTurnScale;

void Player_TransformPointByViewOrOwnerMatrix(void *, f32 *);
void CScene_StartEventClips(Shared_World *, void *, s32, CVector3, f32, f32);
extern float k_damageEffectSecondScale;

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

static inline s32 isReflectShield(struct Shield *shield) {
    if (shield->effectKind == 4 || shield->effectKind == 5) {
        return 1;
    }
    return 0;
}
static inline void applyShieldReaction(LevelActor *target,SharedPlayer *player, CVector3 position, CVector3 impulse, s32 effectKind) {
    CVector3 localImpulse;
    CVector3 effectPosition;
    CVector3 zero;
    CQuatern rotation;
    void *hit;
    if (player->view) {
        player = ((SharedPlayer *)(target->behavior.animation));
        localImpulse.x = -impulse.x;
        localImpulse.y = impulse.y;
        localImpulse.z = impulse.z;
        Player_TransformPointByViewOrOwnerMatrix(player, &localImpulse.x);
#line 158
        localImpulse.x -= player->view->position.x;
        localImpulse.y -= player->view->position.y;
        localImpulse.z -= player->view->position.z;
        rotation = Graphu64_BuildDirectionQuaternion(&localImpulse.x);
        InstHdr_CopyActorPositionAndModel((LevelActor *)target, position,
                         &effectPosition, &hit, 0, 1);
        effectPosition = position;
        effectPosition.y += k_damageEffectHeightOffset;
        zero.x = 0.0f; zero.y = 0.0f; zero.z = 0.0f;
        Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool,
                         target, target,
                         0, 0, 233, zero, rotation, effectPosition, 0, -1,
                         effectKind == 5 ? 3 : 1);
        effectPosition.x = 0.0f; effectPosition.y = 0.0f; effectPosition.z = 0.0f;
        CScene_StartEventClips(&g_world, (char *)&((ControllerProfile *)(((SharedPlayer *)player)->controller))->effectPool, 3,
                         effectPosition, k_damageEffectFirstScale, k_damageEffectSecondScale);
    }
}

/* The attacker's view shakes for the two heaviest kinds of hit. */
static void shake_attacker(LevelActor *source, const LevelActor *target, CVector3 position) {
    if (!has_any((u32)source->flags, 0x300000U)) {
        return;
    }
    SharedPlayer *player = (SharedPlayer *)(source->behavior.animation);
    if (!player->view) {
        return;
    }
    if (has_any(target->behavior.entry_flags, 0x4000U)) {
        Gsky_StartScaledShake(player->view, k_damagePrimaryShakeLevel, 100.0f, k_damagePrimaryShakeLevel,
                              k_damagePrimaryShakeScale, 1, position);
    } else if (has_any(target->behavior.entry_flags, 0x2000U)) {
        Gsky_StartScaledShake(player->view, k_damageSecondaryShakeLevel, 50.0f, k_damageSecondaryShakeLevel,
                              k_damageSecondaryShakeScale, 1, position);
    }
}

/* A player's reflect shield sparks when it absorbs a hit. */
static void spark_reflect_shield(LevelActor *target, CVector3 position, CVector3 impulse, struct Shield *shield) {
    if (shield && has_any((u32)target->flags, 0x300000U) && isReflectShield(shield)) {
        applyShieldReaction(target, (SharedPlayer *)(target->behavior.animation), position, impulse, shield->effectKind);
    }
}

/* Applies a hit's reaction: a player victim gets its hit flag, the attacker's screen shake, and (when the hit is
 * absorbed) a reflect-shield spark plus sound with the impulse cancelled; walking/flying attackers then take the
 * impulse and optionally turn toward the target. */
static void Events_ApplyDamageReaction(LevelActor *source, LevelActor *target, s32 absorbImpulse, CVector3 position, CVector3 impulse,
                      s32 applyTurn, struct Shield *shield, u32 hitFlags) {
    if (target->kind == 1) {
        target->behavior.flags = ((u32)target->behavior.flags | 0x8000U);
        shake_attacker(source, target, position);
        if (absorbImpulse) {
            spark_reflect_shield(target, position, impulse, shield);
            impulse.x = 0.0f; impulse.y = 0.0f; impulse.z = 0.0f;
        }
        if (has_any((u32)target->flags, 0x300000U) && has_any(hitFlags, 0x200U)) {
            Link_DispatchActorLinks(source, 16, target);
        }
    }
    const s32 sourceKind = ((DamageDefinition *)(source->definition))->kind;
    if (sourceKind == 1 || sourceKind == 11) {
        Graphu64_AddVec3(&source->position1, &source->position1, &impulse);
        if (applyTurn) {
            source->yaw += Barrel_GetSignedAngleToPoint(source, target->position0) * k_damageTurnScale;
        }
    }
}

#include "stddef.h"
#include "COMMON/GAMEPLAY_REACTIONS.H"
/* Published contiguous pool of damage scaling constants, read by index. */
extern const f32 k_damageEventScaleConstants[16];
/* Forwards the actor, event value and three-component input with a zero final flag. */
extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);
extern f32 Gobjinst_GetRootMeanSquareScale(void *);
extern s32 Gobjinst_FindNearestBoneBounds(void *, CVector3, struct Shield *);
extern f32 Graphu64_GetPointDistance(CVector3 *, CVector3 *);
extern f32 Events_GetActorSizeScale(u8 *);
extern s32 Player_GetMaxHealth(void *);
extern void Barrel_RunDamageHook(void *, struct Dest *, CDamageInfo *);
extern s32 Particle_HasKindOneEntry(LevelActor *);
extern s32 Particle_HasKindZeroEntry(LevelActor *);
extern s32 Particle_HasKindTwoEntry(LevelActor *);
static inline void storeActorHealth(LevelActor *actor, s32 value) { actor->behavior.health = value; }
static inline void storePlayerHealth(SharedPlayer *player, s32 value) {
    player->health = value;
    player->actor.behavior.health = player->health;
    storeActorHealth(&player->weapon, player->health);
}

/* One hit while the powers of the players around it change what it does. */
typedef struct {
    LevelActor *target;
    SharedPlayer *attacker;
    f32 damage;
    f32 radius;
    s32 flags;
    struct Shield *shield;
    CDamageInfo packet;
} PendingHit;

static void pack_hit(PendingHit *hit) {
    Barrel_FillDamagePacket(&hit->packet, hit->target, (s32)hit->damage, hit->radius, hit->flags, hit->shield);
}

/* Gives a player health, up to the most that the player of limit holds. */
static void heal_player(SharedPlayer *player, void *limit, s32 gain) {
    const s32 restored = player->health + gain;
    s32 maximum = Player_GetMaxHealth(limit);
    if (restored < maximum) {
        maximum = restored;
    }
    storePlayerHealth(player, maximum);
}

/* Sends a part of the hit back at the attacker's side of it: player runs a packet of value when test is damage. */
static void reflect_hit(SharedPlayer *player, const PendingHit *hit, f32 value, f32 test) {
    CDamageInfo packet;
    Barrel_FillDamagePacket(&packet, hit->target, (s32)value, hit->radius, hit->flags, hit->shield);
    if (test > 0.0f) {
        Barrel_RunDamageHook(player, &player->actor.behavior, &packet);
    }
}

/* A victim that strikes back marks its attacker for a while. */
static void mark_attacker(const PendingHit *hit, const SharedPlayer *victim, f32 cooldown) {
    SharedPlayer *attacker = hit->attacker;
    if (!(hit->damage > 0.0f) || attacker == NULL) {
        return;
    }
    if (victim != attacker && has_any(victim->fxFlags, 8U)) {
        attacker->fxFlags = ((u32)attacker->fxFlags | 0x4000U);
        attacker->jumpCooldown = cooldown;
    }
}

static void weaken_hit(PendingHit *hit, const SharedPlayer *protector, f32 factor) {
    if (has_any(protector->fxFlags, 0x200U)) {
        hit->damage *= factor;
        pack_hit(hit);
    }
}

/* A hit on a thing a player owns: the owner's powers and the attacker's apply. */
static void hit_owned_thing(PendingHit *hit, SharedPlayer *owner) {
    SharedPlayer *attacker = hit->attacker;
    if (attacker != NULL) {
        if (has_any(owner->fxFlags, 0x40U)) {
            heal_player(owner, owner, (s32)(hit->damage * k_damageEventScaleConstants[8]));
        }
        if (has_any(attacker->fxFlags, 0x10U)) {
            reflect_hit(owner, hit, hit->damage * 2.0f, hit->damage * k_damageEventScaleConstants[9]);
        }
        if (has_any(attacker->fxFlags, 0x1000U) && Particle_HasKindOneEntry(hit->target) != 0) {
            const s32 gain = (s32)hit->damage;
            hit->damage = 0.0f;
            heal_player(attacker, owner, gain);
        }
    }
    mark_attacker(hit, owner, k_damageEventScaleConstants[10]);
    weaken_hit(hit, owner, k_damageEventScaleConstants[11]);
}

/* A carried thing takes its carrier's protection. */
static void hit_carried_thing(PendingHit *hit, const LevelActor *owner) {
    if (hit->target->modelIndex != 1063 || owner->type != 1036) {
        return;
    }
    const SharedPlayer *carrier = (const SharedPlayer *)(owner->behavior.animation);
    if (carrier != NULL) {
        weaken_hit(hit, carrier, k_damageEventScaleConstants[11]);
    }
}

/* The attacker's powers that take all the damage from a player's thing. */
static void spare_thing(PendingHit *hit) {
    const SharedPlayer *attacker = hit->attacker;
    if (attacker == NULL) {
        return;
    }
    if (has_any(attacker->fxFlags, 0x800U)) {
        if (Particle_HasKindZeroEntry(hit->target) != 0 || Particle_HasKindTwoEntry(hit->target) != 0) {
            hit->damage = 0.0f;
        }
    }
    if (has_any(attacker->fxFlags, 0x400U)) {
        hit->damage = 0.0f;
    }
}

static void hit_thing(PendingHit *hit) {
    LevelActor *owner = ((Shared_Particle *)(void *)hit->target)->owner;
    if (owner == NULL || owner->kind != 1) {
        return;
    }
    if (has_any((u32)owner->flags, 0x300000U)) {
        hit_owned_thing(hit, (SharedPlayer *)(owner->behavior.animation));
    } else {
        hit_carried_thing(hit, owner);
    }
    spare_thing(hit);
}

/* The powers that act when a player is the victim. */
static void apply_victim_powers(PendingHit *hit, SharedPlayer *victim) {
    SharedPlayer *attacker = hit->attacker;
    if (attacker != NULL) {
        if (has_any(victim->fxFlags, 0x40U)) {
            heal_player(victim, victim, (s32)(hit->damage * k_damageEventScaleConstants[12]));
        }
        if (has_any(attacker->fxFlags, 0x10U)) {
            const f32 value = hit->damage * k_damageEventScaleConstants[13];
            reflect_hit(victim, hit, value, value);
        }
    }
    mark_attacker(hit, victim, k_damageEventScaleConstants[14]);
    weaken_hit(hit, victim, k_damageEventScaleConstants[15]);
}

static void hit_body(PendingHit *hit) {
    if (has_any((u32)hit->target->flags, 0x300000U)) {
        apply_victim_powers(hit, (SharedPlayer *)(hit->target->behavior.animation));
    }
    SharedPlayer *attacker = hit->attacker;
    if (attacker == NULL) {
        return;
    }
    if (has_any(attacker->fxFlags, 0x400U)) {
        hit->damage = 0.0f;
    }
    if (hit->damage > 0.0f) {
        attacker->impactTwistPending = (s32)(attacker->impactTwistPending == 0);
    }
}

static bool holds_reaching_weapon(s16 weapon) {
    return weapon == 0 || weapon == 17 || weapon == 16;
}

/* A hit on the held weapon of a player whose weapon reaches out of the body moves toward the body. Returns whether it
 * moved. */
static s32 pull_weapon_hit(LevelActor *object, CVector3 *position, f32 heightScale) {
    if (object->kind != 1 || !has_any((u32)object->flags, 0x300000U)) {
        return 0;
    }
    SharedPlayer *owner = (SharedPlayer *)(object->behavior.animation);
    if ((void *)object != (void *)&owner->weapon || !holds_reaching_weapon(owner->selectedWeapon)) {
        return 0;
    }
    CVector3 hit = *position;
    CVector3 origin = owner->actor.position0;
    Graphu64_InterpolateVector(position, 0.75f, &hit, &origin);
    position->y += Gobjinst_GetActorHeight(owner) * heightScale;
    return 1;
}

static inline f32 hitSize(LevelActor *target) {
    if (target->kind == 1) return Gobjinst_GetRootMeanSquareScale(target);
    else return k_damageEventScaleConstants[2];
}
static inline void hitImpulse(LevelActor *source, LevelActor *target, Shared_DamageParameters copied, CVector3 *out) {
    CVector3 direction;
    f32 radius, distance;
    radius = (f32)copied.radius * k_damageEventScaleConstants[6];
    radius *= Events_GetActorSizeScale(&target->kind);
    out->z = 0.0f;
    out->y = 0.0f;
    out->x = 0.0f;
    if (target->kind == 2) {
        Graphu64_SubtractVectors(&direction, &source->position0, &target->position0);
        distance = sqrtf(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
        Graphu64_NormalizeVec3(&direction.x);
        if (!(radius <= distance)) {
            Graphu64_ScaleVector(out, &direction, (f32)copied.impulse * (((radius - distance) / radius) * k_damageEventScaleConstants[7]));
        }
    }
}
static constexpr f32 k_damageHealthPoint = 1.0f / 256.0f; /* the game counts health in 256ths of a point */

/* A hit that reaches all around it also reaches the bodies of the dead. */
void Events_PushFallen(void *damager, CVector3 position, ContactEffectStyle style) {
    Shared_DamageParameters params;
    __builtin_memcpy(&params, &style, sizeof params);
    const FighterHit hit = {damager, position, (f32)params.damage * k_damageHealthPoint,
                            (f32)params.radius * k_damageEventScaleConstants[1], true};
    Fighter_PushFallen(&hit);
}

void Events_ApplyDamageEvent(LevelActor *source, LevelActor *target, s32 kind, CVector3 position, Shared_DamageParameters params, s32 falloff, s32 knockback, s32 flags) {
    (void)kind;
    PendingHit hit = {.target = target, .flags = flags};
    CVector3 impulse;

    if (has_any((u32)source->flags, 0x300000U)) {
        hit.attacker = (SharedPlayer *)(source->behavior.animation);
    }
    if (Events_CanDamageActor(source, target) == 0) {
        return;
    }
    const s32 pulled = pull_weapon_hit(target, &position, k_damageEventScaleConstants[0]);
    hit.radius = (f32)params.radius * k_damageEventScaleConstants[1];
    hit.radius *= hitSize(target);
    hit.damage = (f32)params.damage;
    hit.damage *= Events_ComputeDamageScale(source, target, position, hit.radius, falloff, flags, &hit.shield);
    if (hit.damage <= 0.0f) {
        return;
    }
    hitImpulse(source, target, params, &impulse);
    pack_hit(&hit);
    if (target->kind == 2) {
        hit_thing(&hit);
    } else if (target->kind == 1) {
        hit_body(&hit);
    }
    if (hit.damage == 0.0f) {
        return;
    }
    if (hit.attacker != NULL) {
        const FighterHit blow = {target, position, hit.damage * k_damageHealthPoint, hit.radius, falloff != 0};
        Fighter_NoteHit(hit.attacker, &blow);
    }
    Barrel_RunDamageHook(source, &source->behavior, &hit.packet);
    Events_ApplyDamageReaction(source, target, pulled, position, impulse, knockback, hit.shield, (u32)flags);
}


extern f32 Gobjinst_GetRootMeanSquareScale(void *target);



/* Forwards the actor, event value and three-component input with a zero final flag. */




/* Decides whether one actor may affect another: always when the override g_gameSettings.local is set; never for actors of the same kind or a target lacking flags 0x310000, nor, while visibilityEnabled_AnimpoolSpawnsceneeffect is set, when neither actor carries 0x300000; otherwise only when the target is in state 1, 4, 7 or 11. */



/* The event kind comes from level data: one the table has no row for has no handler. */
static void dispatch_event(void *sourceActor, void *targetActor, s32 eventKind, CVector3 eventPosition, ResourceManagerState eventParams) {
    if ((u32)eventKind >= sizeof(g_effectCallbackFlags) / sizeof(g_effectCallbackFlags[0])) {
        return;
    }
    if (((uintptr_t)(g_effectCallbackFlags[eventKind].handler)) != 0) {
        ((EventsDispatchCallbackCallback)(g_effectCallbackFlags[eventKind].handler))(sourceActor, targetActor, eventKind, eventPosition, eventParams);
    }
}

void Events_DispatchCallback(void *sourceActor, void *targetActor, s32 eventKind, CVector3 eventPosition, ResourceManagerState eventParams) {
    dispatch_event(sourceActor, targetActor, eventKind, eventPosition, eventParams);
}

void Events_ForwardCallback(void *sourceActor, void *targetActor, s32 eventKind, CVector3 eventPosition, ResourceManagerState eventParams) {
    dispatch_event(sourceActor, targetActor, eventKind, eventPosition, eventParams);
}

void Events_UpdateNodeAtPosition(void *actor, CVector3 input, s32 enableNodeFlag) {
    CVector3 output;
    void *value;

    InstHdr_CopyActorPositionAndModel(actor, input, &output, &value, 0, 0);
    if (enableNodeFlag != 0) {
        Region_SetNodeGroupFlag(value);
    } else {
        Region_ClearNodeGroupFlag(value);
#line 550
    }
}

f32 Events_GetActorSizeScale(u8 *other) {
    if (*other == 1) {
        return Gobjinst_GetRootMeanSquareScale(other);
    } else {
        return k_damageDefaultScale;
    }
}

_Static_assert(sizeof(Clip) <= sizeof(ContactEffectStyle), "Events_PlayClipEvent payload fits in the handler payload");
void Events_PlayClipEvent(void *unusedSource, void *targetActorArg, s32 unusedEventKind, CVector3 soundPosition,
                   ContactEffectStyle clipParamsBits) {
    Clip clipParams;
    __builtin_memcpy(&clipParams, &clipParamsBits, sizeof clipParams);
    intptr_t selected;
    f32 scale;
    (void)unusedSource;
    (void)unusedEventKind;

    scale = k_clipEventDefaultScale;
    selected = -1;
    if (g_gameSession.simFrozen != 0) {
        return;
    }

    if (targetActorArg != 0) {
        const u8 kind = *(const u8 *)targetActorArg;
        switch (kind) {
        case 1: {
            LevelActor *actor = targetActorArg;
            if (actor->definition != 0 && *((s32 *)(actor->definition)) == 1) {
                if (has_any(g_gameSettings.flags, 0x40U)) {
                    scale = k_clipEventFlagFortyScale;
                } else if (has_any(g_gameSettings.flags, 0x20U)) {
                    scale = k_clipEventFlagTwentyScale;
                }
            }
            selected = (intptr_t)actor;
            break;
        }
        case 0: {
            Shared_Particle *particle = targetActorArg;
            selected = (intptr_t)particle->ownerId;
            break;
        }
        case 2:
            selected = (intptr_t)targetActorArg;
            break;
        default:
            break;
        }
    }

    const SharedPlayer *holder = Weapon_Holder(targetActorArg);
    if (MeleeVocals_TakesClip((uint32_t)clipParams.frames, soundPosition, selected, holder, scale)) {
        return;
    }
    G_SoundShotGain((uint32_t)clipParams.frames, soundPosition, selected, holder, scale);
}

void Events_StopClipEvent(void *unused0, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    (void)unused0;
    (void)unused1;
    (void)unused2;
    (void)unusedPosition;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    G_SoundFlat((uint32_t)params.first);
}

void Events_SpawnActorEffect(void *actor, void *unused1, s32 unused2, CVector3 input, ContactEffectStyle paramsBits) {
    (void)unused1;
    (void)unused2;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Triple position;
    __builtin_memcpy(&position, &input, sizeof(position));
    Barrel_SpawnActorEffect(actor, params.first, position, 0);
}

s32 Events_AdjustWeaponHitPosition(void *levelActor, CVector3 *hitPosition) {
    return pull_weapon_hit(levelActor, hitPosition, k_weaponHitHeightScale);
}

s32 Events_CanAffectActor(char *actor, char *target)
{
    LevelActor *source = (LevelActor *)(void *)actor;
    LevelActor *destination = (LevelActor *)(void *)target;
    s32 flags;

    if (g_gameSettings.local != 0) {
        return 1;
    }
    if (source->type == destination->type) {
        return 0;
    }
    flags = destination->flags;
    if (!has_any((u32)flags, 0x310000U)) {
        return 0;
    }
    if (g_world.visibilityEnabled != 0 && !has_any((u32)source->flags, 0x300000U) && !has_any((u32)flags, 0x300000U)) {
        return 0;
    }
    switch (((struct ActorDefinitionFlagsView *)(destination->definition))->kind) {
#line 652
    case 1:
    case 4:
    case 7:
    case 11:
        return 1;
    default:
        return 0;
    }
}

#include "TYPES.H"
#include "COMMON/AIPROFILE.H"
extern f32 k_damageRadiusScale;
void Events_ComputeRadialImpulse(struct SharedPlayer *actor, u8 *other, PushStrength strength, PushScale scale, CVector3 *out) {
    CVector3 offset;
    f32 radius;
    f32 distance;
    radius = (f32)strength.value * k_damageRadiusScale;
    radius *= Events_GetActorSizeScale(other);
    out->x = out->y = out->z = 0.0f;
    if (*other == 2) {
        Graphu64_SubtractVectors(&offset, &actor->actor.position0, &((struct SharedPlayer *)(void *)other)->actor.position0);
        distance = sqrtf(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
        Graphu64_NormalizeVec3(&offset.x);
        if (!(radius <= distance)) {
            Graphu64_ScaleVector(out, &offset, (f32)scale.value * (((radius - distance) / radius) * k_damageEuropeanFalloffScale[0]));
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
