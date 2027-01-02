#include "ENGINE/BITS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "qcommon/com_opaque.h"
#include "SCENE/SCENE_STEP.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"
#include "ENGINE/PARTICLE.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"
#include "COMMON/WORLD.H"
#include "ENGINE/PARTICLE/PARTICLE_UPDATESYSTEM.H"
#include "PORT/DEPARTURE_FLASH.H"
#include "ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
extern struct RibbonWorld g_actorParticleScene;

/* Sets an actor's field 0x14C to 1 when something is near it: a world object from g_world_AchieveUpdateresultsscreen whose field 0x174 is positive within 256 units, a player from the g_transientPlayerList list other than the actor's owner whose field 0x5E4 is positive within 256 units, or another actor of type 0xC or 0x22 from the given list within 512 units (all compared as squared distances). */

extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);

void Particle_MarkCrowdedActor(s32 unused, Shared_Particle *actor, Shared_Particle **others, s32 count) {
    CVector3 delta;
    Shared_World *world;
    SharedPlayer *player;
    s32 i;
    s32 objectCount;
    (void)unused;

    world = &g_world;
    objectCount = world->kind1Count;
    for (i = 0; i < objectCount; i++) {
        if (((struct LevelActor *)(world->kind1[i]))->behavior.health > 0) {
            Graphu64_SubtractVectors(&delta, &((struct LevelActor *)(world->kind1[i]))->position0, &actor->inst.pos);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 65536.0f) {
                actor->life = 1;
                return;
            }
        }
    }
    for (player = ((SharedPlayer *)(g_transientPlayerList)); player != 0; player = ((SharedPlayer *)(((SharedPlayer *)player)->next))) {
        if (((SharedPlayer *)(actor->owner))!= player && player->health > 0) {
            Graphu64_SubtractVectors(&delta, &player->actor.position0, &actor->inst.pos);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 65536.0f) {
                actor->life = 1;
                return;
            }
        }
    }
    for (i = 0; i < count; i++) {
        const bool crowds = others[i]->inst.type == 12 || others[i]->inst.type == 34;
        if (others[i] != actor && crowds) {
            Graphu64_SubtractVectors(&delta, &others[i]->inst.pos, &actor->inst.pos);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 262144.0f) {
                actor->life = 1;
                return;
            }
        }
    }
}

#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
typedef struct CDLight_t CDLight_t;
extern const f32 g_particleLightColorFadeScale,g_particleLightMovementDistanceSquared;
extern void Particle_FinishActorEffects(void *),Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *,void *);
extern void Particle_SpawnChildEffect(void *,s32,s32,s32);
extern void Graphu64_SubtractVectors(CVector3 *,CVector3 *,CVector3 *);
/* Frees a particle: runs its end hook (and its swoosh teardown when it has swooshes), hands its dynamic light back to
 * g_dynamicLightPool, drops one owner count, unlinks it from its active list onto the free list and, when flagged, from the
 * draw list. */
static __inline__ void Particle_Free(EffectSystem *world, Shared_Particle *p) {
    Particle_FinishActorEffects(p);
    if (p->activeSwooshes) {
        Particle_UpdateMatrix(p);
        Fx_DetachParticleSwooshes(&g_actorParticleScene, p);
    }
    if (p->handle != NULL) {
        Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, (struct CDLight_t *)(p->handle));
        p->handle = NULL;
    }
    if (p->ownerId != NULL) {
        --*(p->ownerId);
    }
    BITS_CLEAR(p->flags, 0x02000100U);
    List_RemoveIntrusive(((IntrusiveList *)(p->list)), p);
    p->list = NULL;
    List_PrependIntrusive(&world->free, p);
    if ((u32)p->flags & 0x01000000U) {
        List_RemoveIntrusive(&world->groups, p);
    }
}
/* Marks every particle on the three active lists and collects them. */
static s32 collect_particles(EffectSystem *world, Shared_Particle **stepped) {
    s32 count = 0;
    for (s32 idx = 0; idx < 3; idx++) {
        for (Shared_Particle *node = ((Shared_Particle *)((world->lists + idx)->head)); node != 0; node = ((struct Shared_Particle *)(node->next))) {
            node->flags = (s32)(((unsigned int)node->flags & 0xFFEFFFFFU) | 0x02000000U);
            stepped[count++] = node;
        }
    }
    return count;
}

/* Advances a live particle, with its sound and its light. */
static void move_particle(Shared_Particle *p, f32 frameStep) {
    Particle_Update(p, frameStep);
    G_SoundMove(p->sound, p->inst.pos);
    CDLight_t *light = ((CDLight_t *)(uintptr_t)(p->handle));
    if (light) {
        light->m_bEnabled = 1;
        light->x = (s16)p->inst.pos.x;
        light->y = (s16)p->inst.pos.y;
        light->z = (s16)p->inst.pos.z;
        light->m_ColorFade = p->alpha * g_particleLightColorFadeScale;
    }
    p->time += frameStep;
}

/* Fires the impact events of a particle whose life ended. */
static void fire_expiry_events(EffectSystem *world, Shared_Particle *p) {
    const EffectEntry *effect = ((const EffectEntry *)(p->desc));
    const s32 event = Particle_HasSurfaceFlag(p) ? 12 : 10;
    const struct Shared_ParticleEvents *events = ((struct Shared_ParticleEvents *)(Effect_PackRef(world->resource, effect->impactRef)));
    const u32 particleType = events->particles[event];
    const u32 eventType = events->effects[event];
    const struct IntPair value = events->parameters[event];
    const u32 soundType = events->sounds[event];
    if (eventType != 0xFFFF) {
        Events_DeliverContactEffect(p, p, (s32)eventType, -1, p->inst.pos, VALUE_BITS(ContactEffectStyle, value));
    }
    if (particleType != 0xFFFF) {
        Particle_SpawnChildEffect(p, (s32)particleType, p->space, 1);
    }
    if (soundType != 0xFFFF) {
        G_SoundAt(soundType, p->inst.pos, -1);
    }
}

/* Frees a particle that owns its end and may go. Tells whether it owns its end. */
static bool retire_particle(EffectSystem *world, Shared_Particle *p) {
    if (!((u32)p->flags & 0x100U)) {
        return false;
    }
    if (!((u32)p->flags & 0x800U)) {
        Particle_Free(world, p);
    }
    return true;
}

/* The parts of a departure flash are counted here, which also tells them apart from the effect they are made of. */
static s32 s_departure_parts;

/* A departure flash plays one frame each tick and ends. It moves nowhere, touches nothing and fires no events. */
static void step_departure_flash(EffectSystem *world, Shared_Particle *p, f32 frameStep) {
    p->time += frameStep;
    p->frame = p->time;
    if (p->time >= (f32)p->life) {
        retire_particle(world, p);
    }
}

/* Steps one marked particle. Tells whether it may still react to others. */
static bool step_particle(EffectSystem *world, Shared_Particle *p, f32 frameStep) {
    if (p->ownerId == &s_departure_parts) {
        step_departure_flash(world, p, frameStep);
        return false;
    }
    if (p->time < (f32)p->life && p->life != 1 && !((u32)p->flags & 0x1000U)) {
        if (!Scene_StepVolumeHolds(&p->inst.pos) && p->inst.type != 1054) {
            return retire_particle(world, p);
        }
        move_particle(p, frameStep);
        return true;
    }
    fire_expiry_events(world, p);
    return retire_particle(world, p);
}

/* A particle of type 87 expires the others within range. */
static void expire_neighbours(Shared_Particle *focus, Shared_Particle **colliders, s32 pairCount) {
    CVector3 delta;
    for (s32 j = 0; j < pairCount; j++) {
        Shared_Particle *p = colliders[j];
        if (p->inst.type != 87) {
            Graphu64_SubtractVectors(&delta, &p->inst.pos, &focus->inst.pos);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= g_particleLightMovementDistanceSquared) {
                p->life = 1;
            }
        }
    }
}

static void react_colliders(Shared_Particle **colliders, s32 pairCount) {
    for (s32 i = 0; i < pairCount; i++) {
        Shared_Particle *focus = colliders[i];
        switch (focus->inst.type) {
        case 34:
            Particle_MarkCrowdedActor(0, focus, colliders, pairCount);
            break;
        case 87:
            expire_neighbours(focus, colliders, pairCount);
            break;
        default:
            break;
        }
    }
}

/* Steps the particle system once: marks every particle on the three active lists, then (outside a pause) advances the
 * ones in the play box (or of type 0x41E), fires the impact events of the expired ones and frees them, and lets each
 * collected type 34 particle react to the others and each type 87 particle expire the non-87 ones within range. */
void Particle_UpdateSystem(EffectSystem *world) {
    Shared_Particle *colliders[128];
    Shared_Particle *stepped[128];
    const s32 count = collect_particles(world, stepped);
    s32 pairCount = 0;

    if (g_gameSession.simFrozen != 0 || g_world.frozen != 0) {
        return;
    }
    const f32 frameStep = g_frameElapsedTime * g_particleSimulationTimeScale;
    for (s32 idx = 0; idx < count; idx++) {
        Shared_Particle *p = stepped[idx];
        if (((u32)p->flags & 0x02000100U) != 0x02000100U) {
            continue;
        }
        BITS_CLEAR(p->flags, 0x00100078U);
        if (((CDLight_t *)(uintptr_t)(p->handle))) {
            ((CDLight_t *)(uintptr_t)(p->handle))->m_bEnabled = 0;
        }
        if (!step_particle(world, p, frameStep) || !((u32)p->flags & 0x100U)) {
            continue;
        }
        switch (p->inst.type) {
        case 12:
        case 34:
        case 87:
            colliders[pairCount++] = p;
            break;
        default:
            break;
        }
    }
    react_colliders(colliders, pairCount);
}

#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
extern s32 g_lightingBufferIndex;
extern float g_particleRibbonHeightScale;
extern s32 Visdata_TestBoxAgainstFrustum(CQuatern *planes, Box *box);
extern void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view);
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
extern void Graphu64_GetMatrixTranslation(void *matrix, void *out);
struct RibbonWorld;
extern void Fx_AddParticleRibbonSamples(struct RibbonWorld *effectWorld, Shared_Particle *particle, PackedMatrixWords *matrix);
extern void Fx_StepLinkedRibbons(struct RibbonWorld *world);
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "PORT/PARTICLE_PASS.H"
#include "particle/PARTICLE_SHOOTER.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
/* The pass says which particles one draw call emits and the lens it builds them with (PORT/PARTICLE_PASS.H). */
#define PARTICLE_BUILD_FOR_PASS(particle, out, camera, depth) \
    Particle_BuildMatrixFov((particle), (out), (camera), (depth), ParticlePass_FovY(pass, (camera)->spriteFovY))

/** Tells whether a view looks through the eyes of a player. */
static bool view_is_first_person(const struct SharedPlayer *player, const GameplayCamera *view) {
    if (player == 0 || view == 0 || view->mode != 0) return false;
    return ((const GameplayCamera *)(player->view)) == view;
}

static s32 particle_is_view_weapon_effect(const Shared_Particle *particle, const GameplayCamera *view) {
    return ((u32)particle->flags & 0x400000U) && view_is_first_person(Particle_Shooter(particle), view);
}

/**
 * Gives the point that the light of a particle moves toward: a flash toward the aim of its shooter, a burst back to the eyes
 * of its shooter and so off what it hit, and any other shot along its way.
 */
static CVector3 particle_light_toward(const Shared_Particle *particle, const R_Shot *shot, const struct SharedPlayer *shooter) {
    /* The velocity is that of a fifteenth of a second. */
    static constexpr f32 SECOND = 15.0f;
    CVector3 toward = particle->inst.pos;
    if (shot->life > 0.0f) {
        if (shooter != 0) toward = shooter->aimPoint;
    } else if (shot->burst) {
        if (shooter != 0) {
            toward = shooter->actor.position0;
            toward.y += shooter->actor.eyeHeight;
        }
    } else {
        toward.x += particle->inst.velocity.x * SECOND;
        toward.y += particle->inst.velocity.y * SECOND;
        toward.z += particle->inst.velocity.z * SECOND;
    }
    return toward;
}

/**
 * Gives a particle its light, when the light spec has a row for it and the light reaches the view. The particle itself
 * may stand outside the view. Every view of a split screen names the same source, so one particle is one light.
 *
 * @param particle The particle.
 * @param view The view being drawn.
 */
static void add_particle_light(const Shared_Particle *particle, GameplayCamera *view) {
    const R_ParticleLight *light = R_ParticleLightFor((unsigned)particle->inst.type);
    const R_Shot *shot = R_ShotFor((unsigned)particle->inst.type);

    /* A particle with a light of the game's own pool, such as a missile, puts its row in the place of that light. */
    if (light == NULL || shot == NULL) {
        return;
    }
    const struct SharedPlayer *shooter = Particle_Shooter(particle);
    const f32 reach = shot->range * R_SHOT_METRE;
    const f32 from[3] = {particle->inst.pos.x, particle->inst.pos.y, particle->inst.pos.z};
    const CVector3 toward = particle_light_toward(particle, shot, shooter);
    f32 at[3];
    R_ShotPlace(shot, from, (const f32[3]){toward.x, toward.y, toward.z}, at);
    Box box = {.min = {at[0] - reach, at[1] - reach, at[2] - reach}, .max = {at[0] + reach, at[1] + reach, at[2] + reach}};
    if (!Visdata_TestBoxAgainstFrustum(view->clipPlanes, &box)) {
        return;
    }
    /* The game counts fifteen units a second. */
    f32 share = (f32)particle->opacity * (1.0f / 255.0f) * R_ShotShare(shot, particle->time * (1.0f / 15.0f));
    f32 shown[3], color[3], decay = 1.0f, unused = 1.0f;
    for (int k = 0; k < 3; ++k) {
        const f32 own = (f32)(particle->prim[k] > particle->env[k] ? particle->prim[k] : particle->env[k]) * (1.0f / 255.0f);
        shown[k] = own + (light->tint[k] - own) * light->tint_mix;
    }
    R_ShotLinear(shown, color);
    if (((u32)shot->flags & (u32)R_LIGHT_FLARE) != 0) {
        R_FlareLifetimeDecay(particle->time, (f32)particle->life, &decay, &unused);
        share *= decay;
    }
    const uintptr_t source = particle->handle != NULL ? (uintptr_t)particle->handle : (uintptr_t)particle;
    R_LightsAddShot(source, (uint64_t)(uintptr_t)shooter, at, shot, color, share);
    R_Shot hand;
    if (view_is_first_person(shooter, view) && R_ShotInHand(shot, &hand)) {
        R_ShotPlace(&hand, from, (const f32[3]){view->position.x, view->position.y, view->position.z}, at);
        /* A light of its own beside that of the world: no address is odd. */
        R_LightsAddShot(source | 1u, 0u, at, &hand, color, share);
    }
}

/**
 * Publishes where a particle stands in this frame and gives its draw the step it made since the frame before. Another
 * view of the same frame publishes the same place, which keeps the step.
 *
 * @param particle The particle, with its matrix built.
 * @param held True when it is drawn as held in the hand, which keeps it where the hand is.
 */
static void particle_step_begin(const Shared_Particle *particle, bool held) {
    const uint64_t owner = (uint64_t)(uintptr_t)particle;
    f32 world[16];
    CVector3 place;
    float step[3] = {0.0f, 0.0f, 0.0f};
    Graphu64_ConvertMatrixToFloat(world, Com_Opaque(&particle->mtx[g_lightingBufferIndex]));
    Graphu64_GetMatrixTranslation((char *)world, &place);
    R_InterpGlobalRecordPlace(owner, (uint64_t)particle->inst.type, (const float[3]){place.x, place.y, place.z});
    if (!held) (void)R_InterpGlobalStep(owner, step);
    Geometry_StepSet(step);
}

static bool span_in_view(f32 low, f32 high, f32 viewLow, f32 viewHigh) {
    return low < viewHigh && viewLow < high;
}

/** Tells whether the box around a sprite particle reaches into a view. */
static bool sprite_in_view(const Shared_Particle *node, GameplayCamera *view) {
    const f32 zScale = node->size.z;
    f32 xyScale = node->size.y * zScale;
    const f32 xScale = node->size.x * zScale;
    if (!(xScale <= xyScale)) xyScale = xScale;
    f32 maximum = zScale;
    if (!(xyScale <= maximum)) maximum = xyScale;
    const f32 height = maximum * g_particleRibbonHeightScale;
    const f32 radius = height * g_particleOwnerImpactRadiusAndStrength[0];
    const CVector3 at = node->inst.pos;
    Box box = {.min = {at.x - radius, at.y - radius, at.z - radius}, .max = {at.x + radius, at.y + height, at.z + radius}};
    const bool across = span_in_view(box.min.x, box.max.x, view->clipBounds[0].x, view->clipBounds[1].x) &&
                        span_in_view(box.min.z, box.max.z, view->clipBounds[0].z, view->clipBounds[1].z);
    return across && span_in_view(box.min.y, box.max.y, view->clipBounds[0].y, view->clipBounds[1].y) &&
           Visdata_TestBoxAgainstFrustum(view->clipPlanes, &box);
}

/** Tells whether a particle of the draw list is to be drawn in a view. */
static bool particle_in_view(const Shared_Particle *node, GameplayCamera *view) {
    if (node->inst.region != NULL) return false;
    if (!((u32)node->flags & 0x400000U) && ((const EffectEntry *)(node->desc))->rangeModeFlag == 0) {
        return sprite_in_view(node, view);
    }
    return true;
}

/** Builds the matrix of a particle for the only view, or for no view when several share it. */
static void build_matrix(Shared_Particle *node, ParticlePass pass) {
    if (g_gameSession.players->active.count == 1) {
        CVector3 transformed;
        GameplayCamera *camera = g_gameSession.players->active.head;
        Graphu64_TransformPoint(camera->worldToView, &node->inst.pos, &transformed);
        f32 depth = transformed.z;
        if (depth < 0.0f) depth = -depth;
        PARTICLE_BUILD_FOR_PASS(node, &node->mtx[g_lightingBufferIndex], camera, depth);
    } else {
        Particle_BuildMatrix(node, &node->mtx[g_lightingBufferIndex], 0, 0.0f);
    }
}

void Particle_StepAttachments(EffectSystem *world) {
    for (Shared_Particle *node = (Shared_Particle *)(world->groups.head); node != NULL; node = (Shared_Particle *)(node->groupNext)) {
        /* A matrix that an effect already built on this tick placed the particle too. */
        if ((u32)node->flags & PARTICLE_FLAG_MATRIX_BUILT) continue;
        if (!node->activeSwooshes) {
            if (node->inst.region == NULL) Particle_Attach(node, NULL, NULL);
            continue;
        }
        /* The matrix is not marked as built: a pass draws the particle through a lens of its own. */
        build_matrix(node, ParticlePass_All());
        if (!((u32)((EffectEntry *)(node->desc))->flags & 0x10000U)) {
            Fx_AddParticleRibbonSamples(&g_actorParticleScene, node, &node->mtx[g_lightingBufferIndex]);
        }
    }
    Fx_StepLinkedRibbons(&g_actorParticleScene);
}

static void draw_particle(Shared_Particle *node, GameplayCamera *view) {
    /* A flash at the muzzle stays on the weapon in the hand while the view turns. */
    const bool held = particle_is_view_weapon_effect(node, view) != 0;
    R_ModelHeldSet(held);
    particle_step_begin(node, held);
    if (((EffectEntry *)(node->desc))->rangeModeFlag != 0) Particle_DrawModel(node, view);
    else Particle_DrawSprite(node, view);
    Geometry_StepSet(NULL);
    R_ModelHeldSet(false);
}

/** Draws one particle of the draw list. */
static void draw_listed_particle(Shared_Particle *node, GameplayCamera *view, ParticlePass pass) {
    /* A particle that a region hides gives no light. */
    if (node->inst.region == NULL) add_particle_light(node, view);
    if (!particle_in_view(node, view)) return;
    if (!((u32)node->flags & PARTICLE_FLAG_MATRIX_BUILT)) {
        build_matrix(node, pass);
        BITS_SET(node->flags, PARTICLE_FLAG_MATRIX_BUILT);
    }
    draw_particle(node, view);
}

void Particle_DrawRenderListPass(EffectSystem *world, GameplayCamera *view, ParticlePass pass) {
    for (Shared_Particle *node = (Shared_Particle *)(world->groups.head); node != NULL; node = (Shared_Particle *)(node->groupNext)) {
        /* Deployed mines, traps and waiting napalm gel shine no dynamic light, seen or not: the pool light the
         * game allocated for one is dropped from the frame Defs_SetupPointLights built. */
        if (node->handle != NULL && R_ParticleLightDark((unsigned)node->inst.type)) {
            R_LightsDropSource((uintptr_t)node->handle);
        }
        if (!ParticlePass_Draws(pass, ParticlePass_Splits(pass) && particle_is_view_weapon_effect(node, view))) {
            continue;
        }
        draw_listed_particle(node, view, pass);
    }
}
void Particle_DrawRenderList(EffectSystem *world, GameplayCamera *view) {
    Particle_DrawRenderListPass(world, view, ParticlePass_All());
}

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
extern void Particle_SpawnChildEffect(void *, s32, s32, s32), Particle_FinishActorEffects(void *), Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *, void *);

/* Fires the impact events of an effect that its owner releases. */
static void fire_release_events(EffectSystem *world, Shared_Particle *actor) {
    const EffectEntry *definition = (const EffectEntry *)(actor->desc);
    const s32 index = Particle_HasSurfaceFlag(actor) ? 12 : 10;
    const struct Shared_ParticleEvents *events = (const struct Shared_ParticleEvents *)(Effect_PackRef(world->resource, definition->impactRef));
    const s32 child = events->particles[index];
    const s32 effect = events->effects[index];
    const struct IntPair parameters = events->parameters[index];
    const s32 sound = events->sounds[index];
    if (effect != 0xFFFF)
        Events_DeliverContactEffect(actor, actor, effect, -1, actor->inst.pos, VALUE_BITS(ContactEffectStyle, parameters));
    if (child != 0xFFFF)
        Particle_SpawnChildEffect(actor, child, actor->space, 1);
    if (sound != 0xFFFF)
        G_SoundAt((uint32_t)(s16)sound, actor->inst.pos, -1);
}

void Particle_ReleaseOwnerEmitters(EffectSystem *world, void *owner) {
    Shared_Particle *actor;
    Shared_Particle *next;
    s32 count = 0;

    for (actor = (Shared_Particle *)(world->lists[1].head); actor != NULL; actor = next) {
        next = (Shared_Particle *)(actor->next);
        const bool emits = actor->inst.type == 1054 && ((u32)actor->flags & 0x100U);
        if (!emits || actor->owner != owner) {
            continue;
        }
        BITS_CLEAR(actor->flags, 0x100U);
        fire_release_events(world, actor);
        BITS_SET(actor->flags, 0x100U);
        retire_particle(world, actor);
        count++;
    }
    if (count) {
        G_SoundFlat(2330);
        G_SoundFlat(2330);
    }
}

void Particle_RetireOwnedActors(EffectSystem *world, void *owner) {
    Shared_Particle *actor, *next;

    for (actor = (Shared_Particle *)(world->lists[1].head); actor != NULL; actor = next) {
        next = (Shared_Particle *)(actor->next);
        const bool burns = actor->inst.type == 1054 || actor->inst.type == 1007;
        if (!burns || !((u32)actor->flags & 0x100U) || actor->owner != owner) {
            continue;
        }
        fire_release_events(world, actor);
        retire_particle(world, actor);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

void Particle_SpawnDepartureFlash(CVector3 at, f32 size) {
    /* Effect 1001 is also an explosion of the Tek Crossbow, so its parts are taken out of the world the particles
     * live in: 8 ticks of a fifteenth of a second, which is about half a second. */
    enum { EFFECT_SPARK = 1001, SPARK_TICKS = 8, SPAWN_ONCE = 1, SPAWN_MUTED = 0x200000 };
    static LevelActor place; /* a place in the world and nobody in it */
    EffectSystem *const world = &g_world.batchSlotPool;
    CVector3 up = {0.0f, 1.0f, 0.0f};
    const CVector3 still = {0.0f, 0.0f, 0.0f};
    place.position0 = at;
    (void)Particle_SpawnEffectGroup(world, &place, NULL, &s_departure_parts, NULL, EFFECT_SPARK, still,
                                    Graphu64_BuildDirectionQuaternion(&up), at, 0, -1, SPAWN_ONCE | SPAWN_MUTED);
    for (s32 list = 0; list < 3; list++) {
        for (Shared_Particle *p = (Shared_Particle *)world->lists[list].head; p != NULL; p = (Shared_Particle *)p->next) {
            if (p->ownerId != &s_departure_parts || p->inst.type != EFFECT_SPARK) {
                continue;
            }
            p->inst.type = 0; /* the network counts no part of it as an effect that hurts */
            p->inst.pos = p->prevPos = at;
            p->size.x = p->size.y = size;
            p->time = p->frame = 0.0f;
            p->life = SPARK_TICKS;
        }
    }
}
