/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The wandering chickens over a faked world: which level loads are a match, how many chickens it starts with, where they
 * walk, what a ledge does to them, who is counted for a kill and when a dead one comes back. */
#include <math.h>
#include <setjmp.h>
#include <stdlib.h>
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
#include "ENGINE/SCENE/SCENE_FINDACTORTRIGGERRANGE.H"
#include "ENGINE/SCENE/SCENE_REGISTERACTORINSCENELISTS.H"
#include "ENGINE/SCENE_DRAWTRANSITIONCOLOROVERLAY.H"
#include "ENGINE/UNICOL/UNICOL/UNICOL.H"
#include "PORT/CHICKEN.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/SPAWN_CROWD.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "test_check.h"

/* ---- the world around the chickens ---------------------------------------------------------------------------------------- */

Shared_World g_world;
struct CNavData_t g_navigationGraph;
const NetSeam *g_netSeam;
int g_fragTagModelId = 1123;
struct CCollisionInfo2_t g_defaultActorCollisionInfo;
struct CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult g_currentActorInstance;
CollisionResult *g_collisionCurrentActor = &g_currentActorInstance;

Shared_Game g_gameSettings;
GameSession g_gameSession;

enum { NODES = 100, LINKS = NODES - 1, LINK_WALK = 1, LINK_LIFT = 5 };
static _Alignas(16) u8 s_points[sizeof(NavigationBuffer) + NODES * sizeof(NavigationPoint)];
static _Alignas(16) u8 s_links[sizeof(NavigationBuffer) + LINKS * sizeof(NavigationPortal)];
static _Alignas(16) u8 s_definition[264];
static int s_floor, s_random, s_listed, s_splashes, s_clucks, s_cries, s_cvar;
static bool s_no_body, s_no_model;
static bool s_polygons = true; /* false in an arena whose floors are props alone */
static bool s_drawn = true;    /* false in a part of the arena whose props are not there yet */
static bool s_match = true;
static jmp_buf s_fatal;
static f32 s_far_floor; /* the height of the floor past x = 0 is this, so a ledge can stand in the way */
static s32 s_animation;

int Sys_CvarInt(const MoTechCvarRegistry *registry,const char *name, int *value) {
    (void)registry;
    Test_Check(strcmp(name, "g_chickens") == 0, "the only setting read is g_chickens");
    *value = s_cvar;
    return MOTECH_OK;
}
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_fatal, 1);
}
static f32 node_x(int node) {
    return -1000.0f - 500.0f * (f32)node;
}
s32 Graphu64_NextEventRandom(void) {
    return s_random++;
}
f32 Graphu64_RandomBetween(f32 least, f32 most) {
    return least + (most - least) * 0.5f;
}
int Runner_MatchInPlay(void) {
    return s_match;
}
void *Scene_FindFloorPolygon(struct Shared_World *world, struct CVector3_t *at) {
    (void)world;
    (void)at;
    return s_polygons ? &s_floor : nullptr;
}
void *Scene_ResolveFloorPolygon(void *triangle, CVector3 *position) {
    (void)triangle;
    return Scene_FindFloorPolygon(&g_world, position);
}
s32 CCollision_SweepPoint(LevelActor *actor, CVector3 from, CVector3 to, CCollisionInfo2_t *settings) {
    (void)actor;
    Test_Check(settings->dwFlags == 0x4000U, "the ground is the level and no fighter");
    const f32 ground = from.x > 0.0f ? s_far_floor : 0.0f;
    g_collisionCurrentActor->point = (CVector3){from.x, ground, from.z};
    return s_drawn && from.y >= ground && ground >= to.y ? 1 : 0;
}
void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind) {
    (void)world;
    Test_Check(selection == 11 && modelKind == FRAG_TAG_CHARACTER, "a chicken wears the Frag Tag body");
    return s_no_body ? nullptr : s_definition;
}
void Gobjinst_InitializeActor(char *obj, s32 model, s32 kind, s32 unused, void *info, s32 effect, void *owner, f32 heading,
                              CVector3 pos, s32 flags, CVector3 extent, CVector3 offset) {
    (void)unused;
    (void)effect;
    (void)flags;
    (void)offset;
    LevelActor *actor = (LevelActor *)(void *)obj;
    Test_Check(model == -1 && kind == 1123 && extent.x == 2.0f, "the Frag Tag model at the size of its definition");
    if (s_no_model) {
        return;
    }
    actor->kind = 1;
    actor->definition = info;
    actor->model = owner;
    actor->yaw = heading;
    actor->position0 = pos;
}
s32 Gobjinst_RequestAnimationKind(void *actor, s32 kind, s32 flag) {
    (void)actor;
    (void)flag;
    s_animation = kind;
    return 1;
}
s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 pos, u32 *settings, f32 step) {
    (void)settings;
    (void)step;
    actor->position0 = pos;
    return 0;
}
void Scene_RegisterActorInSceneLists(Shared_World *world, LevelActor *object) {
    (void)world;
    (void)object;
    s_listed++;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    s_clucks += cue == 6405 ? 1 : 0; /* the number, so a cue the sound bank lacks fails here */
    s_cries += cue == CHICKEN_CRY ? 1 : 0;
    return 1;
}
s32 Particle_SpawnEffectGroup(struct EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget, s32 kind,
                              CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode,
                              s32 spawnFlags) {
    (void)sys, (void)source, (void)owner, (void)refCount, (void)followTarget, (void)kind, (void)inheritedVelocity;
    (void)rotation, (void)pos, (void)aim, (void)requestedMode, (void)spawnFlags;
    s_splashes++;
    return 0;
}
CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *direction) {
    (void)direction;
    return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
}
void R_InterpGlobalCutOwner(uint64_t owner) {
    (void)owner;
}

static void build_world(void) {
    NavigationBuffer *points = (NavigationBuffer *)(void *)s_points;
    points->stride = (s32)sizeof(NavigationPoint);
    points->count = NODES;
    NavigationPoint *nodes = (NavigationPoint *)(void *)points->data;
    for (int i = 0; i < NODES; i++) {
        nodes[i].position = (CVector3){node_x(i), 0.0f, 0.0f};
    }
    NavigationBuffer *links = (NavigationBuffer *)(void *)s_links;
    links->stride = (s32)sizeof(NavigationPortal);
    links->count = LINKS;
    NavigationPortal *walks = (NavigationPortal *)(void *)links->data;
    for (int i = 0; i < LINKS; i++) {
        walks[i] = (NavigationPortal){(u16)i, (u16)(i + 1), LINK_WALK};
    }
    g_navigationGraph.points = points;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_pusNavLinks = links;
    g_navigationGraph.m_nNavLinks = LINKS;
    const f32 size[3] = {2.0f, 2.0f, 2.0f};
    memcpy(s_definition + 0xFC, size, sizeof size);
}

static void shoot(int chicken, void *damager, s32 damage) {
    LevelActor *actor = Chickens_Actor(chicken);
    Test_Check(actor != nullptr && actor->behavior.hit != nullptr, "a living chicken can be struck");
    CDamageInfo packet = {.target = damager, .m_Hits = damage};
    actor->behavior.hit(actor, &actor->behavior, &packet);
}

/* ---- the cases -------------------------------------------------------------------------------------------------------------- */

static void spawning(void) {
    s_cvar = 0;
    Chickens_MatchStart(&g_world);
    Test_Check(Chickens_Alive() == 0 && s_random == 0, "at 0 there is no chicken and no random number is taken");
    s_cvar = 3;
    g_netSeam = (const NetSeam *)(const void *)s_definition;
    Chickens_MatchStart(&g_world);
    Test_Check(Chickens_Alive() == 0, "a net match has no chicken");
    g_netSeam = nullptr;
    Chickens_MatchStart(&g_world);
    Test_Check(Chickens_Alive() == 3, "a match starts with the number asked for");
    for (int i = 0; i < 3; i++) {
        const LevelActor *actor = Chickens_Actor(i);
        Test_Check(actor != nullptr && actor->team == CHICKEN_PART && actor->behavior.health > 0, "each is a live chicken");
    }
    Chickens_Register(&g_world);
    Test_Check(s_listed == 3, "every living chicken is listed with the actors");
    s_cvar = 99;
    Chickens_MatchStart(&g_world);
    Test_Check(Chickens_Alive() == CHICKENS_MAX, "no match has more than the most");
}

static void wandering(void) {
    s_cvar = 1;
    Chickens_MatchStart(&g_world);
    LevelActor *actor = Chickens_Actor(0);
    actor->yaw = 0.0f;
    const CVector3 start = actor->position0;
    s_clucks = 0;
    Chickens_Step(&g_world, 1.0f);
    Test_Check(actor->position0.z < start.z - 1.0f && fabsf(actor->position0.x - start.x) < 0.01f, "it runs the way it faces");
    Test_Check(s_animation == CHICKEN_ANIMATION_WALK, "and shows its run");
    actor->yaw = -1.5707963f; /* toward +x */
    s_far_floor = -5000.0f;
    for (int i = 0; i < 400 && actor->position0.x < 0.0f; i++) {
        actor->yaw = -1.5707963f;
        Chickens_Step(&g_world, 1.0f);
    }
    Test_Check(actor->position0.x <= 0.0f && actor->position0.y == 0.0f, "it does not run off a ledge");
    Test_Check(s_clucks > 0, "a living chicken clucks with cue 6405");
    s_far_floor = 0.0f;
}

static void killing(void) {
    s_cvar = 3;
    Chickens_MatchStart(&g_world);
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    player.record = &record;
    static LevelActor body;
    body.kind = 1;
    body.flags = 0x100000;
    body.behavior.animation = &player;
    static Shared_Particle shot;
    shot.inst.kind = 2;
    shot.owner = &body;
    static LevelActor turret;
    turret.kind = 1;

    s_cries = s_splashes = 0;
    shoot(0, &body, 0);
    Test_Check(Chickens_Alive() == 3, "a hit that does no damage kills nothing");
    LevelActor *first = Chickens_Actor(0);
    shoot(0, &shot, 256);
    Test_Check(Chickens_Alive() == 2 && record.career.chickens == 1 && s_cries == 1 && s_splashes == 1,
               "a shot kills one, cries, bursts and counts for the shooter");
    CDamageInfo again = {.target = &body, .m_Hits = 256};
    first->behavior.hit(first, &first->behavior, &again);
    Test_Check(record.career.chickens == 1 && s_cries == 1, "a dead chicken is not killed again");
    shoot(1, &body, 1);
    Test_Check(record.career.chickens == 2, "a blow of the player counts too");
    shoot(2, &turret, 256);
    Test_Check(Chickens_Alive() == 0 && record.career.chickens == 2, "a turret's kill counts for nobody");
    s_listed = 0;
    Chickens_Register(&g_world);
    Test_Check(s_listed == 0, "a dead chicken is not listed");
    Chickens_Step(&g_world, (f32)CHICKEN_RETURN_TIME - 1.0f);
    Test_Check(Chickens_Alive() == 0, "a dead chicken stays dead for a while");
    Chickens_Step(&g_world, 1.0f);
    Test_Check(Chickens_Alive() == 3, "and then comes back");
    Chickens_Clear();
    Test_Check(Chickens_Alive() == 0 && Chickens_Actor(0) == nullptr, "a cleared match has none");
}

static void starts_none(const char *lacking) {
    s_cvar = 8;
    s_listed = 0;
    Chickens_MatchStart(&g_world);
    Chickens_Step(&g_world, (f32)CHICKEN_RETURN_TIME);
    Chickens_Register(&g_world);
    Test_Check(Chickens_Alive() == 0 && Chickens_Actor(0) == nullptr && s_listed == 0, lacking);
}

/* A level load behind the menus is no match. It ends the chickens of the match before. */
static void backdrop(void) {
    s_cvar = 8;
    Chickens_MatchStart(&g_world);
    s_match = false;
    s_no_body = true; /* nothing of the chickens is asked of a backdrop */
    starts_none("a load behind the menus has no chicken, with players in it or not");
    s_no_body = false;
    s_match = true;
}

/* No two living chickens on one point of the graph, 500 apart from the next. */
static void each_apart(const char *what) {
    Test_Check(Chickens_Alive() == 8 && Chickens_Apart() == 8, what);
    for (int i = 0; i < 8; i++) {
        Test_Check(Chickens_Actor(i)->position0.y == 0.0f, "on the ground of its point");
    }
}

/* The ground of many arenas is props, with no region polygon under a point. A chicken stands and walks there all the same. */
static void prop_floors(void) {
    s_polygons = false;
    s_cvar = 8;
    for (int match = 0; match < 20; match++) {
        s_random = match * 13;
        Chickens_MatchStart(&g_world);
        each_apart("every chicken has a point of its own");
    }
    shoot(3, nullptr, 256);
    s_random = 0;
    Chickens_Step(&g_world, (f32)CHICKEN_RETURN_TIME);
    Test_Check(Chickens_Alive() == 8 && Chickens_Apart() == 8, "and a dead one comes back to a free one");
    s_cvar = 1;
    Chickens_MatchStart(&g_world);
    LevelActor *actor = Chickens_Actor(0);
    actor->yaw = 0.0f;
    const f32 start = actor->position0.z;
    s_drawn = false;
    Chickens_Step(&g_world, 1.0f);
    Test_Check(actor->position0.z == start, "it stays where the ground is not there yet");
    s_drawn = true;
    actor->yaw = 0.0f;
    Chickens_Step(&g_world, 1.0f);
    Test_Check(actor->position0.z < start - 1.0f && actor->model == nullptr, "and walks once it is");
    s_polygons = true;
}

/* Fewer points than chickens: they share. */
static void few_points(void) {
    s_cvar = 8;
    g_navigationGraph.m_nNavNodes = 3;
    Chickens_MatchStart(&g_world);
    Test_Check(Chickens_Alive() == 8 && Chickens_Apart() < 8, "three points are enough for every chicken");
    g_navigationGraph.m_nNavNodes = NODES;
}

static void barren(void) {
    NavigationPortal *walks = (NavigationPortal *)(void *)((NavigationBuffer *)(void *)s_links)->data;
    for (int i = 0; i < LINKS; i++) {
        walks[i].kind = LINK_LIFT;
    }
    starts_none("a point of a lift holds no chicken");
    for (int i = 0; i < LINKS; i++) {
        walks[i].kind = LINK_WALK;
    }

    NavigationPoint *nodes = (NavigationPoint *)(void *)((NavigationBuffer *)(void *)s_points)->data;
    for (int i = 0; i < NODES; i++) {
        nodes[i].attributes = 0x30u << 16U;
    }
    starts_none("a point in water holds no chicken");
    for (int i = 0; i < NODES; i++) {
        nodes[i].attributes = 0;
    }

    g_navigationGraph.m_nNavNodes = 0;
    g_navigationGraph.m_nNavLinks = 0;
    starts_none("an arena with no navigation graph has no chicken");
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_nNavLinks = LINKS;
}

/* Whether the start of a match stops the game. */
static bool stops(void) {
    if (setjmp(s_fatal) != 0) {
        return true;
    }
    Chickens_MatchStart(&g_world);
    return false;
}

static void broken_assets(void) {
    s_cvar = 1;
    s_no_body = true;
    Test_Check(stops(), "a match without the Frag Tag body stops the game");
    s_no_body = false;
    s_no_model = true;
    Test_Check(stops(), "a match without the Frag Tag model stops the game");
    s_no_model = false;
    Chickens_Clear();
}

int main(void) {
    build_world();
    spawning();
    wandering();
    killing();
    backdrop();
    prop_floors();
    few_points();
    barren();
    broken_assets();
    return 0;
}
