#include "ENGINE/BITS.H"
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
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/MATH_HELPERS.H"
#include "stddef.h"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/IMAGE_PLAY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "renderer/r_shots.h"
#include "renderer/r_smoke.h"

/* Updates a particle for one frame: slows the frame step of a particle whose owner is slowed, kills it or bounces it off
 * its target when its type's rule says so (the German cartridge has a gentler rule table), advances its spin and size
 * (growing towards a capped target size, or dying when a size goes negative), lets
 * nearby players react to it, and when it moves or falls probes the ground through Collision_ProbeGround_de, orients itself to the
 * surface it hit and runs the collision responses its descriptor allows. */


s32 Unicol_MoveActorWithCollision(Shared_Particle *particle, CVector3 pos, s32 *flags, f32 frameStep);

f32 Gobjinst_GetActorHeight(SharedPlayer *player);

void Graphu64_SubtractVectors(CVector3 *normal, CVector3 *pos, void *surface);


f32 Graphu64_GetSquaredDistance(CVector3 *a, CVector3 *b);

s32 Graphu64_NextRandom(void);

void Particle_UpdateTypedMotion(Shared_Particle *particle, f32 frameStep);

void Particle_DispatchOwnerContactLinks(Shared_Particle *particle);

void Particle_HandleTypedContact(Shared_Particle *particle);

void Particle_AnswerLevelHit(Shared_Particle *particle);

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


/* The flag words of particles, actors and effect records are signed where they are stored; these read and write them
 * as bit sets. */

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
#include "COMMON/FIXED_STEP.H"
#include "ENGINE/PARTICLE.H"


extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
extern void Particle_Release(void *, void *);
/* Picks an animation slot from a global mode, then plays the slot's effect, spawns its object at the owner or a fixed position, plays its sound, and flags the owner. Adapted from Particle_HandleMaterialContact, with the slot chosen by a switch on the material of the contact (the extra case below 7 that shares the default body is needed for the decision tree; its value is not recoverable), the constant triple, one argument, the dropped Graphu64_ScaleVector call, and the final test changed. */


extern void Particle_SpawnChildEffect(void *, s32, s32, s32);

/* Whether a particle is a projectile that hits actors, as InstCol_ProcessEntityContacts asks. */
static bool hits_actors(const Shared_Particle *particle) {
    const CCollisionInfo2_t *settings = (const CCollisionInfo2_t *)&particle->collisionFlags;
    return BITS_HAS(particle->flags, 0x100U) && settings->InstanceBehavior != 0 && BITS_HAS(settings->dwFlags, 0x10000U);
}

/* A projectile ends in the body of a dead fighter with the effect, the sound and the blast it has for flesh. It costs
 * nobody health but those its blast reaches. A boomerang flies on. */
static bool ends_in_fallen(Shared_Particle *particle) {
    enum { FLESH = 4, BOOMERANG = 1044, BOOMERANG_CHARGED = 1069, HURTS = 4, REACHES_ALL = 2 };
    CVector3 place;
    const bool boomerang = particle->inst.type == BOOMERANG || particle->inst.type == BOOMERANG_CHARGED;
    if (!hits_actors(particle) || !Fighter_FallenStops(particle, particle->prevPos, particle->inst.pos, &place)) {
        return false;
    }
    const EffectEntry *desc = particle->desc;
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef);
    const s32 effect = events->effects[FLESH], model = events->particles[FLESH], sound = events->sounds[FLESH];
    /* A hit on one counts here. One that reaches all around counts as it is delivered to every body. */
    float health = 0.0f;
    if (effect != 0xFFFF && (g_effectCallbackFlags[effect].flags & (HURTS | REACHES_ALL)) == HURTS) {
        Shared_DamageParameters params;
        const ContactEffectStyle style = VALUE_BITS(ContactEffectStyle, events->parameters[FLESH]);
        __builtin_memcpy(&params, &style, sizeof params);
        health = (float)params.damage / 256.0f; /* the game counts health in 256ths of a point */
    }
    Fighter_WoundFallen(particle, place, health);
    if (boomerang) {
        return false;
    }
    particle->inst.pos = place;
    if (effect != 0xFFFF && BITS_HAS(g_effectCallbackFlags[effect].flags, 2U)) {
        Events_DeliverContactEffect(particle, particle, effect, -1, place, VALUE_BITS(ContactEffectStyle, events->parameters[FLESH]));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, -8, 1);
    }
    if (sound != 0xFFFF) {
        G_SoundAt((uint32_t)(s16)sound, place, (intptr_t)particle);
    }
    Particle_Release(&g_world.batchSlotPool, particle);
    Particle_StopSound(particle);
    return true;
}

static constexpr u32 BLOOD_COLOURED = 0x2000000U; /* a descriptor flag: it takes the blood colour */
extern char g_actorParticleScene;

static constexpr u32 MACHINE_BLOOD = 2U; /* a flag of a particle: its blood is that of a machine */

/* The mark of a hit: blood in the chosen blood colour, the oil of a machine and neither with blood off, a scorch for a blast
 * and a hole for the rest. */
static void lay_mark(const Shared_Particle *particle, const EffectEntry *desc) {
    static const float soot[4] = {0.05f, 0.04f, 0.035f, 0.75f}, hole[4] = {0.04f, 0.04f, 0.04f, 0.80f};
    R_DecalKind kind = R_ShotIsBlast(particle->inst.type) ? R_DECAL_SCORCH : R_DECAL_BULLET;
    const float *color = kind == R_DECAL_SCORCH ? soot : hole;
    if (BITS_HAS(desc->flags, BLOOD_COLOURED)) {
        if (g_gameSettings.bloodMode == BLOOD_NONE) {
            return;
        }
        const bool oil = BITS_HAS(particle->flags, MACHINE_BLOOD) || G_OptionToggle("g_censoredModels");
        kind = Fx_BloodKind(oil);
        color = Fx_BloodInk(oil);
    }
    (void)Fx_SpawnImpactMark((RibbonWorld *)(void *)&g_actorParticleScene, g_currentActorInstance.origin,
                             g_currentActorInstance.normal, kind, color);
    if (kind == R_DECAL_BULLET) {
        const R_SmokeProfile *dust = R_Smoke_ImpactProfileFor((unsigned)particle->inst.type);
        if (dust != NULL) {
            Fx_SpawnWeaponSmoke((RibbonWorld *)(void *)&g_actorParticleScene, g_currentActorInstance.origin, dust);
        }
    }
}

/* Takes a particle out of the world and stops its sound. */
static void end_particle(Shared_Particle *particle) {
    Particle_Release(&g_world.batchSlotPool, particle);
    Particle_StopSound(particle);
}

/* Whether an actor that owns a particle is a fighter. */
static bool is_fighter(const LevelActor *actor) {
    return actor != NULL && actor->kind == 1 && BITS_HAS(actor->flags, 0x300000U);
}

/* The frame step of a particle. One of a slowed fighter slows with it. */
static f32 owner_frame_step(const Shared_Particle *particle, f32 frameStep) {
    const LevelActor *owner = particle->owner;
    if (is_fighter(owner) && owner->behavior.animation != NULL) {
        return Player_WeaponFrameStep(owner->behavior.animation, frameStep);
    }
    return frameStep;
}

/* Starts the life of a particle over, so one that sticks somewhere does not age. */
static void restart_life(Shared_Particle *particle) {
    particle->time = 0.0f;
    particle->life = (__typeof__(particle->life))((f32)particle->lifetime * 32.0f);
}

/* The quiver settles by the cartridge frame. */
static void settle_quiver(Shared_Particle *particle) {
    const f32 quiver = (f32)particle->quiver - (Game_AuthoredFrameDue() ? 3.0f : 0.0f);
    particle->quiver = (__typeof__(particle->quiver))((quiver < 0.0f) ? 0 : (s32)quiver);
}

/* What becomes of a particle that sticks in a target. */
typedef enum StuckOutcome {
    STUCK_STAYS,
    STUCK_FALLS, /* it drops out of the target */
    STUCK_ENDS   /* it drops out and lives no longer */
} StuckOutcome;

static StuckOutcome ends_when(bool condition) {
    return condition ? STUCK_ENDS : STUCK_STAYS;
}

/* Whether a live target is in the state in which it carries the particle. */
static bool is_held_in(const LevelActor *target, s32 state) {
    return target->behavior.state == state && BITS_HAS(target->flags, 0x100U);
}

/* A bolt or a nail falls out of a target that is gone or dead. */
static StuckOutcome bolt_outcome(const Shared_Particle *particle, const LevelActor *target) {
    bool falls;
    if (BITS_HAS(particle->flags, 0x4000000U) || !BITS_HAS(target->flags, 0x100U)) {
        falls = true;
    } else if (BITS_HAS(target->flags, 0x300000U)) {
        falls = (f32)target->behavior.health <= 0.0f;
    } else {
        falls = BITS_HAS(target->behavior.flags, 0x20U);
    }
    return falls ? STUCK_FALLS : STUCK_STAYS;
}

/* Applies the rule of a particle's type to the target it sticks in. A type with no rule leaves the target. */
static StuckOutcome stuck_outcome(Shared_Particle *particle, const LevelActor *target) {
    switch (particle->inst.type) {
        case 298:
        case 306:
            return ends_when(target->behavior.health == 0);
        case 2:
        case 15:
        case 86:
        case 273:
        case 294:
        case 1013:
            return bolt_outcome(particle, target);
        case 11:
            return ends_when(!is_held_in(target, 33));
        case 4:
            return ends_when(!is_held_in(target, 32));
        case 45:
        case 79:
            return ends_when(!BITS_HAS(target->flags, 0x100U));
        case 1054:
            return STUCK_STAYS;
        default:
            BITS_CLEAR(particle->flags, 0x10000U);
            return STUCK_STAYS;
    }
}

/* Lets a particle drop out of the target it stuck in, back along its way when its hit asked for that. */
static void fall_from_target(Shared_Particle *particle) {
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
}

/* Steps a particle that sticks in a target. */
static void step_in_target(Shared_Particle *particle) {
    switch (particle->inst.type) {
        case 11:
        case 45:
        case 79:
        case 1054:
            break;
        default:
            restart_life(particle);
            break;
    }
    const StuckOutcome outcome = stuck_outcome(particle, particle->target);
    if (outcome == STUCK_STAYS) {
        return;
    }
    fall_from_target(particle);
    if (outcome == STUCK_ENDS) {
        particle->life = 1;
    }
}

/* Marks a particle that the last move left in water. */
static void copy_water_flag(Shared_Particle *particle) {
    if (BITS_HAS(particle->inst.instanceFlags, 0x1000U)) {
        BITS_SET(particle->flags, 4U);
    } else {
        BITS_CLEAR(particle->flags, 4U);
    }
}

/* Steps a particle that fell out of a target until it lies on the floor. */
static void step_falling(Shared_Particle *particle, f32 frameStep) {
    if (Unicol_MoveActorWithCollision(particle, particle->inst.pos, &particle->collisionFlags, frameStep) && g_currentActorInstance.spaceHit != 0) {
        particle->space = PARTICLE_ALIGN_FLOOR;
    }
    copy_water_flag(particle);
}

/* Grows a particle for one step, and tells whether it still has a size. */
static bool grow_particle(Shared_Particle *particle, f32 frameStep) {
    f32 growStep;
    f32 goalSize;
    if (BITS_HAS(particle->desc->flags, 0x1000U)) {
        growStep = frameStep * 10.24f;
        particle->size.x += growStep * particle->growth.x;
        particle->size.y += growStep * particle->growth.y;
        particle->size.z += frameStep * particle->growth.z;
        particle->size.x = (particle->size.x > 4096.0f) ? 4096.0f : particle->size.x;
        particle->size.y = (particle->size.y > 4096.0f) ? 4096.0f : particle->size.y;
        particle->size.z = (particle->size.z > 400.0f) ? 400.0f : particle->size.z;
        return true;
    }
    goalSize = RW_MIN(particle->size.x * particle->growth.x, 4096.0f);
    particle->size.x += (goalSize - particle->size.x) * frameStep;
    goalSize = RW_MIN(particle->size.y * particle->growth.y, 4096.0f);
    particle->size.y += (goalSize - particle->size.y) * frameStep;
    goalSize = RW_MIN(particle->size.z * particle->growth.z, 400.0f);
    particle->size.z += (goalSize - particle->size.z) * frameStep;
    return !(particle->size.x < 0.0f || particle->size.y < 0.0f || particle->size.z < 0.0f);
}

/* Lets the first player in reach set a particle off, which ends it. Its blast reaches the others. A second contact would
 * deal the blast again and end the effect that took the free slot. Tells whether the particle is still there. */
static bool touch_players(Shared_Particle *particle) {
    f32 influenceRange = particle->desc->playerContactRadius;
    if (influenceRange <= 0.0f) {
        return true;
    }
    influenceRange *= 10.24f;
    influenceRange *= influenceRange;
    for (SharedPlayer *player = (SharedPlayer *)g_transientPlayerList; player != NULL; player = (SharedPlayer *)player->next) {
        if (Particle_GetPlayerTargetDistanceSquared(particle, player) < influenceRange) {
            Particle_HandlePlayerContact(particle, player);
            return false;
        }
    }
    return true;
}

/* Whether a particle that nothing pulls down stands still. */
static bool is_at_rest(const Shared_Particle *particle) {
    const bool lies = particle->inst.pos.y == 0.0f && particle->restGate < 0.0f;
    const bool unpulled = particle->restGate == 0.0f || lies;
    return unpulled && particle->inst.velocity.x * particle->inst.velocity.x +
                               particle->inst.velocity.y * particle->inst.velocity.y +
                               particle->inst.velocity.z * particle->inst.velocity.z <
                           0.001f;
}

/* Turns a particle away from what it struck. */
static void turn_from_hit(Shared_Particle *particle) {
    CVector3 *struck = NULL;
    if (g_currentActorInstance.actor != NULL) {
        struck = &g_currentActorInstance.origin;
    } else if (g_currentActorInstance.pointHit != 0) {
        struck = &g_currentActorInstance.pointHitPosition;
    } else if (g_currentActorInstance.materialHit != 0) {
        struck = &g_currentActorInstance.materialHitPosition;
    } else if (g_currentActorInstance.spaceHit != 0) {
        struck = &g_currentActorInstance.spaceHitPosition;
        if (particle->space == PARTICLE_ALIGN_WORLD) {
            particle->space = PARTICLE_ALIGN_FLOOR;
        }
    } else if (g_currentActorInstance.typedHit != 0) {
        struck = &g_currentActorInstance.typedHitPosition;
    }
    if (struck != NULL) {
        Graphu64_SubtractVectors(&particle->direction, &particle->inst.pos, struck);
    }
    Graphu64_NormalizeVec3(&particle->direction.x);
}

/* A descriptor flag asks for a particle that ends at its first hit. */
static void end_at_first_hit(Shared_Particle *particle) {
    if (BITS_HAS(particle->desc->flags, 0x800U)) {
        particle->mode1 = 1;
    }
}

/* Answers the actor a live particle struck. */
static void answer_actor(Shared_Particle *particle) {
    const LevelActor *struck = g_currentActorInstance.actor;
    if (struck == NULL) {
        return;
    }
    if (BITS_HAS(particle->collisionFlags, 0x4000U) && struck->kind == 0) {
        Particle_ApplyImpactResponse(particle);
    } else {
        Particle_HitTarget(particle);
    }
    end_at_first_hit(particle);
}

/* Runs the answers to all the last move struck. An answer can end the particle, which clears flag 0x100. */
static void answer_contacts(Shared_Particle *particle) {
    Particle_DispatchOwnerContactLinks(particle);
    if (g_currentActorInstance.typedHit != 0) {
        Particle_HandleTypedContact(particle);
    }
    if (BITS_HAS(particle->flags, 0x100U)) {
        answer_actor(particle);
    }
    if (BITS_HAS(particle->flags, 0x100U)) {
        Particle_AnswerLevelHit(particle);
    }
}

/* Moves a free particle and answers what it strikes. Tells whether it is still there: a fallen fighter can stop it. */
static bool step_free(Shared_Particle *particle, f32 frameStep) {
    const s32 struck = Unicol_MoveActorWithCollision(particle, particle->inst.pos, &particle->collisionFlags, frameStep);
    if (ends_in_fallen(particle)) {
        return false;
    }
    copy_water_flag(particle);
    if (particle->inst.type == 104 && g_currentActorInstance.actor != NULL) {
        particle->target = g_currentActorInstance.actor;
    }
    if (struck) {
        turn_from_hit(particle);
    }
    answer_contacts(particle);
    return true;
}

/* A weapon effect leaves its smoke, muzzle wisp, impact dust or vapor in the first step of its life. */
static void leave_smoke(const Shared_Particle *particle, f32 frameStep) {
    const R_SmokeProfile *profile = particle->time < frameStep ? R_Smoke_ProfileFor((unsigned)particle->inst.type) : NULL;

    if (profile != NULL) {
        Fx_SpawnWeaponSmoke((RibbonWorld *)(void *)&g_actorParticleScene, particle->inst.pos, profile);
    }
}

/* Per-frame step of one live particle: resolves target hit and death, grows and spins it,
 * applies influence to nearby players, then runs the move and collision passes. */
void Particle_Update(Shared_Particle *particle, f32 frameStep) {
    f32 advance;
    f32 speed;
    if (particle->time < 0.0f) {
        return;
    }
    leave_smoke(particle, frameStep);
    frameStep = owner_frame_step(particle, frameStep);
    if (BITS_HAS(particle->flags, 0x20000U)) {
        restart_life(particle);
        settle_quiver(particle);
    }
    if (BITS_HAS(particle->flags, 0x10000U)) {
        step_in_target(particle);
    }
    if (BITS_HAS(particle->flags, 0x40000U)) {
        step_falling(particle, frameStep);
    }
    particle->prevPos = particle->inst.pos;
    /* frames advanced this step at the particle frame rate, scaled by the game speed (15 = normal) */
    advance = frameStep * (f32)particle->lifetime;
    speed = g_particleSimulationTimeScale * 0.06666667f;
    particle->frameMoved = advance * speed;
    particle->frameBuild = g_gameFrameCounter;
    particle->frame += particle->frameMoved;
    if (!grow_particle(particle, frameStep)) {
        Particle_DispatchParticleContactEvents(particle);
        end_particle(particle);
        return;
    }
    particle->rot.x += particle->rotSpeed.x * frameStep;
    particle->rot.y += particle->rotSpeed.y * frameStep;
    particle->rot.z += particle->rotSpeed.z * frameStep;
    g_collisionCurrentActor->direction = particle->inst.velocity;
    Particle_DispatchSpatialContactEvents(particle);
    if (!touch_players(particle)) {
        return;
    }
    Particle_UpdateTypedMotion(particle, frameStep);
    if (is_at_rest(particle)) {
        return;
    }
    if (!BITS_HAS(particle->flags, 0x72000U) && !step_free(particle, frameStep)) {
        return;
    }
    if (((u32)particle->flags & 0x8100U) == 0x100U) {
        Particle_SpawnInterpolatedTrail(particle);
    }
}

/* Spawns the effect group of a contact at its place, flying the way the hit points when the descriptor asks for that and
 * the way the particle flew when it does not. */
static void spawn_contact_group(Shared_Particle *particle, s32 kind, const CVector3 *place, const s32 *space) {
    CVector3 direction;
    CQuatern rotation;

    if (BITS_HAS(particle->desc->flags, 0x10U)) {
        direction = g_currentActorInstance.direction;
    } else {
        direction = particle->inst.velocity;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&direction);
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, particle, particle->owner, particle->ownerId,
                              particle->target, kind, direction, rotation, *place, 0, *space,
                              (s32)(((u32)particle->flags & 0x200006U) | 1U));
}

/* Runs the effect, the particles and the sound a particle has for a surface, at the place of the contact and in the frame
 * space names. The effect runs first and may move the contact, so both are read where they are used. */
static void run_surface_events(Shared_Particle *particle, s32 slot, const CVector3 *place, const s32 *space) {
    const EffectEntry *desc = particle->desc;
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef);
    const s32 kind = events->particles[slot];
    const s32 effectId = events->effects[slot];
    const struct IntPair parameters = events->parameters[slot];
    const s32 sound = events->sounds[slot];

    if (effectId != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effectId, -1, *place, VALUE_BITS(ContactEffectStyle, parameters));
    }
    if (kind != 0xFFFF) {
        spawn_contact_group(particle, kind, place, space);
    }
    if (sound != 0xFFFF) {
        G_SoundAt((uint32_t)(s16)sound, *place, -1);
    }
}

void Particle_HandleTypedContact(Shared_Particle *particle) {
    static const s32 space = PARTICLE_ALIGN_FLAT;
    s32 surfaceKind;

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
    run_surface_events(particle, surfaceKind, &g_currentActorInstance.typedHitPosition, &space);
    BITS_SET(particle->flags, 0x200U);
    if (BITS_HAS(particle->desc->flags, 0x20000U)) {
        end_particle(particle);
    }
}

/* The contact kinds of a level hit, which is one that struck no actor. */
enum { LEVEL_FLOOR = 1, LEVEL_CEILING = 2, LEVEL_WALL = 3, LEVEL_CLIMB = 4 };

/* A pack arena names no surface kind for its triangles, so every hit of the level takes one event slot. */
enum { LEVEL_EVENT_SLOT = 3 };

/* Runs the events of a wall, and ends a particle that ends there or at its first hit. */
static void contact_wall(Shared_Particle *particle) {
    static const s32 space = PARTICLE_ALIGN_WORLD;

    if (!BITS_HAS(particle->desc->flags, 0x10000000U)) {
        if (!BITS_HAS(particle->flags, 0x400U) || !BITS_HAS(particle->desc->flags, 0x800U)) {
            run_surface_events(particle, LEVEL_EVENT_SLOT, &g_currentActorInstance.point, &space);
        }
        Graphu64_ScaleVector(&particle->rotSpeed, &particle->rotSpeed, particle->rotationScale);
        BITS_SET(particle->flags, 0x400U);
        if (particle->mode1 == 1) {
            end_particle(particle);
            return;
        }
    }
    end_at_first_hit(particle);
}

/* Runs the events of a floor or a ceiling, slows the spin and ends a particle that ends there. */
static void contact_level_surface(Shared_Particle *particle, s32 space) {
    if (BITS_HAS(particle->desc->flags, 0x20000000U)) {
        return;
    }
    run_surface_events(particle, LEVEL_EVENT_SLOT, &g_currentActorInstance.point, &space);
    Graphu64_ScaleVector(&particle->rotSpeed, &particle->rotSpeed, particle->rotationScale);
    BITS_SET(particle->flags, 0x200U);
    if (particle->mode2 == 1) {
        end_particle(particle);
    }
}

/* Answers the wall, floor or ceiling of the level that a live particle struck. */
void Particle_AnswerLevelHit(Shared_Particle *particle) {
    if (g_currentActorInstance.actor != NULL) {
        return;
    }
    switch (g_currentActorInstance.kind) {
    case LEVEL_FLOOR:
        contact_level_surface(particle, PARTICLE_ALIGN_FLOOR);
        break;
    case LEVEL_CEILING:
        contact_level_surface(particle, PARTICLE_ALIGN_CEILING);
        break;
    case LEVEL_WALL:
    case LEVEL_CLIMB:
        contact_wall(particle);
        break;
    default:
        break;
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
    Graphu64_NormalizeVec3(&direction.x);
    Graphu64_TransformDirection(inverse, &direction, &particle->inst.velocity);
    BITS_SET(particle->flags, 0x10000U);
    ((particle->target) = (attached));
#line 687
    particle->collisionNode=(__typeof__(particle->collisionNode))g_currentActorInstance.matrixIndex;
    if (particle->inst.type==86 && action==2) BITS_SET(particle->flags, 0x4000000U);
}
/* Takes the ribbons and the light from a particle that stops at its hit. */
static void drop_attachments(Shared_Particle *particle) {
    if (particle->activeSwooshes) {
        Particle_UpdateMatrix(particle);
        Fx_DetachParticleSwooshes(&g_actorParticleScene, particle);
    }
    if (particle->handle) {
        Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, particle->handle);
        particle->handle = 0;
    }
}

/* Runs the effect of a hit at the place of the contact. The effect table names the particle or the struck actor as the
 * source. */
static void deliver_hit_effect(void *particle, void *struck, s32 effect, struct IntPair parameters) {
    void *source = struck;
    if (BITS_HAS(g_effectCallbackFlags[effect].flags, 2U)) {
        source = particle;
    }
    Events_DeliverContactEffect(source, particle, effect, -1, g_currentActorInstance.origin, VALUE_BITS(ContactEffectStyle, parameters));
}

/* Reads the matrix of the struck bone. */
static void read_struck_bone(const LevelActor *struck, f32 *boneMatrix) {
    Graphu64_ConvertMatrixToFloat(boneMatrix, &((PackedMatrixWords *)(struck->alternateAnimationMatrices))[g_currentActorInstance.matrixIndex]);
}

/* Whether a shot of type 298 or 306 is the first to stay in an actor of kind 11, which it then counts as a use. */
static bool takes_first_use(s32 type, LevelActor *struck) {
    const bool counted = type == 298 || type == 306;
    if (!counted || *((s32 *)(struck->definition)) != 11) {
        return false;
    }
    const bool first = ((SharedPlayer *)(struck))->extraUses < 1;
    if (first) {
        ((SharedPlayer *)(struck))->extraUses++;
    }
    return first;
}

/* Whether a shot of a type stays in the body it hits. */
static bool stays_in_body(s32 type) {
    switch (type) {
        case 2:
        case 15:
        case 86:
        case 294:
            return true;
        case 11:
            return ((u32)g_currentActorInstance.bounds.attachmentMode & 3U) == 1U;
        default:
            return false;
    }
}

/* Twists the struck bone and leaves the shot in it, as the flags of the actor allow. Tells whether it read the matrix of
 * the bone. */
static bool strike_bone(Shared_Particle *particle, LevelActor *struck, f32 *boneMatrix, s32 action) {
    if (!BITS_HAS(struck->flags, 0x3000000U)) {
        return false;
    }
    read_struck_bone(struck, boneMatrix);
    if (BITS_HAS(struck->flags, 0x1000000U)) {
        Gobjinst_ApplyImpactBoneTwist(struck, &struck->behavior.flags, boneMatrix, g_currentActorInstance.origin, g_currentActorInstance.direction, g_currentActorInstance.matrixIndex);
    }
    if (BITS_HAS(struck->flags, 0x2000000U)) {
        const bool first = takes_first_use(particle->inst.type, struck);
        if (first || stays_in_body(particle->inst.type)) {
            attachParticle(particle, boneMatrix, action);
            drop_attachments(particle);
        }
    }
    return true;
}

/* The kind of the bone a shot struck. One of type 13 always strikes flesh. */
static s32 struck_bone_kind(const Shared_Particle *particle) {
    if (particle->inst.type == 13) {
        return 4;
    }
    return g_currentActorInstance.bounds.effectKind + 0; /* promoted with its sign */
}

/* The event slot of a hit. A hit of slot 5 is one on flesh in water, and flesh in water has a slot of its own. */
static s32 hit_slot(Shared_Particle *particle, s32 action) {
    if (action == 5) {
        action = 4;
        BITS_SET(particle->flags, 2U);
    }
    if (Particle_HasSurfaceFlag(particle) && action < 6 && action >= 4) {
        action = 6;
    }
    return Particle_EventSlot(action);
}

/* Tells a struck fighter or creature of the hit. Its answer can turn off what the child effect of the shot starts. */
static bool report_hit(LevelActor *struck, LiveParticle *actor) {
    if (struck->behavior.updateStatus != 0) {
        struck->behavior.updateStatus(struck, &struck->behavior, actor);
    }
    return !BITS_HAS(struck->behavior.flags, 2U);
}

/* Runs the effect a shot has for what it struck. The damage of a charged arrow goes by its charge. */
static void deliver_struck_effect(LiveParticle *actor, LevelActor *struck, s32 effect, struct IntPair parameters) {
    if (effect == 0xffff) {
        return;
    }
    if (BITS_HAS(g_effectCallbackFlags[effect].flags, 4U) && actor->particle.inst.type == 86) {
        parameters = scaleDamageValue(parameters, actor->scale);
    }
    deliver_hit_effect(actor, struck, effect, parameters);
}

/* Whether a hit that missed the flesh still shows the effect of flesh. A match keeps it from actors of kind 11 and from
 * a shot whose rule for actors is its rule for walls. */
static bool shows_flesh_effect(const Shared_Particle *particle, const LevelActor *struck, s32 mode) {
    if (!g_gameSettings.local) {
        return true;
    }
    return *((s32 *)(struck->definition)) != 11 && mode != particle->mode1;
}

/* Runs the effect a shot has for flesh, when that effect does damage. */
static void deliver_flesh_effect(LiveParticle *actor, LevelActor *struck, const EffectEntry *definition) {
    enum { FLESH = 4 };
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, definition->impactRef);
    const s32 effect = events->effects[FLESH];
    if (effect != 0xffff && BITS_HAS(g_effectCallbackFlags[effect].flags, 4U)) {
        deliver_hit_effect(actor, struck, effect, events->parameters[FLESH]);
    }
}

/* The burning effect a flare spawned last, when the hit left a bone to carry it, and NULL when there is none. */
static Shared_Particle *flare_for_bone(const Shared_Particle *particle, const LevelActor *owner, s32 action) {
    Shared_Particle *spawned = g_world.batchSlotPool.last;
    /* A hit that struck no bone has no bone matrix to stick the effect to, and may have no owner. */
    if (g_currentActorInstance.matrixIndex == -1 || owner == NULL || owner->alternateAnimationMatrices == NULL) {
        return NULL;
    }
    const bool lights = particle->inst.type == 1007 && action != 9;
    if (!lights || spawned == NULL || spawned->inst.type != 1054) {
        return NULL;
    }
    return spawned;
}

/* Hangs a burning effect on the struck bone of a fighter or of an actor of kind 2. */
static void hang_flare(Shared_Particle *flare, const LevelActor *owner, f32 *boneMatrix, bool hasMatrix, s32 action) {
    flare->rot = g_collisionCurrentActor->point;
    if (!hasMatrix) {
        read_struck_bone(owner, boneMatrix);
    }
    PitchMatrixLocal(boneMatrix, 3.141593f);
    const LevelActor *hit = g_collisionCurrentActor->actor;
    if (hit->kind != 1) {
        return;
    }
    const bool upright = *((s32 *)(hit->definition)) == 2;
    if (upright) {
        read_struck_bone(owner, boneMatrix);
    }
    if (upright || BITS_HAS(hit->flags, 0x300000U)) {
        attachParticle(flare, boneMatrix, action);
    }
}

/* BLOOD at HIGH: a shot that bleeds a fighter throws its blood onto the level around it. */
static void spatter(const Shared_Particle *particle, const LevelActor *struck, bool bled) {
    if (!bled || g_gameSettings.bloodMode == BLOOD_NONE || G_OptionInt("g_blood") != BLOOD_LEVEL_HIGH) {
        return;
    }
    if (struck->kind != 1 || !BITS_HAS(struck->flags, 0x300000U)) {
        return;
    }
    const bool oil = BITS_HAS(particle->flags, MACHINE_BLOOD) || Fighter_BleedsOil(struck->behavior.animation);
    Fx_SpatterBlood((RibbonWorld *)(void *)&g_actorParticleScene, g_currentActorInstance.origin, g_currentActorInstance.direction, oil);
}

void Particle_HitTarget(void *particle) {
    enum { FLESH = 4 };
    LiveParticle *actor = particle;
    struct IntPair primary;
    f32 boneMatrix[16];
    s32 mode, action;
    s32 model, effect, sound;
    bool enabled = true;
    bool hasMatrix = false;
    LevelActor *owner = NULL;
    LevelActor *source = g_currentActorInstance.actor;
    Shared_Particle *flare;
    const struct Shared_ParticleEvents *actions;
    const EffectEntry *definition = actor->particle.desc;
    if (InstHdr_UsesDefaultDefinitionHandling(source)) {
        mode = actor->particle.mode1 + 0; /* promoted with its sign */
    } else {
        mode = actor->particle.mode0 + 0;
    }
    const bool struckBone = g_currentActorInstance.matrixIndex != -1;
    action = Barrel_GetImpactSlot(source);
    if (struckBone && action != 9) {
        action = struck_bone_kind(&actor->particle);
        owner = g_currentActorInstance.actor;
        hasMatrix = strike_bone(&actor->particle, owner, boneMatrix, action);
    }
    action = hit_slot(&actor->particle, action);
    actions = Effect_PackRef(g_world.batchSlotPool.resource, definition->impactRef);
    model = actions->particles[action];
    effect = actions->effects[action];
    primary = actions->parameters[action];
    sound = actions->sounds[action];
    if (source->kind == 1) {
        owner = source;
        enabled = report_hit(source, actor);
    }
    deliver_struck_effect(actor, source, effect, primary);
    if (action != FLESH && shows_flesh_effect(&actor->particle, source, mode)) {
        deliver_flesh_effect(actor, source, definition);
    }
    if (model != 0xffff) {
        Particle_SpawnChildEffect(actor, model, -8, enabled);
        spatter(&actor->particle, source, enabled && action == FLESH);
    }
    if (sound != 0xffff) {
        G_SoundAt((uint32_t)(s16)sound, g_currentActorInstance.origin, (intptr_t)actor);
    }
    if (BITS_HAS(actor->particle.flags, 0x30000U)) {
        return;
    }
    flare = flare_for_bone(&actor->particle, owner, action);
    if (flare != NULL) {
        hang_flare(flare, owner, boneMatrix, hasMatrix, action);
    }
    const bool spent = effect != 0xffff && BITS_HAS(g_effectCallbackFlags[effect].flags, 1U);
    if (mode == 1 || spent) {
        end_particle(&actor->particle);
    }
}

extern void Player_SetPlayerResetPosition(void *, CVector3 *);
extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

/* Runs the events a particle in water has under the controlled-impact mode, at the particle. */
static void run_controlled_events(Shared_Particle *particle) {
    enum { CONTROLLED = 12 };
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, particle->desc->impactRef);
    const s32 model = events->particles[CONTROLLED];
    const s32 effect = events->effects[CONTROLLED];
    const struct IntPair parameters = events->parameters[CONTROLLED];
    const s32 sound = events->sounds[CONTROLLED];
    if (effect != 0xFFFF) {
        Events_DeliverContactEffect(particle, particle, effect, -1, particle->inst.pos, VALUE_BITS(ContactEffectStyle, parameters));
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, particle->space, 1);
    }
    if (sound != 0xFFFF) {
        G_SoundAt((uint32_t)sound, particle->inst.pos, -1);
    }
}

/* Runs the events of a hit slot at the impact point. */
static void run_impact_events(Shared_Particle *particle, const EffectEntry *desc, LevelActor *target, s32 hit) {
    const struct Shared_ParticleEvents *events = Effect_PackRef(g_world.batchSlotPool.resource, desc->impactRef);
    const s32 model = events->particles[hit];
    const s32 effect = events->effects[hit];
    const struct IntPair parameters = events->parameters[hit];
    const s32 sound = events->sounds[hit];
    if (effect != 0xFFFF) {
        deliver_hit_effect(particle, target, effect, parameters);
    }
    if (model != 0xFFFF) {
        Particle_SpawnChildEffect(particle, model, -8, 1);
    }
    if (sound != 0xFFFF) {
        G_SoundAt((uint32_t)sound, g_currentActorInstance.origin, (intptr_t)particle);
    }
}

/* Leaves a particle stuck at the impact point. */
static void stop_at_impact(Shared_Particle *particle) {
    BITS_SET(particle->flags, 0x20000U);
    particle->inst.pos = g_currentActorInstance.origin;
    particle->inst.velocity = g_currentActorInstance.direction;
}

/* Hands a particle that carries its fighter over to the fighter, or ends it when no fighter can take it. */
static void carry_owner_to_impact(Shared_Particle *particle) {
    const LevelActor *owner = particle->owner;
    if (BITS_HAS(g_currentActorInstance.contactValue, 0x1000000U) && is_fighter(owner)) {
        stop_at_impact(particle);
        Player_SetPlayerResetPosition(owner->behavior.animation, &particle->inst.pos);
    } else {
        particle->life = 1;
    }
}

/* Whether a shot of a type stays in the wall it hits. */
static bool stays_in_wall(s32 type) {
    switch (type) {
        case 15:
        case 86:
        case 205:
        case 294:
            return true;
        default:
            return false;
    }
}

/* Reacts to a particle striking the current attachment target. The target picks the impact slot (slot 5 becomes slot 4
 * and sets flag 2). Under the controlled-impact mode (g_gameSettings.local) descriptor slot 12 fires its event, particle
 * and sound at a particle in water. Otherwise slots 0, 2 and 3 leave a mark when the descriptor has flag 0x800000; a particle
 * whose response byte is 8 is handed to a kind 1 owner (flag 0x20000) or expires; types 0x56, 0x126, 0xCD and 0xF move
 * to the impact point and release their swooshes and light; then the particle is pushed off the surface along the hit
 * normal and the slot's event, particle and sound fire at the impact point (event table flag 2 makes the particle, not
 * the target, the event source). The particle is removed when its response byte is 1 and flags 0x30000 are clear. */
void Particle_ApplyImpactResponse(Shared_Particle *particle) {
    LevelActor *target = g_currentActorInstance.actor;
    const EffectEntry *desc = particle->desc;
    CVector3 normal;
    s32 hit = Barrel_GetImpactSlot(target);
    if (hit == 5) {
        hit = 4;
        BITS_SET(particle->flags, 2U);
    }
    if (g_gameSettings.local && Particle_HasSurfaceFlag(particle)) {
        run_controlled_events(particle);
        end_particle(particle);
        return;
    }
    const bool marks = hit == 0 || hit == 2 || hit == 3;
    if (marks && BITS_HAS(desc->flags, 0x800000U)) {
        lay_mark(particle, desc);
    }
    if (particle->mode1 == 8 || particle->mode2 == 8) {
        carry_owner_to_impact(particle);
    }
    if (stays_in_wall(particle->inst.type)) {
        stop_at_impact(particle);
        drop_attachments(particle);
    }
    normal = g_currentActorInstance.normal;
    Graphu64_NormalizeVec3(&normal.x);
    Graphu64_ScaleVector(&normal, &normal, 1.024f);
    Graphu64_AddVec3(&particle->inst.pos, &particle->inst.pos, &normal);
    run_impact_events(particle, desc, target, hit);
    if (!BITS_HAS(particle->flags, 0x30000U) && particle->mode1 == 1) {
        end_particle(particle);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
