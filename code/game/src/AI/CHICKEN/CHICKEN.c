/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The wandering chickens. See PORT/CHICKEN.H.
 */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_CALLS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST.H"
#include "ENGINE/SCENE/SCENE_REGISTERACTORINSCENELISTS.H"
#include "ENGINE/SCENE_DRAWTRANSITIONCOLOROVERLAY.H"
#include "PORT/CAREER_TALLY.H"
#include "PORT/CHICKEN.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/SPAWN_CROWD.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "renderer/r_interp.h"

extern CCollisionInfo2_t g_defaultActorCollisionInfo;
extern s32 Gobjinst_RequestAnimationKind(void *actor, s32 kind, s32 flag);
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *direction);

enum {
    CHICKEN_LIFE = 256,       /* one point of health in 256ths: any hit kills */
    EFFECT_SPLASH = 31,       /* the splash of a hit on flesh */
    KIND_PARTICLE = 2,
};

static constexpr u32 PLAYER_FLAGS = 0x300000U; /* of the flags of an actor: a player */

/* World units are centimetres and the game passes 15 time units a second, so a chicken runs 1.5 m/s. */
static constexpr f32 RUN = 10.0f;
static constexpr f32 STEP_DOWN = 100.0f; /* the most a floor may rise or drop in one step, so no chicken leaves a ledge */

/* The sizes of a fighter definition, at the end of the pack record. */
typedef struct FighterSizes {
    u8 unread[0xFC];
    f32 x, y, z;
} FighterSizes;
_Static_assert(sizeof(FighterSizes) == 264, "pack record");

typedef struct Chicken {
    LevelActor actor;
    CVector3 place; /* where it stands. The actor's own position takes root motion, which a chicken does not walk by */
    void *floor;
    f32 turn_in, cluck_in, return_in;
    bool walking, alive;
} Chicken;

/* A place a chicken can stand on, and the floor under it. */
typedef struct Spot {
    CVector3 place;
    void *floor;
} Spot;

static Chicken s_chickens[CHICKENS_MAX];
static int s_count;
static Spot s_spots[SPAWN_WALK_MOST]; /* of the level of the match */
static int s_spot_count;

static f32 between(f32 least, f32 most) {
    return Graphu64_RandomBetween(least, most);
}

static Chicken *chicken_of(const LevelActor *actor) {
    for (int i = 0; i < s_count; i++) {
        if (&s_chickens[i].actor == actor) {
            return &s_chickens[i];
        }
    }
    return nullptr;
}

/* The player who struck or whose projectile did. NULL for a trap or a turret. */
static const SharedPlayer *striker_of(const LevelActor *damager) {
    if (damager == nullptr) {
        return nullptr;
    }
    const LevelActor *actor = damager->kind == KIND_PARTICLE ? (const LevelActor *)((const Shared_Particle *)damager)->owner : damager;
    return actor != nullptr && actor->kind == 1 && ((u32)actor->flags & PLAYER_FLAGS) != 0U
               ? (const SharedPlayer *)actor->behavior.animation
               : nullptr;
}

static void burst(const Chicken *chicken) {
    static LevelActor place; /* a place in the world and nobody in it, so the splash has no owner */
    place.position0 = chicken->place;
    CVector3 up = {0.0f, 1.0f, 0.0f};
    const CQuatern turn = Graphu64_BuildDirectionQuaternion(&up);
    (void)Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, &place, nullptr, 0, nullptr, EFFECT_SPLASH,
                                    (CVector3){0.0f, 0.0f, 0.0f}, turn, place.position0, 0, -1, 1);
}

/* The damage hook of a chicken: the first hit that hurts kills it. */
static void struck(LevelActor *actor, struct Dest *behavior, CDamageInfo *damage) {
    Chicken *chicken = chicken_of(actor);
    if (chicken == nullptr || !chicken->alive || damage->m_Hits <= 0) {
        return;
    }
    behavior->health = 0;
    chicken->alive = false;
    chicken->return_in = (f32)CHICKEN_RETURN_TIME;
    G_SoundAt(CHICKEN_CRY, chicken->place, -1);
    burst(chicken);
    const SharedPlayer *striker = striker_of(damage->target);
    if (striker != nullptr) {
        Career_CountChicken(striker->record);
    }
}

/* Lists every place of the level a chicken can stand on: the walked dry points of the navigation graph that have floor. */
static void find_spots(Shared_World *world) {
    CVector3 points[SPAWN_WALK_MOST];
    const int count = G_SpawnWalkPoints(points);
    s_spot_count = 0;
    for (int i = 0; i < count; i++) {
        CVector3 at = points[i];
        void *const under = Scene_FindFloorPolygon(world, &at);
        if (under != nullptr) {
            at.y = Region_GetPolygonHeight(under, at.x, at.z);
            s_spots[s_spot_count++] = (Spot){at, under};
        }
    }
}

/* Stands a living chicken in the slot, at a random one of the places. */
static void hatch(Shared_World *world, Chicken *chicken) {
    void *const definition = Scene_FindActorDefinition(world, 11, FRAG_TAG_CHARACTER);
    if (definition == nullptr) {
        /* invariant: a match loads the Frag Tag body on every level, and the menus never get here */
        G_Fatal("Chickens: the world has no Frag Tag body");
    }
    const Spot spot = s_spots[(u32)Graphu64_NextEventRandom() % (u32)s_spot_count];
    const CVector3 place = spot.place;
    void *const floor = spot.floor;
    const FighterSizes *sizes = definition;
    const f32 yaw = between(-3.14159265f, 3.14159265f);
    LevelActor *actor = &chicken->actor;
    memset(chicken, 0, sizeof *chicken);
    Gobjinst_InitializeActor((char *)actor, -1, g_fragTagModelId, 0, definition, -1, floor, yaw, place, 0,
                             (CVector3){sizes->x, sizes->y, sizes->z}, (CVector3){0.0f, 0.0f, 0.0f});
    if (actor->kind != 1) {
        /* invariant: a match registers the Frag Tag model with the body */
        G_Fatal("Chickens: the world has no Frag Tag model %d", g_fragTagModelId);
    }
    actor->team = CHICKEN_PART;
    actor->behavior.hit = struck;
    actor->behavior.health = CHICKEN_LIFE;
    actor->behavior.maxHealth = CHICKEN_LIFE;
    chicken->place = place;
    chicken->floor = floor;
    chicken->walking = true;
    chicken->alive = true;
    chicken->turn_in = between(15.0f, 45.0f);
    chicken->cluck_in = between(15.0f, 120.0f);
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)actor);
}

void Chickens_Clear(void) {
    s_count = 0;
    s_spot_count = 0;
    memset(s_chickens, 0, sizeof s_chickens);
}

void Chickens_MatchStart(Shared_World *world) {
    Chickens_Clear();
    const int wanted = G_OptionInt("g_chickens");
    const bool unwanted = g_netSeam != nullptr || wanted <= 0;
    /* The menus load a level behind them too, with nobody in play. That is no match. */
    const bool backdrop = g_gameSettings.local == 0 || g_gameSession.menu->m_ActiveList.count == 0;
    if (unwanted || backdrop) {
        return;
    }
    find_spots(world);
    if (s_spot_count == 0) {
        (void)fprintf(stderr, "chickens: the arena has no floor at a walked point, so it has no chicken\n");
        return;
    }
    s_count = wanted < CHICKENS_MAX ? wanted : CHICKENS_MAX;
    for (int i = 0; i < s_count; i++) {
        hatch(world, &s_chickens[i]);
    }
}

void Chickens_Register(Shared_World *world) {
    for (int i = 0; i < s_count; i++) {
        if (s_chickens[i].alive) {
            Scene_RegisterActorInSceneLists(world, &s_chickens[i].actor);
        }
    }
}

/* Runs a step along the yaw. A wall, a ledge or a missing floor turns the chicken back where it stood. */
static void walk(Chicken *chicken, f32 step) {
    LevelActor *actor = &chicken->actor;
    const f32 stride = RUN * step;
    CVector3 to = chicken->place;
    to.x -= sinf(actor->yaw) * stride;
    to.z -= cosf(actor->yaw) * stride;
    actor->position0 = chicken->place;
    actor->model = chicken->floor;
    Unicol_MoveActorWithCollision(actor, to, (u32 *)&g_defaultActorCollisionInfo, step);
    CVector3 reached = actor->position0;
    void *const floor = actor->model;
    bool blocked = floor == nullptr || hypotf(reached.x - chicken->place.x, reached.z - chicken->place.z) < stride * 0.4f;
    if (!blocked) {
        reached.y = Region_GetPolygonHeight(floor, reached.x, reached.z);
        blocked = !(fabsf(reached.y - chicken->place.y) <= STEP_DOWN);
    }
    if (blocked) {
        actor->yaw += between(2.0f, 4.3f);
    } else {
        chicken->place = reached;
        chicken->floor = floor;
    }
}

static void wander(Chicken *chicken, f32 step) {
    LevelActor *actor = &chicken->actor;
    chicken->turn_in -= step;
    if (chicken->turn_in <= 0.0f) {
        chicken->walking = Graphu64_RandomBetween(0.0f, 1.0f) < 0.75f;
        chicken->turn_in = between(15.0f, 45.0f);
        actor->yaw += between(-1.6f, 1.6f);
    }
    chicken->cluck_in -= step;
    if (chicken->cluck_in <= 0.0f) {
        chicken->cluck_in = between(45.0f, 150.0f);
        G_SoundAt(CHICKEN_CLUCK, chicken->place, (intptr_t)actor);
    }
    if (chicken->walking) {
        walk(chicken, step);
    }
    actor->position0 = chicken->place;
    actor->model = chicken->floor;
    Gobjinst_RequestAnimationKind(actor, chicken->walking ? CHICKEN_ANIMATION_WALK : CHICKEN_ANIMATION_STAND, 0);
    if (actor->behavior.callback11C != nullptr) {
        actor->behavior.callback11C(actor, &actor->behavior);
    }
}

void Chickens_Step(Shared_World *world, f32 step) {
    for (int i = 0; i < s_count; i++) {
        Chicken *chicken = &s_chickens[i];
        if (chicken->alive) {
            wander(chicken, step);
            continue;
        }
        chicken->return_in -= step;
        if (chicken->return_in <= 0.0f) {
            hatch(world, chicken);
        }
    }
}

int Chickens_Alive(void) {
    int alive = 0;
    for (int i = 0; i < s_count; i++) {
        alive += s_chickens[i].alive ? 1 : 0;
    }
    return alive;
}

LevelActor *Chickens_Actor(int index) {
    return index >= 0 && index < s_count && s_chickens[index].alive ? &s_chickens[index].actor : nullptr;
}
