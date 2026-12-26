#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/VALUE_BITS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MATH_HELPERS.H"
#include "stddef.h"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

/* Updates a particle for one frame: halves the frame step for particles owned by a slowed object, measures its bounding
 * box, kills it or bounces it off its target when its type's rule says so (the German cartridge has a gentler rule
 * table), advances its spin and size (growing towards a capped target size, or dying when a size goes negative), lets
 * nearby players react to it, and when it moves or falls probes the ground through Collision_ProbeGround_de, orients itself to the
 * surface it hit and runs the collision responses its descriptor allows. g_frameElapsedTime (the frame step) is restored on
 * every exit after the early time check. */
extern float g_frameElapsedTime;




s32 Unicol_MoveActorWithCollision(Shared_Particle *particle, CVector3 pos, s32 *flags);

f32 Gobjinst_GetActorHeight(SharedPlayer *player);

void Graphu64_SubtractVectors(CVector3 *normal, CVector3 *pos, void *surface);


f32 Graphu64_GetSquaredDistance(CVector3 *a, CVector3 *b);

s32 Graphu64_NextRandom(void);

void Particle_UpdateTypedMotion(Shared_Particle *particle);

void Particle_DispatchOwnerContactLinks(Shared_Particle *particle);

void Particle_HandleInitialMaterialContact(Shared_Particle *particle);

void Particle_HandleTypedContact(Shared_Particle *particle);

void Particle_HandleSelectedSurfaceContact(Shared_Particle *particle);

void Particle_HandleMaterialContact(Shared_Particle *particle);

void Particle_HitTarget(void *particle);

void Particle_ApplyImpactResponse(Shared_Particle *particle);

void Particle_HandlePlayerContact(Shared_Particle *particle, SharedPlayer *player);

void Particle_DispatchSpatialContactEvents(Shared_Particle *particle);

void Particle_DispatchParticleContactEvents(Shared_Particle *particle);

void Particle_SpawnInterpolatedTrail(Shared_Particle *particle);

/* Squared distance from the particle to a player's position, raised by half the player's height unless the particle
 * is type 0x40F. */
static inline f32 Particle_GetPlayerTargetDistanceSquared(Shared_Particle *particle, SharedPlayer *player) {
    CVector3 pos;
    pos = player->actor.position0;
    if (particle->inst.type != 1039) {
        pos.y += Gobjinst_GetActorHeight(player) * 0.5f;
    }
    return Graphu64_GetSquaredDistance(&particle->inst.pos, &pos);
}


extern unsigned char Region_GetModelBlendByte59(const u16 *);

/* The flag words of particles, actors and effect records are signed where they are stored; these read and write them
 * as bit sets. */
#define BITS_HAS(value, mask) (((u32)(value) & (u32)(mask)) != 0U)
#define BITS_SET(field, mask) ((field) = (__typeof__(field))((u32)(field) | (u32)(mask)))
#define BITS_CLEAR(field, mask) ((field) = (__typeof__(field))((u32)(field) & ~(u32)(mask)))

/* An effect's event record (Shared_ParticleEvents) has one slot for each surface and impact kind. */
enum { PARTICLE_EVENT_SLOTS = 14 };

/* The slot of a kind read from level or model data. */
s32 Particle_EventSlot(s32 kind);
s32 Particle_EventSlot(s32 kind) {
    if (kind < 0 || kind >= PARTICLE_EVENT_SLOTS) {
        G_Fatal("an effect has no event slot %d of %d", (int)kind, PARTICLE_EVENT_SLOTS);
    }
    return kind;
}

#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"

extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "ENGINE/PARTICLE.H"


extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
extern void Particle_Release(void *, void *);
/* Picks an animation slot from a global mode, then plays the slot's effect, spawns its object at the owner or a fixed position, plays its sound, and flags the owner. Adapted from Particle_HandleMaterialContact, with the slot chosen by a switch on the material of the contact (the extra case below 7 that shares the default body is needed for the decision tree; its value is not recoverable), the constant triple, one argument, the dropped Graphu64_ScaleVector call, and the final test changed. */







extern s32 Region_TestPolygonSlopeFlag(struct Node75 *polygon);

extern unsigned char Region_GetModelBlendByte58(const u16 *);

extern void Particle_SpawnChildEffect(void *, s32, s32, s32);

/* Whether a particle is a projectile that hits actors, as InstCol_ProcessEntityContacts asks. */
static bool hits_actors(const Shared_Particle *particle) {
    const CCollisionInfo2_t *settings = (const CCollisionInfo2_t *)&particle->collisionFlags;
    return BITS_HAS(particle->flags, 0x100U) && settings->InstanceBehavior != 0 && BITS_HAS(settings->dwFlags, 0x10000U);
}

/* A projectile ends in the body of a dead fighter with the effect, the sound and the blast it has for flesh. It costs
 * nobody health but those its blast reaches. A boomerang flies on. */
static bool ends_in_fallen(Shared_Particle *particle) {
    enum { FLESH = 4, BOOMERANG = 1044, BOOMERANG_CHARGED = 1069 };
    CVector3 place;
    if (!hits_actors(particle) || !Fighter_FallenStops(particle, particle->prevPos, particle->inst.pos, &place) ||
        particle->inst.type == BOOMERANG || particle->inst.type == BOOMERANG_CHARGED) {
        return false;
    }
    const EffectEntry *desc = particle->desc;
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef);
    const s32 effect = events->effects[FLESH], model = events->particles[FLESH], sound = events->sounds[FLESH];
    particle->inst.pos = place;
    if (effect != 0xFFFF && BITS_HAS(g_effectCallbackFlags[effect].flags, 2U)) {
        Events_DeliverContactEffect(particle, particle, effect, -1, place, VALUE_BITS(ContactEffectStyle, events->parameters[FLESH]));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, -8, 1);
    }
    if (sound != 0xFFFF) {
        G_SoundAt((s16)sound, place, (intptr_t)particle);
    }
    Particle_Release(&g_world.batchSlotPool, particle);
    Particle_StopSound(particle);
    return true;
}

/* The explosion effects: the small one, the large one, and that of a warhead or a mine. */
enum { BLAST_SMALL = 1001, BLAST_LARGE = 1002, BLAST_WARHEAD = 1006 };
static constexpr u32 BLOOD_COLOURED = 0x2000000U; /* a descriptor flag: it takes the blood colour */
extern char g_actorParticleScene;

static bool is_blast(const Shared_Particle *particle) {
    return particle->inst.type == BLAST_SMALL || particle->inst.type == BLAST_LARGE ||
           particle->inst.type == BLAST_WARHEAD;
}

/* The mark of a hit: blood in the chosen blood colour and none with blood off, a scorch for a blast and a hole for the
 * rest. */
static void lay_mark(const Shared_Particle *particle, const EffectEntry *desc) {
    static const float red[4] = {0.40f, 0.01f, 0.01f, 0.85f}, green[4] = {0.10f, 0.36f, 0.04f, 0.85f};
    static const float soot[4] = {0.05f, 0.04f, 0.035f, 0.75f}, hole[4] = {0.04f, 0.04f, 0.04f, 0.80f};
    R_DecalKind kind = is_blast(particle) ? R_DECAL_SCORCH : R_DECAL_BULLET;
    const float *color = kind == R_DECAL_SCORCH ? soot : hole;
    if (BITS_HAS(desc->flags, BLOOD_COLOURED)) {
        if (g_gameSettings.bloodMode == 0) {
            return;
        }
        kind = R_DECAL_BLOOD;
        color = g_gameSettings.bloodMode == 2 ? green : red;
    }
    (void)Fx_SpawnImpactMark((RibbonWorld *)&g_actorParticleScene, g_currentActorInstance.origin,
                             g_currentActorInstance.normal, kind, color);
}

/* Per-frame step of one live particle: sizes its culling box, resolves target hit and death, grows and spins it,
 * applies influence to nearby players, then runs the move and collision passes. */
void Particle_Update(Shared_Particle *particle) {
    Box bounds;
    LevelActor *owner;
    LevelActor *target;
    SharedPlayer *player;
    f32 savedStep;
    f32 extent;
    f32 boxSpan; /* the larger scaled size, then the box height */
    f32 halfExtent; /* the box half-size, then the shake decay */
    f32 advance;
    f32 speed;
    f32 growStep;
    f32 goalSize;
    f32 influenceRange;
    s32 die;
    s32 bounce;
    s32 done;
    s8 newShake;
    owner = ((LevelActor *)(particle->owner));
    savedStep = g_frameElapsedTime;
    if (particle->time < 0.0f) {
        return;
    }
    /* A blast leaves its smoke in the first step of its life. */
    if (particle->time < savedStep && is_blast(particle)) {
        Fx_SpawnBlastSmoke((RibbonWorld *)&g_actorParticleScene, particle->inst.pos,
                           particle->inst.type == BLAST_SMALL ? 1.0f : 1.6f);
    }
    if (owner != NULL && owner->kind == 1 && BITS_HAS(owner->flags, 0x300000U) && owner->behavior.animation != NULL &&
        BITS_HAS(((struct SharedPlayer *)(owner->behavior.animation))->fxFlags, 0x2000U)) {
        g_frameElapsedTime = savedStep * 0.25f;
    }
    extent = particle->size.z;
    boxSpan = particle->size.y * extent;
    if (!(particle->size.x * extent <= boxSpan)) {
        boxSpan = particle->size.x * extent;
    }
    if (!(boxSpan <= extent)) {
        extent = boxSpan;
    }
    boxSpan = extent * 1.4142135f;
    halfExtent = boxSpan * 0.5f;
    bounds.min.x = particle->inst.pos.x - halfExtent;
    bounds.max.x = particle->inst.pos.x + halfExtent;
    bounds.min.y = particle->inst.pos.y - halfExtent;
    bounds.max.y = particle->inst.pos.y + boxSpan;
    bounds.min.z = particle->inst.pos.z - halfExtent;
    bounds.max.z = particle->inst.pos.z + halfExtent;
    if (BITS_HAS(particle->flags, 0x20000U)) {
        particle->time = 0.0f;
        particle->life = (__typeof__(particle->life))((f32)particle->lifetime * 32.0f);
        halfExtent = (f32)particle->quiver - g_frameElapsedTime * 6.0f;
        newShake = (__typeof__(newShake))((halfExtent < 0.0f) ? 0 : (s32)halfExtent);
        particle->quiver = (__typeof__(particle->quiver))newShake;
    }
    if (BITS_HAS(particle->flags, 0x10000U)) {
        target = ((LevelActor *)(particle->target));
#line 161
        switch (particle->inst.type) {
            case 11:
            case 45:
            case 79:
            case 1054:
                break;
            default:
                particle->time = 0.0f;
                particle->life = (__typeof__(particle->life))((f32)particle->lifetime * 32.0f);
                break;
        }
        die = 0;
        bounce = 0;
        switch (particle->inst.type) {
            case 298:
            case 306:
                die = 0;
                if (target->behavior.health == 0) {
                    bounce = 1;
                }
                break;
            case 2:
            case 15:
            case 86:
            case 273:
            case 294:
            case 1013:
                if (BITS_HAS(particle->flags, 0x4000000U) || !BITS_HAS(target->flags, 0x100U)) {
                    die = 1;
                } else if (BITS_HAS(target->flags, 0x300000U)) {
                    die = (f32)target->behavior.health <= 0.0f;
                } else {
                    die = (s32)((u32)target->behavior.flags & 0x20U);
                }
                bounce = 0;
                break;
            case 11:
                die = 0;
                if (target->behavior.state != 33 || !BITS_HAS(target->flags, 0x100U)) {
                    bounce = 1;
                }
                break;
            case 4:
                die = 0;
                if (target->behavior.state != 32 || !BITS_HAS(target->flags, 0x100U)) {
                    bounce = 1;
                }
                break;
            case 45:
            case 79:
                bounce = !BITS_HAS(target->flags, 0x100U);
                break;
            case 1054:
                die = 0;
                break;
            default:
                BITS_CLEAR(particle->flags, 0x10000U);
                break;
        }
        if (die || bounce) {
            particle->time = 0.0f;
            particle->space = PARTICLE_ALIGN_WORLD;
            particle->flags = (__typeof__(particle->flags))(((u32)particle->flags & ~0x30000U) | 0x40000U);
            particle->rot.z = (f32)(Graphu64_NextRandom() % 360) * 0.017453294f;
            particle->inst.velocity.y = 0.0f;
            if (BITS_HAS(particle->flags, 0x4000000U)) {
                particle->inst.velocity.x = -particle->direction.x;
                particle->inst.velocity.z = -particle->direction.z;
            } else {
                particle->inst.velocity.x = 0.0f;
                particle->inst.velocity.z = 0.0f;
            }
            particle->inst.region = 0;
            BITS_CLEAR(particle->collisionFlags, 0x4000U);
            if (bounce) {
                particle->life = 1;
            }
        }
    }
    if (BITS_HAS(particle->flags, 0x40000U)) {
        if (Unicol_MoveActorWithCollision(particle, particle->inst.pos, &particle->collisionFlags) && g_currentActorInstance.spaceHit != 0) {
            particle->space = PARTICLE_ALIGN_FLOOR;
        }
        if (BITS_HAS(particle->inst.instanceFlags, 0x1000U)) {
            BITS_SET(particle->flags, 4U);
        } else {
            BITS_CLEAR(particle->flags, 4U);
        }
    }
    particle->prevPos = particle->inst.pos;
    /* frames advanced this step at the particle frame rate, scaled by the game speed (15 = normal) */
    advance = g_frameElapsedTime * (f32)particle->lifetime;
    speed = g_particleSimulationTimeScale * 0.06666667f;
    particle->frame += advance * speed;
    if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x1000U)) {
#line 283
        growStep = g_frameElapsedTime * 10.24f;
        particle->size.x += growStep * particle->growth.x;
        particle->size.y += growStep * particle->growth.y;
        particle->size.z += g_frameElapsedTime * particle->growth.z;
        particle->size.x = (particle->size.x > 4096.0f) ? 4096.0f : particle->size.x;
        particle->size.y = (particle->size.y > 4096.0f) ? 4096.0f : particle->size.y;
        particle->size.z = (particle->size.z > 400.0f) ? 400.0f : particle->size.z;
    } else {
        goalSize = RW_MIN(particle->size.x * particle->growth.x, 4096.0f);
        particle->size.x += (goalSize - particle->size.x) * g_frameElapsedTime;
        goalSize = RW_MIN(particle->size.y * particle->growth.y, 4096.0f);
        particle->size.y += (goalSize - particle->size.y) * g_frameElapsedTime;
        goalSize = RW_MIN(particle->size.z * particle->growth.z, 400.0f);
        particle->size.z += (goalSize - particle->size.z) * g_frameElapsedTime;
        if (particle->size.x < 0.0f || particle->size.y < 0.0f || particle->size.z < 0.0f) {
            Particle_DispatchParticleContactEvents(particle);
            Particle_Release(&g_world.batchSlotPool, particle);
            Particle_StopSound(particle);
            g_frameElapsedTime = savedStep;
            return;
        }
    }
    particle->rot.x += particle->rotSpeed.x * g_frameElapsedTime;
    particle->rot.y += particle->rotSpeed.y * g_frameElapsedTime;
    particle->rot.z += particle->rotSpeed.z * g_frameElapsedTime;
    g_collisionCurrentActor->direction = particle->inst.velocity;
    Particle_DispatchSpatialContactEvents(particle);
    influenceRange = ((EffectEntry *)(particle->desc))->playerContactRadius;
#line 311
    if (!(influenceRange <= 0.0f)) {
        influenceRange *= 10.24f;
        influenceRange *= influenceRange;
        for (player = ((SharedPlayer *)(g_transientPlayerList)); player != NULL;) {
            done = 0;
            if (Particle_GetPlayerTargetDistanceSquared(particle, player) < influenceRange) {
                Particle_HandlePlayerContact(particle, player);
                if (particle->inst.type == 1039) {
                    done = 1;
                }
            }
            if (done) {
                player = NULL;
            } else {
                player = ((SharedPlayer *)(((SharedPlayer *)player)->next));
#line 326
            }
        }
    }
    Particle_UpdateTypedMotion(particle);
    if ((particle->restGate == 0.0f || (particle->inst.pos.y == 0.0f && particle->restGate < 0.0f)) &&
        particle->inst.velocity.x * particle->inst.velocity.x + particle->inst.velocity.y * particle->inst.velocity.y +
                particle->inst.velocity.z * particle->inst.velocity.z <
            0.001f) {
        g_frameElapsedTime = savedStep;
        return;
    }
    if (!BITS_HAS(particle->flags, 0x72000U)) {
        die = Unicol_MoveActorWithCollision(particle, particle->inst.pos, &particle->collisionFlags);
        if (ends_in_fallen(particle)) {
            g_frameElapsedTime = savedStep;
            return;
        }
        if (BITS_HAS(particle->inst.instanceFlags, 0x1000U)) {
            BITS_SET(particle->flags, 4U);
        } else {
            BITS_CLEAR(particle->flags, 4U);
        }
        if (particle->inst.type == 104 && ((void *)(g_currentActorInstance.actor))!= NULL) {
#line 345
            ((particle->target) = (void *)(((uintptr_t)(g_currentActorInstance.actor))));
#line 346
        }
        if (die) {
            if (((void *)(g_currentActorInstance.actor))!= NULL) {
#line 349
                Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, &g_currentActorInstance.origin);
            } else if (g_currentActorInstance.pointHit != 0) {
                Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, &g_currentActorInstance.pointHitPosition);
            } else if (g_currentActorInstance.materialHit != 0) {
                Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, &g_currentActorInstance.materialHitPosition);
            } else if (g_currentActorInstance.spaceHit != 0) {
                Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, &g_currentActorInstance.spaceHitPosition);
                if (particle->space == PARTICLE_ALIGN_WORLD) {
                    particle->space = PARTICLE_ALIGN_FLOOR;
                }
            } else if (g_currentActorInstance.typedHit != 0) {
                Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, &g_currentActorInstance.typedHitPosition);
            }
            Graphu64_NormalizeVec3(&particle->direction);
        }
        Particle_DispatchOwnerContactLinks(particle);
        if (g_currentActorInstance.typedHit != 0) {
            Particle_HandleTypedContact(particle);
        }
        if (BITS_HAS(particle->flags, 0x100U)) {
            if (g_currentActorInstance.materialHit != 0) {
                if (!BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x10000000U)) {
#line 371
                    Particle_HandleInitialMaterialContact(particle);
                }
                if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x800U)) {
#line 374
                    particle->mode1 = 1;
                }
            }
            if (BITS_HAS(particle->flags, 0x100U)) {
                if (((void *)(g_currentActorInstance.actor))!= NULL) {
#line 379
                    if (BITS_HAS(particle->collisionFlags, 0x4000U) &&((LevelActor *)(g_currentActorInstance.actor))->kind == 0) {
#line 380
                        Particle_ApplyImpactResponse(particle);
                    } else {
                        Particle_HitTarget(particle);
                    }
                    if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x800U)) {
#line 385
                        particle->mode1 = 1;
                    }
                }
                if (BITS_HAS(particle->flags, 0x100U) && g_currentActorInstance.surfaceHitKind != 0 && !BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x20000000U)) {
#line 389
                    if (g_currentActorInstance.surfaceHitKind == 1) {
                        Particle_HandleSelectedSurfaceContact(particle);
                    } else {
                        Particle_HandleMaterialContact(particle);
                    }
                }
            }
        }
    }
    if (((u32)particle->flags & 0x8100U) == 0x100U) {
        Particle_SpawnInterpolatedTrail(particle);
    }
    g_frameElapsedTime = savedStep;
}

void Particle_HandleInitialMaterialContact(Shared_Particle *particle) {
    struct IntPair pair;
    CQuatern rotation;
    CVector3 position;
    s32 surfaceIndex;
    struct Shared_ParticleEvents *events;
    s32 surfaceKind;
    s32 effectId;
    s32 kind;
    s32 sound;
    EffectEntry *desc;
    struct IntPair *eventParameters;

    if (BITS_HAS(particle->flags, 0x400U)) {
        if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x800U)) {
#line 419
            goto skip_effects;
        }
    }
    {
        surfaceKind = Region_GetModelBlendByte59(0);
        if (surfaceKind == 10) {
            surfaceKind = 0;
        }
        surfaceKind = Particle_EventSlot(surfaceKind);
        desc =((EffectEntry *)(particle->desc));
#line 428
        surfaceIndex = surfaceKind;
        events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef)));
#line 430
        kind = events->particles[surfaceIndex];
        effectId = events->effects[surfaceIndex];
        eventParameters = &events->parameters[surfaceKind];
        pair = *eventParameters;
        sound = events->sounds[surfaceIndex];
#line 435
        if (effectId != 0xFFFF) {
            Events_DeliverContactEffect(particle, particle, effectId, -1, g_currentActorInstance.materialHitPosition, VALUE_BITS(ContactEffectStyle, pair));
        }
        if (kind != 0xFFFF) {
            if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x10U)) {
#line 440
                position = g_currentActorInstance.direction;
            } else {
                position = particle->inst.velocity;
            }
            rotation = Graphu64_BuildDirectionQuaternion(&position);
            Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, particle,
                          ((particle->owner)),
#line 447
                          ((s32 *)(particle->ownerId)),
                          particle->target, kind,
#line 449
                          position, *(CQuatern *)&rotation, g_currentActorInstance.materialHitPosition, 0,
                          g_currentActorInstance.materialHitSpace,
                          (s32)(((u32)particle->flags & 0x200006U) | 1U));
        }
        if (sound != 0xFFFF) {
            G_SoundAt((s16)sound, g_currentActorInstance.materialHitPosition, -1);
        }
    }
skip_effects:
    Graphu64_ScaleVector(&particle->rotSpeed, &particle->rotSpeed,
                  particle->rotationScale);
    BITS_SET(particle->flags, 0x400U);
    if (particle->mode1 == 1) {
        Particle_Release(&g_world.batchSlotPool, particle);
        Particle_StopSound(particle);
    }
}

void Particle_HandleTypedContact(Shared_Particle *particle) {
    struct IntPair pair;
    CQuatern rotation;
    CVector3 position;
    s32 surfaceIndex;
    struct Shared_ParticleEvents *events;
    s32 surfaceKind;
    s32 effectId;
    s32 kind;
    s32 sound;
    EffectEntry *desc;
    struct IntPair *eventParameters;

    switch (g_currentActorInstance.contactAuxValue) {
    case 1:
    default:
        surfaceKind = 1;
        break;
    case 7:
        surfaceKind = 7;
        break;
    case 8:
        surfaceKind = 8;
        break;
    }
    desc = ((EffectEntry *)(particle->desc));
#line 493
    surfaceIndex = surfaceKind;
    events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef)));
#line 495
    kind = events->particles[surfaceIndex];
    effectId = events->effects[surfaceIndex];
    eventParameters = &events->parameters[surfaceKind];
    pair = *eventParameters;
    sound = events->sounds[surfaceIndex];
#line 500
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1, g_currentActorInstance.typedHitPosition, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (kind != 0xFFFF) {
        if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x10U)) {
#line 505
            position = g_currentActorInstance.direction;
        } else {
            position = particle->inst.velocity;
        }
        rotation = Graphu64_BuildDirectionQuaternion(&position);
        Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, particle,
                      ((particle->owner)),
#line 512
                      ((s32 *)(particle->ownerId)),
                      particle->target, kind,
#line 514
                      position, *(CQuatern *)&rotation, g_currentActorInstance.typedHitPosition, 0,
                      -5,
                      (s32)(((u32)particle->flags & 0x200006U) | 1U));
    }
    if (sound != 0xFFFF) {
        G_SoundAt((s16)sound, g_currentActorInstance.typedHitPosition, -1);
    }
    BITS_SET(particle->flags, 0x200U);
    if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x20000U)) {
#line 523
        Particle_Release(&g_world.batchSlotPool, particle);
        Particle_StopSound(particle);
    }
}

void Particle_HandleSelectedSurfaceContact(Shared_Particle *particle) {
    struct IntPair pair;
    CQuatern rotation;
    CVector3 position;
    s32 surfaceIndex;
    struct Shared_ParticleEvents *events;
    s32 surfaceKind;
    s32 effectId;
    s32 kind;
    s32 sound;
    EffectEntry *desc;
    struct IntPair *eventParameters;

    if (Region_TestPolygonSlopeFlag(0) != 0) {
        surfaceKind = Region_GetModelBlendByte59(0);
    } else {
        surfaceKind = Region_GetModelBlendByte58(0);
    }
    if (surfaceKind == 10) {
        surfaceKind = 0;
    }
    surfaceKind = Particle_EventSlot(surfaceKind);
    desc = ((EffectEntry *)(particle->desc));
#line 550
    surfaceIndex = surfaceKind;
    events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef)));
#line 552
    kind = events->particles[surfaceIndex];
    effectId = events->effects[surfaceIndex];
    eventParameters = &events->parameters[surfaceKind];
    pair = *eventParameters;
    sound = events->sounds[surfaceIndex];
#line 557
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1, g_currentActorInstance.spaceHitPosition, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (kind != 0xFFFF) {
        if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x10U)) {
#line 562
            position = g_currentActorInstance.direction;
        } else {
            position = particle->inst.velocity;
        }
        rotation = Graphu64_BuildDirectionQuaternion(&position);
        Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, particle,
                      ((particle->owner)),
#line 569
                      ((s32 *)(particle->ownerId)),
                      particle->target, kind,
#line 571
                      position, *(CQuatern *)&rotation, g_currentActorInstance.spaceHitPosition, 0,
                      -3,
                      (s32)(((u32)particle->flags & 0x200006U) | 1U));
    }
    if (sound != 0xFFFF) {
        G_SoundAt((s16)sound, g_currentActorInstance.spaceHitPosition, -1);
    }
    Graphu64_ScaleVector(&particle->rotSpeed, &particle->rotSpeed,
                  particle->rotationScale);
    BITS_SET(particle->flags, 0x200U);
    if (particle->mode2 == 1) {
        Particle_Release(&g_world.batchSlotPool, particle);
        Particle_StopSound(particle);
    }
}

void Particle_HandleMaterialContact(Shared_Particle *particle) {
    struct IntPair pair;
    CQuatern rotation;
    CVector3 position;
    s32 surfaceIndex;
    struct Shared_ParticleEvents *events;
    s32 surfaceKind;
    s32 effectId;
    s32 kind;
    s32 sound;
    EffectEntry *desc;
    struct IntPair *eventParameters;

    surfaceKind = Region_GetModelBlendByte59(0);
    if (surfaceKind == 10) {
        surfaceKind = 0;
    }
    surfaceKind = Particle_EventSlot(surfaceKind);
    desc = ((EffectEntry *)(particle->desc));
#line 605
    surfaceIndex = surfaceKind;
    events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef)));
#line 607
    kind = events->particles[surfaceIndex];
    effectId = events->effects[surfaceIndex];
    eventParameters = &events->parameters[surfaceKind];
    pair = *eventParameters;
    sound = events->sounds[surfaceIndex];
#line 612
    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1, g_currentActorInstance.spaceHitPosition, VALUE_BITS(ContactEffectStyle, pair));
    }
    if (kind != 0xFFFF) {
        if (BITS_HAS(((EffectEntry *)(particle->desc))->flags, 0x10U)) {
#line 617
            position = g_currentActorInstance.direction;
        } else {
            position = particle->inst.velocity;
        }
        rotation = Graphu64_BuildDirectionQuaternion(&position);
        Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, particle,
                      ((particle->owner)),
#line 624
                      ((s32 *)(particle->ownerId)),
                      particle->target, kind,
#line 626
                      position, *(CQuatern *)&rotation, g_currentActorInstance.spaceHitPosition, 0,
                      -2,
                      (s32)(((u32)particle->flags & 0x200006U) | 1U));
    }
    if (sound != 0xFFFF) {
        G_SoundAt((s16)sound, g_currentActorInstance.spaceHitPosition, -1);
    }
    Graphu64_ScaleVector(&particle->rotSpeed, &particle->rotSpeed,
                  particle->rotationScale);
    BITS_SET(particle->flags, 0x200U);
    if (particle->mode2 == 1) {
        Particle_Release(&g_world.batchSlotPool, particle);
        Particle_StopSound(particle);
    }
}

extern char g_actorParticleScene;
extern s32 Barrel_GetImpactSlot(void *);
extern void Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *, void *);
#include "FX/PARTICLE_LIFECYCLE.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
/* A damage effect's value (g_effectCallbackFlags flags & 4) is Shared_DamageParameters; the hit scales its damage. */
static inline struct IntPair scaleDamageValue(struct IntPair value, f32 scale) {
    Shared_DamageParameters damage;
    __builtin_memcpy(&damage, &value, sizeof damage);
    damage.damage = (u16)(s16)((f32)(s16)damage.damage * scale);
    __builtin_memcpy(&value, &damage, sizeof value);
    return value;
}

#include "INSTHDR/INSTHDR_GETACTORSHADOWRADIUS.H"
void Graphu64_ConvertMatrixToFloat(f32 *, void *);
extern void Gobjinst_ApplyImpactBoneTwist(void *, void *, void *, CVector3, CVector3, s32);
void Graphu64_InvertAffineMatrix(f32 *, f32 *);
void Graphu64_TransformDirection(f32 *, CVector3 *, CVector3 *);
s32 InstHdr_ReturnUnusedActorStatus(void);
void PitchMatrixLocal(f32 *, f32);
static __inline__ void attachParticle(Shared_Particle *particle, f32 *transform, s32 action) {
    f32 localTransform[16];
    f32 inverse[16];
    CVector3 direction;
    LevelActor *attached;
    CollisionResult *scene;
    attached=((LevelActor *)(g_currentActorInstance.actor));
#line 675
    if (transform) Graphu64_InvertAffineMatrix(inverse, transform);
    else {
        Graphu64_ConvertMatrixToFloat(localTransform, &((PackedMatrixWords *)(attached->animationMatrices))[g_currentActorInstance.matrixIndex]);
#line 678
        Graphu64_InvertAffineMatrix(inverse, localTransform);
    }
    scene=&g_currentActorInstance;
    Graphu64_TransformPoint(inverse, &scene->origin, &particle->attachmentPosition);
    direction=scene->direction;
    Graphu64_NormalizeVec3(&direction);
    Graphu64_TransformDirection(inverse, &direction, &particle->inst.velocity);
    BITS_SET(particle->flags, 0x10000U);
    ((particle->target) = (attached));
#line 687
    particle->collisionNode=(__typeof__(particle->collisionNode))g_currentActorInstance.matrixIndex;
    if (particle->inst.type==86 && action==2) BITS_SET(particle->flags, 0x4000000U);
}
void Particle_HitTarget(void *particle) {
    LiveParticle *actor = particle;
    struct IntPair primary, secondary;
    f32 boneMatrix[16];
    void *handle;
    s32 mode, enabled, hasMatrix, action, special;
    s32 model, effect, sound, extraEffect; u16 type;
    LevelActor *source, *owner, *hit;
    void *other;
    struct Shared_ParticleEvents *actions;
    struct Shared_ParticleEvents *extraActions;
    EffectEntry *definition;
    s32 draw;
    owner=0;
    source=((LevelActor *)(g_currentActorInstance.actor));
#line 722
    enabled=1;
    special=0;
    hasMatrix=0;
    definition=((EffectEntry *)(actor->particle.desc));
#line 726
    if (InstHdr_UsesDefaultDefinitionHandling(source)) mode=actor->particle.mode1+0; /* promoted with its sign */
    else mode=actor->particle.mode0+0;
    if (!actor->particle.inst.region) actor->particle.inst.region=0;
    if (g_currentActorInstance.matrixIndex!=-1) {
        action=Barrel_GetImpactSlot(source);
        if (action!=9) {
            action=g_currentActorInstance.bounds.effectKind+0;
            if (actor->particle.inst.type==13) action=4;
            owner=((LevelActor *)(g_currentActorInstance.actor));
#line 735
            if (BITS_HAS(owner->flags, 0x3000000U)) {
                Graphu64_ConvertMatrixToFloat(boneMatrix, &((PackedMatrixWords *)(owner->alternateAnimationMatrices))[g_currentActorInstance.matrixIndex]);
#line 737
                hasMatrix=1;
                if (BITS_HAS(owner->flags, 0x1000000U)) {
                    Gobjinst_ApplyImpactBoneTwist(owner, &owner->behavior.flags, boneMatrix, g_currentActorInstance.origin, g_currentActorInstance.direction, g_currentActorInstance.matrixIndex);
                }
                if (BITS_HAS(owner->flags, 0x2000000U)) {
                    type=actor->particle.inst.type;
                    if (type==298 || type==306) {
                        if (*((s32 *)(owner->definition))==11) {
#line 745
                            special=((SharedPlayer *)(owner))->extraUses<1;
                            if (special) ((SharedPlayer *)(owner))->extraUses++;
                        }
                    }
                    if (actor->particle.inst.type==86 || actor->particle.inst.type==2 || actor->particle.inst.type==294 || actor->particle.inst.type==15 ||
                        special || (actor->particle.inst.type==11 && ((u32)g_currentActorInstance.bounds.attachmentMode&3U)==1U)) {
                        attachParticle(&actor->particle, boneMatrix, action);
                        if (actor->particle.activeSwooshes) {
                            Particle_UpdateMatrix(actor);
                            Fx_DetachParticleSwooshes(&g_actorParticleScene, actor);
                        }
                        handle=actor->particle.handle;
                        if (handle) { Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, ((struct CDLight_t *)(handle))); actor->particle.handle=0; }
#line 758
                    }
                }
            }
        }
    } else action=Barrel_GetImpactSlot(source);
    if (action==5) { action=4; BITS_SET(actor->particle.flags, 2U); }
    if (Particle_HasSurfaceFlag(actor) && action<6 && action>=4) action=6;
    action=Particle_EventSlot(action);
    actions=((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, definition->impactRef)));
#line 766
    model=actions->particles[action]; effect=actions->effects[action];
    primary=actions->parameters[action];
    sound=actions->sounds[action];
#line 769
    if (source->kind==1) {
        owner=source;
        if (owner->behavior.updateStatus != 0) owner->behavior.updateStatus(owner, &owner->behavior, actor);
#line 772
        if (InstHdr_ReturnUnusedActorStatus()) enabled=0;
        if (BITS_HAS(owner->behavior.flags, 2U)) enabled=0;
    }
    if (effect!=0xffff) {
        if (BITS_HAS(g_effectCallbackFlags[effect].flags, 4U)) {
            if (actor->particle.inst.type==86) primary=scaleDamageValue(primary, actor->scale);
        }
        other=source;
        if (BITS_HAS(g_effectCallbackFlags[effect].flags, 2U)) other=actor;
        Events_DeliverContactEffect(other, actor, effect, -1, g_currentActorInstance.origin, VALUE_BITS(ContactEffectStyle, primary));
    }
    if (action!=4) {
        draw=1;
        if (g_gameSettings.local) {
            draw=*((s32 *)(source->definition))!=11;
#line 787
            if (mode==actor->particle.mode1) draw=0;
        }
        if (draw) {
            extraActions=((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, definition->impactRef)));
#line 791
            extraEffect=extraActions->effects[4];
            if (extraEffect!=0xffff) {
                secondary=extraActions->parameters[4];
                if (BITS_HAS(g_effectCallbackFlags[extraEffect].flags, 4U)) {
                    other=source;
                    if (BITS_HAS(g_effectCallbackFlags[extraEffect].flags, 2U)) other=actor;
                    Events_DeliverContactEffect(other, actor, extraEffect, -1, g_currentActorInstance.origin, VALUE_BITS(ContactEffectStyle, secondary));
                }
            }
        }
    }
    if (model!=0xffff) Particle_SpawnChildEffect(actor, model, -8, enabled);
    if (sound!=0xffff) {
            G_SoundAt((s16)sound, g_currentActorInstance.origin, (intptr_t)actor);
#line 808
    }
    if (!BITS_HAS(actor->particle.flags, 0x30000U)) {
        Shared_Particle *linked=g_world.batchSlotPool.last; /* the effect the hit spawned last */
        /* A hit that struck no bone has no bone matrix to stick the effect to, and may have no owner. */
        if (actor->particle.inst.type==1007 && linked && g_currentActorInstance.matrixIndex!=-1 && owner != NULL && ((uintptr_t)(owner->alternateAnimationMatrices)) && linked->inst.type==1054 && action!=9) {
            linked->rot=g_collisionCurrentActor->point;
            if (!hasMatrix) Graphu64_ConvertMatrixToFloat(boneMatrix, &((PackedMatrixWords *)(owner->alternateAnimationMatrices))[g_currentActorInstance.matrixIndex]);
#line 816
            PitchMatrixLocal(boneMatrix, 3.141593f);
            if (((LevelActor *)(g_collisionCurrentActor->actor))->kind==1) {
#line 818
                if (*((s32 *)(((LevelActor *)(g_collisionCurrentActor->actor))->definition))==2) Graphu64_ConvertMatrixToFloat(boneMatrix, &((PackedMatrixWords *)(owner->alternateAnimationMatrices))[g_currentActorInstance.matrixIndex]);
#line 819
                hit=((LevelActor *)(g_collisionCurrentActor->actor));
#line 820
                if (hit->kind==1 && (BITS_HAS(hit->flags, 0x300000U) || *((s32 *)(hit->definition))==2)) {
#line 821
                    attachParticle(linked, boneMatrix, action);
                }
            }
        }
        if (mode==1 || (effect!=0xffff && BITS_HAS(g_effectCallbackFlags[effect].flags, 1U))) {
            Particle_Release(&g_world.batchSlotPool, actor);
            Particle_StopSound(actor);
        }
    }
}

extern void Player_SetPlayerResetPosition(void *, CVector3 *);
extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

/* Reacts to a particle striking the current attachment target. The target picks the impact slot (slot 5 becomes slot 4
 * and sets flag 2). Under the controlled-impact mode (g_gameSettings.local) descriptor slot 12 or 10 fires its event, particle
 * and sound at the particle. Otherwise slots 0, 2 and 3 leave a mark when the descriptor has flag 0x800000; a particle
 * whose response byte is 8 is handed to a kind 1 owner (flag 0x20000) or expires; types 0x56, 0x126, 0xCD and 0xF move
 * to the impact point and release their swooshes and light; then the particle is pushed off the surface along the hit
 * normal and the slot's event, particle and sound fire at the impact point (event table flag 2 makes the particle, not
 * the target, the event source). The particle is removed when its response byte is 1 and flags 0x30000 are clear. */
void Particle_ApplyImpactResponse(Shared_Particle *particle) {
    EffectEntry *desc, *controlledDesc;
    struct Shared_ParticleEvents *events;
    LevelActor *target;
    void *eventSource;
    s32 hit;
    s32 event;
    s32 particleType, eventType, soundType;
    s32 model, sound, effect;
    struct IntPair params;
    CVector3 normal;
    struct IntPair controlledParams;
    LevelActor *owner;

    target = ((LevelActor *)(g_currentActorInstance.actor));
#line 858
    desc = ((EffectEntry *)(particle->desc));
#line 859
    hit = Barrel_GetImpactSlot(target);
    if (hit == 5) {
        hit = 4;
        BITS_SET(particle->flags, 2U);
    }
    if (g_gameSettings.local &&Particle_HasSurfaceFlag(particle)) {
        controlledDesc = ((EffectEntry *)(particle->desc));
#line 866
        event = Particle_HasSurfaceFlag(particle) ? 12 : 10;
        events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, controlledDesc->impactRef)));
        particleType = events->particles[event];
        eventType = events->effects[event];
        controlledParams = events->parameters[event];
        soundType = events->sounds[event];
#line 871
        if (eventType != 0xFFFF) {
            Events_DeliverContactEffect(particle, particle, eventType, -1, particle->inst.pos, VALUE_BITS(ContactEffectStyle, controlledParams));
        }
        if (particleType != 0xFFFF) {
            Particle_SpawnChildEffect(particle, particleType, particle->space, 1);
        }
        if (soundType != 0xFFFF) {
            G_SoundAt(soundType, particle->inst.pos, -1);
        }
    } else {
        switch (hit) {
        case 0:
        case 2:
        case 3:
            if (BITS_HAS(desc->flags, 0x800000U)) {
                lay_mark(particle, desc);
            }
            break;
        default:
            break;
        }
        if (particle->mode1 == 8 || particle->mode2 == 8) {
            owner = ((LevelActor *)(particle->owner));
            if (BITS_HAS(g_currentActorInstance.contactValue, 0x1000000U) && owner != NULL && owner->kind == 1 && BITS_HAS(owner->flags, 0x300000U)) {
                BITS_SET(particle->flags, 0x20000U);
                particle->inst.pos = g_currentActorInstance.origin;
                particle->inst.velocity = g_currentActorInstance.direction;
                Player_SetPlayerResetPosition(owner->behavior.animation, &particle->inst.pos);
            } else {
                particle->life = 1;
            }
        }
        if (particle->inst.type == 86 || particle->inst.type == 294 || particle->inst.type == 205 ||
            particle->inst.type == 15) {
            BITS_SET(particle->flags, 0x20000U);
            particle->inst.pos = g_currentActorInstance.origin;
            particle->inst.velocity = g_currentActorInstance.direction;
            if (particle->activeSwooshes) {
                Particle_UpdateMatrix(particle);
                Fx_DetachParticleSwooshes(&g_actorParticleScene, particle);
            }
            if (particle->handle) {
                Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, ((struct CDLight_t *)(particle->handle)));
#line 911
                particle->handle = 0;
            }
        }
        normal = g_currentActorInstance.normal;
        Graphu64_NormalizeVec3(&normal.x);
        Graphu64_ScaleVector(&normal, &normal, 1.024f);
        Graphu64_AddVec3(&particle->inst.pos, &particle->inst.pos, &normal);
        events = ((struct Shared_ParticleEvents *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef)));
        model = events->particles[hit];
        effect = events->effects[hit];
        params = events->parameters[hit];
        sound = events->sounds[hit];
#line 922
        if (effect != 0xFFFF) {
            eventSource = target;
            if (BITS_HAS(g_effectCallbackFlags[effect].flags, 2U)) {
                eventSource = particle;
            }
            Events_DeliverContactEffect(eventSource, particle, effect, -1, g_currentActorInstance.origin, VALUE_BITS(ContactEffectStyle, params));
        }
        if (model != 0xFFFF) {
            Particle_SpawnChildEffect(particle, model, -8, 1);
        }
        if (sound != 0xFFFF) {
            G_SoundAt(sound, g_currentActorInstance.origin, (intptr_t)particle);
#line 934
        }
        if (BITS_HAS(particle->flags, 0x30000U)) {
            return;
        }
        if (particle->mode1 != 1) {
            return;
        }
    }
    Particle_Release(&g_world.batchSlotPool, particle);
    Particle_StopSound(particle);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
