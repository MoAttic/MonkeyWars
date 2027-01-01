/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module What a world step does for the pictures before any view is drawn. SCENE_STEP.H tells why. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "WEAPONS/WEAPON_RACK.H"

#include "SCENE/SCENE_STEP.H"

#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/TRIPLE.H"
#include "PORT/QUICKMATCH.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

typedef struct StaticObject StaticObject;

extern s32 Gobjinst_BuildAnimatedPose(void *actor, s32 mode);
extern void **Gobjinst_RequestAnimatedModelVariant(void *actor, int variant);
extern void Gobjinst_DrawMaskedModel(LevelActor *actor, struct Dest *shadow, struct ActorRenderSettings *settings);
extern void Gobjinst_DrawTeamMaskedModel(LevelActor *actor, struct Dest *shadow, struct ActorRenderSettings *settings);
extern void **Simpinst_RequestModelVariant(StaticObject *object, s32 variant);
extern struct Shared_Particle *Particle_GetLastSpawnedEffect(void *system);
extern void Cache_UnlockResource(void *cache, void *resource);
extern s32 IsModeThirteen(void);

/* An actor this far from every fighter sleeps. It is past the far plane of every arena, so no view shows one asleep. */
static constexpr f32 STEP_RANGE = 8192.0f;

enum : u32 {
    ACTOR_POSED = 0x200,
    ACTOR_DRAWN = 0x2000,
    ACTOR_MODELLED = 0x40000,
    PART_GLINTS = 0x8000 /* the flag of a first model part that glints in a monochrome view */
};

enum {
    EFFECT_GLINT = 148,
    STATIC_PLAIN = 12, /* the definition kind of a static object that shows no model */
    GLINTS_MAX = 24    /* one step takes at most this many of the 128 particle slots */
};

/* The glint stands half way up the model and is a tenth of its size. */
static constexpr f32 GLINT_HEIGHT = 0.5f, GLINT_SIZE = 0.1f;

static SharedPlayer *first_player(void) {
    return (SharedPlayer *)g_gameSession.menu[0].m_ActiveList.head;
}

static f32 least(f32 a, f32 b) {
    return a < b ? a : b;
}

static f32 most(f32 a, f32 b) {
    return a > b ? a : b;
}

void Scene_StepVolumeUpdate(void) {
    const SharedPlayer *player = first_player();
    if (player == NULL) {
        g_stepVolumeBounds = g_cameraVolumeBounds;
        return;
    }
    CVector3 low = player->actor.position0;
    CVector3 high = low;
    for (player = player->next; player != NULL; player = player->next) {
        const CVector3 at = player->actor.position0;
        low = (CVector3){least(low.x, at.x), least(low.y, at.y), least(low.z, at.z)};
        high = (CVector3){most(high.x, at.x), most(high.y, at.y), most(high.z, at.z)};
    }
    g_stepVolumeBounds.min = (CVector3){low.x - STEP_RANGE, low.y - STEP_RANGE, low.z - STEP_RANGE};
    g_stepVolumeBounds.max = (CVector3){high.x + STEP_RANGE, high.y + STEP_RANGE, high.z + STEP_RANGE};
}

/* Whether a value lies from the lowest of a span up to, not with, its highest. */
static bool axis_holds(f32 low, f32 high, f32 value) {
    return value < high && low <= value;
}

bool Scene_StepVolumeHolds(const CVector3 *place) {
    return axis_holds(g_stepVolumeBounds.min.x, g_stepVolumeBounds.max.x, place->x) &&
           axis_holds(g_stepVolumeBounds.min.y, g_stepVolumeBounds.max.y, place->y) &&
           axis_holds(g_stepVolumeBounds.min.z, g_stepVolumeBounds.max.z, place->z);
}

/* Shows the parts of the team of an actor, as its drawer does. The hit test reads the same mask, so it cannot wait for a
 * draw. */
static void show_team_parts(LevelActor *actor) {
    if (actor->behavior.draw == Gobjinst_DrawMaskedModel) {
        if (actor->team >= 0 && actor->team < 32) {
            actor->behavior.handle = (s32)(1u << (u32)actor->team);
        }
    } else if (actor->behavior.draw == Gobjinst_DrawTeamMaskedModel) {
        actor->behavior.handle = actor->team >= 0 && actor->team < 31 ? (s32)(1u << (u32)actor->team) : 0;
    }
}

static void pose(LevelActor *actor) {
    const u32 shown = ACTOR_MODELLED | ACTOR_DRAWN;
    if (((u32)actor->flags & shown) != shown || actor->behavior.draw == NULL || ((u32)actor->flags & ACTOR_POSED) != 0) {
        return;
    }
    show_team_parts(actor);
    (void)Gobjinst_BuildAnimatedPose(actor, 1);
}

/* Whether the view of a player shows the weapon in the hand. */
static bool holds_weapon_in_view(const SharedPlayer *player) {
    const GameplayCamera *view = (const GameplayCamera *)player->view;
    if (view == NULL || view->bobSuppressed != 0) {
        return false;
    }
    return Weapon_Info(player, player->selectedWeapon) != NULL && player->runType != 0 && player->actor.type != g_fragTagModelId;
}

void Scene_StepActorPoses(Shared_World *world) {
    for (s32 i = 0; i < world->registeredCount; i++) {
        pose(world->registered[i]);
    }
    if (!IsModeThirteen()) {
        return;
    }
    for (SharedPlayer *player = first_player(); player != NULL; player = player->next) {
        pose(&player->actor);
        if (holds_weapon_in_view(player)) {
            pose(&player->weapon);
        }
    }
}

/* What the glint of one model needs. */
typedef struct Glint {
    LevelActor *source; /* or a static object, whose record starts alike */
    CVector3 base;
    CVector3 velocity;
    CQuatern rotation;
} Glint;

static bool model_glints(void *const *resource) {
    if (resource == NULL || *resource == NULL) {
        return false;
    }
    const uint32_t key = Geometry_ModelBlockKey(*resource);
    return Geometry_ModelPartCount(key) > 0 && (Geometry_ModelPartFlags(key, 0) & PART_GLINTS) != 0;
}

/* Whether a place is near a player whose view is monochrome. The player itself does not count. */
static bool near_monochrome_view(const void *source, const CVector3 *place) {
    for (const SharedPlayer *player = first_player(); player != NULL; player = player->next) {
        if (player->view == NULL || player->score == 0 || (const void *)player == source) {
            continue;
        }
        const f32 x = place->x - player->actor.position0.x;
        const f32 y = place->y - player->actor.position0.y;
        const f32 z = place->z - player->actor.position0.z;
        if (x * x + y * y + z * z < g_sceneActorVisibilityDistance * g_sceneActorVisibilityDistance) {
            return true;
        }
    }
    return false;
}

static void spawn_glint(const Glint *glint) {
    CVector3 position = glint->base;
    const f32 height = Gobjinst_GetActorHeight(glint->source);
    position.y += height * GLINT_HEIGHT;
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, glint->source, glint->source, 0, 0, EFFECT_GLINT,
                              glint->velocity, glint->rotation, position, 0, -1, 0);
    struct Shared_Particle *effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
    if (effect != NULL) {
        effect->size.x = Gobjinst_GetActorRadius(glint->source) * GLINT_SIZE;
        effect->size.y = height * GLINT_SIZE;
    }
}

/* Spawns the glint of an actor and gives how many it spawned. */
static int glint_actor(LevelActor *actor) {
    if (((u32)actor->flags & ACTOR_DRAWN) == 0 || !near_monochrome_view(actor, &actor->position0)) {
        return 0;
    }
    void **resource = Gobjinst_RequestAnimatedModelVariant(actor, actor->team);
    const bool glints = model_glints(resource);
    if (resource != NULL) {
        Cache_UnlockResource(0, (void *)resource);
    }
    if (glints) {
        spawn_glint(&(Glint){actor, actor->position0, actor->position1, actor->rotation});
    }
    return glints ? 1 : 0;
}

static int glint_static(StaticObject *object) {
    if (*(const s32 *)object->type == STATIC_PLAIN || !near_monochrome_view(object, &object->position)) {
        return 0;
    }
    void **resource = Simpinst_RequestModelVariant(object, object->model);
    const bool glints = model_glints(resource);
    if (resource != NULL) {
        Cache_UnlockResource(0, (void *)resource);
    }
    if (glints) {
        spawn_glint(&(Glint){(LevelActor *)object, object->position, object->velocity, {0.0f, 0.0f, 0.0f, 1.0f}});
    }
    return glints ? 1 : 0;
}

static bool any_monochrome_view(void) {
    for (const SharedPlayer *player = first_player(); player != NULL; player = player->next) {
        if (player->view != NULL && player->score != 0) {
            return true;
        }
    }
    return false;
}

void Scene_StepGlints(Shared_World *world) {
    /* They spawn thirty times a second, and each lives a set time. */
    static float s_seconds;
    if (!Game_TimerStep(&s_seconds, Game_StepSeconds(g_frameElapsedTime), 1.0f / 30.0f) || !any_monochrome_view()) {
        return;
    }
    int spawned = 0;
    for (SharedPlayer *player = first_player(); player != NULL && spawned < GLINTS_MAX; player = player->next) {
        spawned += glint_actor(&player->actor);
    }
    for (s32 i = 0; i < world->registeredCount && spawned < GLINTS_MAX; i++) {
        spawned += glint_actor(world->registered[i]);
    }
    for (SceneEffect *effect = world->system11778.head; effect != NULL && spawned < GLINTS_MAX; effect = effect->next) {
        spawned += glint_static((StaticObject *)effect);
    }
}
