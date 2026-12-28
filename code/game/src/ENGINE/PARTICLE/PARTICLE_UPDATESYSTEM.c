#include "COMMON/RUNTIME_GLOBALS.H"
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
extern char g_actorParticleScene;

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
        if (others[i] != actor && (others[i]->inst.type == 12 || others[i]->inst.type == 34)) {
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
extern void Particle_Update(void *, f32),Particle_FinishActorEffects(void *),Particle_UpdateMatrix(void *);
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
        Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, (struct CDLight_t *)(p->handle));
        p->handle = NULL;
    }
    if (p->ownerId != NULL) {
        --*(p->ownerId);
    }
    p->flags &= 0xFDFFFEFF;
    List_RemoveIntrusive(((IntrusiveList *)(p->list)), p);
    p->list = NULL;
    List_PrependIntrusive(&world->free, p);
    if (p->flags & 0x01000000) {
        List_RemoveIntrusive(&world->groups, p);
    }
}
/* Steps the particle system once: marks every particle on the three active lists, then (outside a pause) advances the
 * ones in the play box (or of type 0x41E), fires the impact events of the expired ones and frees them, and lets each
 * collected type 34 particle react to the others and each type 87 particle expire the non-87 ones within range. */
void Particle_UpdateSystem(EffectSystem *world) {
    Shared_Particle *colliders[128];
    Shared_Particle *stepped[128];
    struct IntPair value;
    CVector3 delta;
    Shared_Particle *p;
    Shared_Particle *node;
    Shared_Particle *focus;
    Shared_Particle **begin;
    EffectEntry *effect;
    struct Shared_ParticleEvents *events;
    CDLight_t *light;
    s32 count;
    s32 idx;
    s32 pairCount;
    s32 i;
    s32 j;
    s32 event;
    u32 particleType;
    u32 eventType;
    u32 soundType;
    count = 0;
    for (idx = 0; idx < 3; idx++) {
        for (node = ((Shared_Particle *)((world->lists + idx)->head)); node != 0; node = ((struct Shared_Particle *)(node->next))) {
#line 180
            node->flags = (node->flags & 0xFFEFFFFF) | 0x02000000;
            stepped[count++] = node;
        }
    }
    if (g_gameSession.simFrozen != 0 || g_world.frozen != 0) {
        return;
    }
    const f32 frameStep = g_frameElapsedTime * g_particleSimulationTimeScale;
    pairCount = 0;
    for (idx = 0; idx < count; idx++) {
        p = stepped[idx];
        if ((p->flags & 0x02000100) != 0x02000100) {
            continue;
        }
        p->flags &= 0xFFEFFF87;
        if (((CDLight_t *)(uintptr_t)(p->handle))) {
            ((CDLight_t *)(uintptr_t)(p->handle))->m_bEnabled = 0;
        }
        if (p->time < (f32)p->life && p->life != 1 && !(p->flags & 0x1000)) {
            if ((g_cameraVolumeBounds.max.x > p->inst.pos.x && g_cameraVolumeBounds.max.y > p->inst.pos.y && g_cameraVolumeBounds.max.z > p->inst.pos.z &&
                 g_cameraVolumeBounds.min.x <= p->inst.pos.x && g_cameraVolumeBounds.min.y <= p->inst.pos.y && g_cameraVolumeBounds.min.z <= p->inst.pos.z) ||
                p->inst.type == 1054) {
                Particle_Update(p, frameStep);
                light = ((CDLight_t *)(uintptr_t)(p->handle));
                if (light) {
                    light->m_bEnabled = 1;
                    light->x = p->inst.pos.x;
                    light->y = p->inst.pos.y;
                    light->z = p->inst.pos.z;
                    light->m_ColorFade = p->alpha * g_particleLightColorFadeScale;
                }
                p->time += frameStep;
            } else {
                if (!(p->flags & 0x100)) {
                    continue;
                }
                if (!(p->flags & 0x800)) {
                    Particle_Free(world, p);
                }
            }
        } else {
            effect = ((EffectEntry *)(p->desc));
            event = Particle_HasSurfaceFlag(p) ? 12 : 10;
            events = ((struct Shared_ParticleEvents *)(Effect_PackRef(world->resource, effect->impactRef)));
            particleType = events->particles[event];
            eventType = events->effects[event];
            value = events->parameters[event];
            soundType = events->sounds[event];
            if (eventType != 0xFFFF) {
                Events_DeliverContactEffect(p, p, eventType, -1, p->inst.pos, VALUE_BITS(ContactEffectStyle, value));
            }
            if (particleType != 0xFFFF) {
                Particle_SpawnChildEffect(p, particleType, p->space, 1);
            }
            if (soundType != 0xFFFF) {
                G_SoundAt(soundType, p->inst.pos, -1);
            }
            if (!(p->flags & 0x100)) {
                continue;
            }
            if (!(p->flags & 0x800)) {
                Particle_Free(world, p);
            }
        }
        if (p->flags & 0x100) {
            switch (p->inst.type) {
            case 12:
            case 34:
            case 87:
                colliders[pairCount++] = p;
                break;
            }
        }
    }
    if (pairCount != 0) {
        begin = colliders;
        for (i = 0; i < pairCount; i++) {
            focus = begin[i];
            switch (focus->inst.type) {
            case 34:
                Particle_MarkCrowdedActor(0, focus, begin, pairCount);
                break;
            case 87:
                for (j = 0; j < pairCount; j++) {
                    p = begin[j];
                    if (p->inst.type != 87) {
                        Graphu64_SubtractVectors(&delta, &p->inst.pos, &focus->inst.pos);
                        if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= g_particleLightMovementDistanceSquared) {
                            p->life = 1;
                        }
                    }
                }
                break;
            case 12:
                break;
            }
        }
    }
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
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "PORT/PARTICLE_PASS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
/* The pass says which particles one draw call emits and the lens it builds them with (PORT/PARTICLE_PASS.H). */
#define PARTICLE_BUILD_FOR_PASS(particle, out, camera, depth) \
    Particle_BuildMatrixFov((particle), (out), (camera), (depth), ParticlePass_FovY(pass, (camera)->spriteFovY))

/** Gives the player that a particle belongs to, or null. */
static const struct SharedPlayer *particle_shooter(const Shared_Particle *particle) {
    const LevelActor *owner = ((const LevelActor *)(particle->owner));
    if (owner == 0 || owner->kind != 1 || !(owner->flags & 0x300000)) {
        return 0;
    }
    return ((const struct SharedPlayer *)(owner->behavior.animation));
}

/** Tells whether a view looks through the eyes of a player. */
static bool view_is_first_person(const struct SharedPlayer *player, const GameplayCamera *view) {
    return player != 0 && view != 0 && view->mode == 0 && ((const GameplayCamera *)(player->view)) == view;
}

static s32 particle_is_view_weapon_effect(const Shared_Particle *particle, const GameplayCamera *view) {
    return (particle->flags & 0x400000) && view_is_first_person(particle_shooter(particle), view);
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
    const struct SharedPlayer *shooter = particle_shooter(particle);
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
    if ((shot->flags & R_LIGHT_FLARE) != 0) {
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
    Graphu64_ConvertMatrixToFloat(world, &particle->mtx[g_lightingBufferIndex]);
    Graphu64_GetMatrixTranslation((char *)world, &place);
    R_InterpGlobalRecordPlace(owner, (uint64_t)particle->inst.type, (const float[3]){place.x, place.y, place.z});
    if (!held) (void)R_InterpGlobalStep(owner, step);
    Geometry_StepSet(step);
}

void Particle_DrawRenderListPass(EffectSystem *world, GameplayCamera *view, ParticlePass pass) {
    Box box;
    CVector3 transformed;
    Shared_Particle *node;
    s32 visible, built;
    f32 zScale, xyScale, xScale, maximum, height, radius;
    f32 minX, maxX, minY, maxY, minZ, maxZ;
    f32 depth;
    GameplayCamera *camera;
    u32 skipAttached;
    if (world->groups.head != NULL) {
        for (node = (Shared_Particle *)(world->groups.head); node != NULL; node = (Shared_Particle *)(node->groupNext)) {
            /* Deployed mines, traps and waiting napalm gel shine no dynamic light, seen or not: the pool light the
             * game allocated for one is dropped from the frame Defs_SetupPointLights built. */
            if (node->handle != NULL && R_ParticleLightDark((unsigned)node->inst.type)) {
                R_LightsDropSource((uintptr_t)node->handle);
            }
            if (!ParticlePass_Draws(pass, ParticlePass_Splits(pass) &&
                                              particle_is_view_weapon_effect(node, view))) {
                continue;
            }
            visible = 0;
            built = node->flags & 0x100000;
            if (node->inst.region == NULL) {
                if (!(node->flags & 0x400000) && ((EffectEntry *)(node->desc))->rangeModeFlag == 0) {
                    zScale = node->size.z;
                    xyScale = node->size.y * zScale;
                    xScale = node->size.x * zScale;
                    if (!(xScale <= xyScale)) xyScale = xScale;
                    maximum = zScale;
                    if (!(xyScale <= maximum)) maximum = xyScale;
                    height = maximum * g_particleRibbonHeightScale;
                    radius = height * g_particleOwnerImpactRadiusAndStrength[0];
                    minX = node->inst.pos.x - radius;
                    box.min.x = minX;
                    maxX = node->inst.pos.x + radius;
                    box.max.x = maxX;
                    minY = node->inst.pos.y - radius;
                    box.min.y = minY;
                    maxY = node->inst.pos.y + height;
                    box.max.y = maxY;
                    minZ = node->inst.pos.z - radius;
                    box.min.z = minZ;
                    maxZ = node->inst.pos.z + radius;
                    box.max.z = maxZ;
                    if (minX < view->clipBounds[1].x && view->clipBounds[0].x < maxX &&
                        minZ < view->clipBounds[1].z && view->clipBounds[0].z < maxZ &&
                        minY < view->clipBounds[1].y && view->clipBounds[0].y < maxY &&
                        Visdata_TestBoxAgainstFrustum(view->clipPlanes, &box)) {
                        visible = 1;
                    }
                } else visible = 1;
            }
            /* A particle that a region hides gives no light. */
            if (node->inst.region == NULL) add_particle_light(node, view);
            do {
                if (visible) {
                    if (!built) {
                        if (g_gameSession.players->active.count == 1) {
                            camera = g_gameSession.players->active.head;
                            Graphu64_TransformPoint(camera->worldToView, &node->inst.pos, &transformed);
                            depth = transformed.z;
                            if (depth < 0.0f) depth = -depth;
                            PARTICLE_BUILD_FOR_PASS(node, &node->mtx[g_lightingBufferIndex], camera, depth);
                        } else {
                            Particle_BuildMatrix(node, &node->mtx[g_lightingBufferIndex], 0, 0.0f);
                        }
                        node->flags |= 0x100000;
                    }
                    /* A flash at the muzzle stays on the weapon in the hand while the view turns. */
                    const bool held = particle_is_view_weapon_effect(node, view) != 0;
                    R_ModelHeldSet(held);
                    particle_step_begin(node, held);
                    if (((EffectEntry *)(node->desc))->rangeModeFlag != 0) Particle_DrawModel(node, view);
                    else Particle_DrawSprite(node, view);
                    Geometry_StepSet(NULL);
                    R_ModelHeldSet(false);
                    if (!node->activeSwooshes || built) break;
                    skipAttached = ((EffectEntry *)(node->desc))->flags & 0x10000;
                } else {
                    if (!node->activeSwooshes || built) break;
                    if (g_gameSession.players->active.count == 1) {
                        camera = g_gameSession.players->active.head;
                        Graphu64_TransformPoint(camera->worldToView, &node->inst.pos, &transformed);
                        depth = transformed.z;
                        if (depth < 0.0f) depth = -depth;
                        PARTICLE_BUILD_FOR_PASS(node, &node->mtx[g_lightingBufferIndex], camera, depth);
                    } else {
                        Particle_BuildMatrix(node, &node->mtx[g_lightingBufferIndex], 0, 0.0f);
                    }
                    node->flags |= 0x100000;
                    skipAttached = ((EffectEntry *)(node->desc))->flags & 0x10000;
                }
                if (!skipAttached) {
                    Fx_AddParticleRibbonSamples((struct RibbonWorld *)&g_actorParticleScene, node, &node->mtx[g_lightingBufferIndex]);
                }
            } while (0);
        }
    }
}
void Particle_DrawRenderList(EffectSystem *world, GameplayCamera *view) {
    Particle_DrawRenderListPass(world, view, ParticlePass_All());
}

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
typedef struct DraftActions827C8 {
    struct IntPair params[14]; u16 animation[14], effect[14], sound[14];
} DraftActions827C8;
extern void Particle_SpawnChildEffect(void *, s32, s32, s32), Particle_FinishActorEffects(void *), Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *, void *);
void Particle_ReleaseOwnerEmitters(EffectSystem *world, void *owner)
{
  Shared_Particle *actor;
  Shared_Particle *next;
  DraftActions827C8 *actions;
  EffectEntry *model;
  struct IntPair params;
  s32 animation;
  s32 effect;
  s32 sound;
  s32 count = 0;
  s32 index;
  actor = (Shared_Particle *)(world->lists[1].head);
  while (actor)
  {
    next = (Shared_Particle *)(actor->next);
    if (((actor->inst.type == 1054) && (actor->flags & 0x100)) && (actor->owner == owner))
    {
      model = (EffectEntry *)(actor->desc);
      actor->flags &= ~0x100;
      index = (Particle_HasSurfaceFlag(actor)) ? (12) : (10);
      actions = (DraftActions827C8 *)(Effect_PackRef(world->resource, model->impactRef));
      animation = actions->animation[index];
      effect = actions->effect[index];
      params = actions->params[index];
      sound = actions->sound[index];
      if (effect != 0xFFFF)
      {
        Events_DeliverContactEffect(actor, actor, effect, -1, actor->inst.pos, VALUE_BITS(ContactEffectStyle, params));
      }
      if (animation != 0xFFFF)
      {
        Particle_SpawnChildEffect(actor, animation, actor->space, 1);
      }
      if (sound != 0xFFFF)
      {
        G_SoundAt((s16) sound, actor->inst.pos, -1);
      }
      actor->flags |= 0x100;
      if (actor->flags & 0x100)
      {
      if (!(actor->flags & 0x800))
      {
        Particle_FinishActorEffects(actor);
        if (actor->activeSwooshes)
        {
          Particle_UpdateMatrix(actor);
          Fx_DetachParticleSwooshes(&g_actorParticleScene, actor);
        }
        if (actor->handle != NULL)
        {
          Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, (struct CDLight_t *)(actor->handle));
          actor->handle = NULL;
        }
        if (actor->ownerId != NULL)
        {
          --*(actor->ownerId);
        }
        actor->flags &= 0xFDFFFEFF;
        List_RemoveIntrusive(actor->list, actor);
        actor->list = NULL;
        List_PrependIntrusive(&world->free, actor);
        if (actor->flags & 0x1000000)
        {
          List_RemoveIntrusive(&world->groups, actor);
        }
      }
      }
      count++;
    }
    actor = next;
  }

  if (count)
  {
    G_SoundFlat(2330);
    G_SoundFlat(2330);
  }
}

void Particle_RetireOwnedActors(EffectSystem *world, void *owner) {
    Shared_Particle *actor, *next;
    EffectEntry *definition;
    DraftActions827C8 *effects;
    s32 index;
    s32 animation, effect, sound;
    struct IntPair pair;
    actor = (Shared_Particle *)(world->lists[1].head);
    while (actor != NULL) {
        next = (Shared_Particle *)(actor->next);
        if ((actor->inst.type == 1054 || actor->inst.type == 1007) &&
            (actor->flags & 0x100) && (actor->owner == owner)) {
            definition = (EffectEntry *)(actor->desc);
            index = Particle_HasSurfaceFlag(actor) ? 12 : 10;
            effects = (DraftActions827C8 *)(Effect_PackRef(world->resource, definition->impactRef));
            animation = effects->animation[index];
            effect = effects->effect[index];
            pair = effects->params[index];
            sound = effects->sound[index];
            if (effect != 0xFFFF)
                Events_DeliverContactEffect(actor, actor, effect, -1, actor->inst.pos, VALUE_BITS(ContactEffectStyle, pair));
            if (animation != 0xFFFF)
                Particle_SpawnChildEffect(actor, animation, actor->space, 1);
            if (sound != 0xFFFF)
                G_SoundAt((s16)sound, actor->inst.pos, -1);
            if (actor->flags & 0x100) {
                if (!(actor->flags & 0x800)) {
                    Particle_FinishActorEffects(actor);
                    if (actor->activeSwooshes) {
                        Particle_UpdateMatrix(actor);
                        Fx_DetachParticleSwooshes(&g_actorParticleScene, actor);
                    }
                    if (actor->handle != NULL) {
                        Gdynlight_ReleaseLight(&g_world.resources.dynamicLightPool, (struct CDLight_t *)(actor->handle));
                        actor->handle = NULL;
                    }
                    if (actor->ownerId != NULL) --*(actor->ownerId);
                    actor->flags &= 0xFDFFFEFF;
                    List_RemoveIntrusive(actor->list, actor);
                    actor->list = NULL;
                    List_PrependIntrusive(&world->free, actor);
                    if (actor->flags & 0x1000000)
                        List_RemoveIntrusive(&world->groups, actor);
                }
            }
        }
        actor = next;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
