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
#include "TRIALS/BOSS_MATCH.H"

typedef struct DamageDefinition { s32 kind; } DamageDefinition;

#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"


extern s32 InstHdr_CanActorReceiveInteraction(void *);

/* Whether any bit of mask is set in a flag word. */
static inline int has_any(u32 flags, u32 mask) {
    return (flags & mask) != 0U;
}

/* Whether source may hurt target: never itself, nor when source is a player whose hit InstHdr_CanActorReceiveInteraction refuses;
 * a stand-in (category 2) is safe when its owner is a player canDamage protects, when source owns it and it has
 * property 0x40, or for source kind 1 on team 0xCA against kind 0x14; players (category 1) go through canDamage. */
static inline s32 canDamage(LevelActor *source, LevelActor *actor) {
    if (g_gameSettings.local) {
        return 1;
    }
    if (actor->type == source->type) {
        return 0;
    }
    if (!has_any(source->flags, 0x310000U)) {
        return 0;
    }
    if (g_world.visibilityEnabled && !has_any(actor->flags, 0x300000U) && !has_any(source->flags, 0x300000U)) {
        return 0;
    }
    switch (((DamageDefinition *)(source->definition))->kind) {
    case 1:
    case 4:
    case 7:
    case 11:
        return 1;
    default:
        return 0;
    }
}
s32 Events_CanDamageActor(LevelActor *source, LevelActor *target) {
    LevelActor *owner;
    Shared_Particle *standIn;
    if (source == target) {
        return 0;
    }
    if (has_any(source->flags, 0x300000U) && !InstHdr_CanActorReceiveInteraction(source)) {
        return 0;
    }
    if (target->kind != 1) {
        if (target->kind == 2) {
            standIn = (Shared_Particle *)target;
            owner = ((LevelActor *)(standIn->owner));
            if (owner) {
                if (owner->kind == 1 && !canDamage(source, owner)) {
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
    } else if (!canDamage(source, target)) {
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
        InstHdr_CopyActorPositionAndModel((TrackerAimActorView *)target, position,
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

/* Applies a hit's reaction: a player victim gets its hit flag, the attacker's screen shake, and (when the hit is
 * absorbed) a reflect-shield spark plus sound with the impulse cancelled; walking/flying attackers then take the
 * impulse and optionally turn toward the target. */
void Events_ApplyDamageReaction(LevelActor *source, LevelActor *target, s32 absorbImpulse, CVector3 position, CVector3 impulse,
                      s32 applyTurn, struct Shield *shield, u32 hitFlags) {
    s32 absorb = absorbImpulse;
    f32 angle;
    if (target->kind == 1) {
        target->behavior.flags = (s32)((u32)target->behavior.flags | 0x8000U);
        if (has_any(source->flags, 0x300000U) && ((SharedPlayer *)(source->behavior.animation))->view) {
            if (has_any(target->behavior.entry_flags, 0x4000U)) {
                Gsky_StartScaledShake(((SharedPlayer *)(source->behavior.animation))->view, k_damagePrimaryShakeLevel,
                                 100.0f, k_damagePrimaryShakeLevel, k_damagePrimaryShakeScale, 1, position);
            } else if (has_any(target->behavior.entry_flags, 0x2000U)) {
                Gsky_StartScaledShake(((SharedPlayer *)(source->behavior.animation))->view, k_damageSecondaryShakeLevel,
                                 50.0f, k_damageSecondaryShakeLevel, k_damageSecondaryShakeScale, 1, position);
            }
        }
        if (absorb) {
            if (shield && has_any(target->flags, 0x300000U) &&
                isReflectShield(shield)) {
                applyShieldReaction(target, ((SharedPlayer *)(target->behavior.animation)), position, impulse, shield->effectKind);
            }
            impulse.x = 0.0f; impulse.y = 0.0f; impulse.z = 0.0f;
        }
        if (has_any(target->flags, 0x300000U) && has_any(hitFlags, 0x200U)) {
            Link_DispatchActorLinks(source, 16, target);
        }
    }
    if (((DamageDefinition *)(source->definition))->kind == 1 || ((DamageDefinition *)(source->definition))->kind == 11) {
        Graphu64_AddVec3(&source->position1, &source->position1, &impulse);
        if (applyTurn) {
            angle = Barrel_GetSignedAngleToPoint((TrackerAimActorView *)source, target->position0);
            source->yaw += angle * k_damageTurnScale;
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
static inline void buildDamage(CDamageInfo *event, LevelActor *target, f32 damage, f32 radius, s32 flags, struct Shield **shield) {
    Barrel_FillDamagePacket(event, target, (s32)damage, radius, flags, *shield);
}
static inline void reflectedProjectile(SharedPlayer *player, LevelActor *target, f32 damage, f32 radius, s32 flags, struct Shield **shield) {
    CDamageInfo event;
    CDamageInfo *p = &event;
    buildDamage(p, target, damage * 2.0f, radius, flags, shield);
    if (damage * k_damageEventScaleConstants[9] > 0.0f) Barrel_RunDamageHook(player, &player->actor.behavior, p);
}
static inline void reflectedActor(SharedPlayer *player, LevelActor *target, f32 damage, f32 radius, s32 flags, struct Shield **shield) {
    CDamageInfo event;
    CDamageInfo *p = &event;
    f32 value = damage * k_damageEventScaleConstants[13];
    buildDamage(p, target, value, radius, flags, shield);
    if (value > 0.0f) Barrel_RunDamageHook(player, &player->actor.behavior, p);
}
static inline s32 adjustHit(LevelActor *target, CVector3 *position) {
    s32 adjusted;
    s16 ownerState;
    SharedPlayer *owner;
    CVector3 body, origin;
        adjusted = 0;
        if ((target->kind == 1) && has_any(target->flags, 0x300000U)) {
            owner = ((SharedPlayer *)(target->behavior.animation));
#line 268
            ownerState = owner->selectedWeapon;
            if (((void *)target == (void *)&owner->weapon) && (ownerState == 0 || ownerState == 17 || ownerState == 16)) {
                body = (*position);
                origin = owner->actor.position0;
                Graphu64_InterpolateVector(&(*position), 0.75f, &body, &origin);
                (*position).y += Gobjinst_GetActorHeight(owner) * k_damageEventScaleConstants[0];
                adjusted = 1;
            }
        }
        return adjusted;
}
static inline f32 hitSize(LevelActor *target) {
    if (target->kind == 1) return Gobjinst_GetRootMeanSquareScale(target);
    else return k_damageEventScaleConstants[2];
}
static inline void hitImpulse(LevelActor *source, LevelActor *target, Shared_DamageParameters copied, CVector3 *out) {
    CVector3 delta;
    CVector3 direction;
    CVector3 push;
    f32 orientation[4][4];
    f32 radius, distance;
    radius = (f32)copied.radius * k_damageEventScaleConstants[6];
    radius *= Events_GetActorSizeScale(&target->kind);
    out->z = 0.0f;
    out->y = 0.0f;
    out->x = 0.0f;
    if (target->kind == 2) {
        Graphu64_SubtractVectors(&direction, &source->position0, &target->position0);
        distance = sqrtf(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
        Graphu64_NormalizeVec3(&direction);
        if (!(radius <= distance)) {
            Graphu64_ScaleVector(out, &direction, (f32)copied.impulse * (((radius - distance) / radius) * k_damageEventScaleConstants[7]));
        }
    }
}
/** The weak points of a pack boss count, and no part of its base body. */
static struct Shield *shield_of(const LevelActor *self, const LevelActor *source, CVector3 position, struct Shield *shield) {
    return BossMatch_NoteHit(self, source, position) ? NULL : shield;
}

static inline f32 scaleHit(LevelActor *self, LevelActor *target, CVector3 position, f32 radius, s32 falloff, s32 flags, struct Shield **found) {
    SharedPlayer *player;
    s32 shielded;
    s32 scaled;
    s32 special;
    struct Shield *shield;
    f32 scale;
    f32 bottom;
    f32 top;
    f32 reach;
    f32 distance;
    CVector3 body;

    special = 0;
    shielded = 1;
    player = 0;
    scale = k_damageEventScaleConstants[3];
    scaled = 1;
    if (has_any(self->flags, 0x300000U)) {
        player = ((SharedPlayer *)(self->behavior.animation));
#line 327
    }
    if (g_gameSettings.local != 0 && has_any(flags, 0x200U)) {
        shielded = 0;
    }
    if (target->kind == 2) {
        if (target->modelIndex == 1028 || target->modelIndex == 1026) {
            special = 1;
        }
        if (target->kind == 2 && ((void *)(g_currentActorInstance.actor)) == (void *)self && g_currentActorInstance.matrixIndex != -1 && !special) {
            shield = &g_currentActorInstance.bounds;
            falloff = 0;
            goto have;
        }
    }
    shield = Gobjinst_FindNearestBoneBounds(self, position, &g_damageBoneBoundsShield) ? &g_damageBoneBoundsShield : 0;
have:
    shield = shield_of(self, target, position, shield);
    *found = shield;
    if (shielded && shield != 0) {
        scale *= shield->factor;
    }
    if (falloff != 0) {
        if (player != 0 && has_any(player->fxFlags, 2U) && scale == k_damageEventScaleConstants[4] && has_any(flags, 0x200U)) {
            scale = 0.0f;
        } else {
            body = self->position0;
            bottom = self->position0.y + self->eyeHeight;
            top = bottom + Gobjinst_GetActorHeight(self);
            if (top < position.y) {
                body.y = top;
            } else if (position.y < bottom) {
                body.y = bottom;
            } else {
                body.y = position.y;
            }
            reach = radius + Gobjinst_GetActorRadius(self);
            distance = Graphu64_GetPointDistance(&position, &body);
            if (reach < distance) {
                return 0.0f;
            }
            if (scaled) {
                /* A point inside a body of no size is at no distance from it, not 0 / 0 of the way out. */
                scale *= k_damageEventScaleConstants[5] - (reach > 0.0f ? distance / reach : 0.0f);
            }
        }
    }
    return scale;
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
    s32 restored2;
    s32 restored;
    f32 damage;
    CVector3 impulse;
    s32 adjusted;
    LevelActor *owner;
    SharedPlayer *ownerPlayer;
    s32 restored3;
    SharedPlayer *carrier;
    s32 maximum;
    s32 maximum2;
    u8 category;
    struct Shield *shield;
    LevelActor *projectile;
    CDamageInfo hit;
    CDamageInfo *event;
    f32 radius;
    s32 maximum3;
    SharedPlayer *attacker;
    SharedPlayer *victim;

    attacker = NULL;
    if (has_any(source->flags, 0x300000U)) {
        attacker = ((SharedPlayer *)(source->behavior.animation));
#line 399
    }
    if (Events_CanDamageActor(source, target) != 0) {
        adjusted = adjustHit(target, &position);
        radius = (f32) params.radius * k_damageEventScaleConstants[1];
        radius *= hitSize(target);
        damage = (f32)params.damage;
        damage *= scaleHit(source, target, position, radius, falloff, flags, &shield);
        if (!(damage <= 0.0f)) {
            hitImpulse(source, target, params, &impulse);
            event = &hit;
            Barrel_FillDamagePacket(event, target, (s32)damage, radius, flags, shield);
            category = target->kind;
            if (category == 2) {
                projectile = target;
                owner = ((Shared_Particle *)target)->owner;
#line 414
                if ((owner != NULL) && (owner->kind == 1)) {
                    if (has_any(owner->flags, 0x300000U)) {
                        ownerPlayer = ((SharedPlayer *)(owner->behavior.animation));
#line 417
                        if (attacker != NULL) {
                            if (has_any(ownerPlayer->fxFlags, 0x40U)) {
                                restored = ownerPlayer->health + (s32) (damage * k_damageEventScaleConstants[8]);
                                maximum = Player_GetMaxHealth(ownerPlayer);
                                if (restored < maximum) {
                                    maximum = restored;
                                }
                                storePlayerHealth(ownerPlayer, maximum);
                            }
                        }
                        if (attacker != NULL) {
                            {
                                if (has_any(attacker->fxFlags, 0x10U)) {
                                    reflectedProjectile(ownerPlayer, target, damage, radius, flags, &shield);
                                }
                                if ((attacker != NULL) && has_any(attacker->fxFlags, 0x1000U) && (Particle_HasKindOneEntry(projectile) != 0)) {
                                    restored2 = attacker->health + (s32) damage;
                                    maximum2 = Player_GetMaxHealth(ownerPlayer);
                                    if (restored2 < maximum2) {
                                        maximum2 = restored2;
                                    }
                                    damage = 0.0f;
                                    storePlayerHealth(attacker, maximum2);
                                }
                            }
                        }
                        if ((damage > 0.0f) && (attacker != NULL) && has_any(ownerPlayer->fxFlags, 8U) && (ownerPlayer != attacker)) {
                            attacker->fxFlags = (s32)((u32)attacker->fxFlags | 0x4000U);
                            attacker->jumpCooldown = (f32) k_damageEventScaleConstants[10];
                        }
                        if (has_any(ownerPlayer->fxFlags, 0x200U)) {
                            damage *= k_damageEventScaleConstants[11];
                            Barrel_FillDamagePacket(&hit, target, (s32)damage, radius, flags, shield);
                        }
                    } else if (target->modelIndex == 1063) {
                        carrier = NULL;
                        if (owner->type == 1036) {
                            carrier = ((SharedPlayer *)(owner->behavior.animation));
#line 455
                        }
                        if ((carrier != NULL) && has_any(carrier->fxFlags, 0x200U)) {
                            damage *= k_damageEventScaleConstants[11];
                            Barrel_FillDamagePacket(event, target, (s32)damage, radius, flags, shield);
                        }
                    }
                    if (attacker != NULL) {
                        if (has_any(attacker->fxFlags, 0x800U) && ((Particle_HasKindZeroEntry(projectile) != 0) || (Particle_HasKindTwoEntry(projectile) != 0))) {
                            damage = 0.0f;
                        }
                        if ((attacker != NULL) && has_any(attacker->fxFlags, 0x400U)) {
                            damage = 0.0f;
                        }
                    }
                }
            } else if (category == 1) {
                if (has_any(target->flags, 0x300000U)) {
                    victim = ((SharedPlayer *)(target->behavior.animation));
#line 473
                    if (attacker != NULL) {
                        if (has_any(victim->fxFlags, 0x40U)) {
                            restored3 = victim->health + (s32) (damage * k_damageEventScaleConstants[12]);
                            maximum3 = Player_GetMaxHealth(victim);
                            if (restored3 < maximum3) {
                                maximum3 = restored3;
                            }
                            storePlayerHealth(victim, maximum3);
                        }
                    }
                    if (attacker != NULL) {
                        {
                            if (has_any(attacker->fxFlags, 0x10U)) {
                                reflectedActor(victim, target, damage, radius, flags, &shield);
                            }
                        }
                    }
                    if ((damage > 0.0f) && (attacker != NULL) && (attacker != victim) && has_any(victim->fxFlags, 8U)) {
                        attacker->fxFlags = (s32)((u32)attacker->fxFlags | 0x4000U);
                        attacker->jumpCooldown = (f32) k_damageEventScaleConstants[14];
                    }
                    if (has_any(victim->fxFlags, 0x200U)) {
                        damage *= k_damageEventScaleConstants[15];
                        Barrel_FillDamagePacket(&hit, target, (s32)damage, radius, flags, shield);
                    }
                }
                if ((attacker != NULL) && has_any(attacker->fxFlags, 0x400U)) {
                    damage = 0.0f;
                }
                if ((damage > 0.0f) && (attacker != NULL)) {
                    attacker->impactTwistPending = (s32) (attacker->impactTwistPending == 0);
                }
            }
            if (damage != 0.0f) {
                if (attacker != NULL) {
                    const FighterHit blow = {target, position, damage * k_damageHealthPoint, radius, falloff != 0};
                    Fighter_NoteHit(attacker, &blow);
                }
                Barrel_RunDamageHook(source, &source->behavior, &hit);
                Events_ApplyDamageReaction(source, target, adjusted, position, impulse, knockback, shield, flags);
            }
        }
    }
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

    G_SoundAtGain(clipParams.frames, soundPosition, selected, scale);
}

void Events_StopClipEvent(void *unused0, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    G_SoundFlat(params.first);
}

void Events_SpawnActorEffect(void *actor, void *unused1, s32 unused2, CVector3 input, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Triple position;
    __builtin_memcpy(&position, &input, sizeof(position));
    Barrel_SpawnActorEffect(actor, params.first, position, 0);
}

s32 Events_AdjustWeaponHitPosition(void *levelActor, CVector3 *hitPosition) {
    CVector3 first;
    CVector3 second;
    LevelActor *object = levelActor;
    SharedPlayer *actor;
    s16 state;
    s32 result;

    result = 0;
    if ((object->kind == 1) && has_any(object->flags, 0x300000U)) {
        actor = ((SharedPlayer *)(object->behavior.animation));
#line 618
        if (levelActor == &actor->weapon) {
            state = actor->selectedWeapon;
            if ((state == 0) || (state == 17) || (state == 16)) {
                first = *hitPosition;
                second = ((LevelActor *)actor)->position0;
                Graphu64_InterpolateVector(hitPosition, 0.75f, &first, &second);
                hitPosition->y += Gobjinst_GetActorHeight(actor) * k_weaponHitHeightScale;
                result = 1;
            }
        }
    }
    return result;
}

s32 Events_CanAffectActor(char *actor, char *target)
{
    LevelActor *source = (LevelActor *)actor;
    LevelActor *destination = (LevelActor *)target;
    s32 flags;

    if (g_gameSettings.local != 0) {
        return 1;
    }
    if (source->type == destination->type) {
        return 0;
    }
    flags = destination->flags;
    if (!has_any(flags, 0x310000U)) {
        return 0;
    }
    if (g_world.visibilityEnabled != 0 && !has_any(source->flags, 0x300000U) && !has_any(flags, 0x300000U)) {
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
typedef struct PushStrength { u16 value; u16 pad; } PushStrength;
typedef struct PushScale { s8 value; } PushScale;
extern f32 k_damageRadiusScale;
void Events_ComputeRadialImpulse(struct SharedPlayer *actor, u8 *other, PushStrength strength, PushScale scale, CVector3 *out) {
    char frame[16];
    CVector3 offset;
    char scratch[80];
    f32 radius;
    f32 distance;
    radius = (f32)strength.value * k_damageRadiusScale;
    radius *= Events_GetActorSizeScale(other);
    out->x = out->y = out->z = 0.0f;
    if (*other == 2) {
        Graphu64_SubtractVectors(&offset, &actor->actor.position0, &((struct SharedPlayer *)other)->actor.position0);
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
