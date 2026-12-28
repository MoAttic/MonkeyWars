/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The room of a model effect stays a whole pointer from the actor that starts it to the pool update that reads its mask.
 * The real spawn, the real pool update and the real model update run over a room on the heap, above 4 GiB on a 64 bit
 * host, so a room kept in 32 bits on the way reads from nowhere. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/GAMEFLOW.H"
#include "particle/INSTHDR.H"
#include "test_check.h"

#include <stdint.h>

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

enum { EFFECT = 2128, ROOM_MASK = 0x5A };

Shared_World g_world;
Shared_Game g_gameSettings;
GameSession g_gameSession;
struct CNavData_t g_navigationGraph;
s32 g_screenImageResourcesEnabled[1] = {1};
int g_defaultCameraSurfaceType = 1;
float g_frameElapsedTime = 0.01f;
float g_effectDefaultRadius = 1.0f;
Box g_cameraVolumeBounds = {.min = {-1000.0f, -1000.0f, -1000.0f}, .max = {1000.0f, 1000.0f, 1000.0f}};
EffectDefinitionBounds g_defaultEffectDefinition, g_boundedEffectDefinition;
float g_simpleObjectScaleTransitionTiming[2] = {1.0f, 0.5f};
ScalarFloatView g_simpleObjectScaleTransitionFactor, g_simpleObjectScaleTransitionTarget;
char g_primaryCollisionContext, g_secondaryCollisionContext;
static void *floor_polygon;

void *Scene_FindFloorPolygon(struct Shared_World *world, struct CVector3_t *position)
{
    (void)world; (void)position;
    return floor_polygon;
}

s32 Portal_FindNearestPointIndex(void *graph, void *position) { (void)graph; (void)position; return 0; }
CVector3 *Portal_GetGraphPoint(void *graph, s32 index) { (void)graph; (void)index; return NULL; }
void Graphu64_NormalizeVec3(CVector3 *vector) { (void)vector; }
void Graphu64_ScaleVector(void *out, void *in, f32 scale) { (void)out; (void)in; (void)scale; }
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 model) { (void)world; (void)model; return 0; }
s32 Scene_GetIndexedModelResource(void *world, s32 type) { (void)world; (void)type; return 0; }
s32 Scene_GetModelIdAtIndex(void *world, s32 index) { (void)world; (void)index; return 0; }
void GameObject_ResetActorMotion(void *actor) { (void)actor; }
void RecycleEffectNode(void *pool, void *node) { (void)pool; (void)node; Test_Check(false, "the pool has a free slot"); }
f32 Gobjinst_GetActorHeight(void *actor) { (void)actor; return 0.0f; }
void Scene_SampleWorldLighting(void *world, CVector3 *at, void *lights) { (void)world; (void)at; (void)lights; }
int Unicol_MoveActorWithCollision(SceneEffect *effect, CVector3 position, void *context, f32 frameStep)
{
    (void)frameStep;
    (void)effect; (void)position; (void)context;
    return 0;
}

int main(void)
{
    static SceneEffect slot;
    Node75 *room = calloc(1, sizeof *room);
    LevelActor actor = {0};

    Test_Check(room != NULL, "a room is allocated");
    Test_Check(sizeof(void *) == 4 || (uintptr_t)room > UINT32_MAX, "the room lies above 4 GiB");
    room->mask = ROOM_MASK;
    actor.model = room;
    g_world.system11778.free = &slot;

    Insthdr_PlayActorGraphSound(&actor, (CVector3){1.0f, 2.0f, 3.0f}, EFFECT, 1.0f);
    Test_Check(g_world.system11778.head == &slot, "the effect takes the free slot");
    Test_Check(slot.room == room, "the effect starts in the room of its actor");

    UpdateEffectPool(&g_world.system11778);
    Test_Check(slot.scene == ROOM_MASK, "the pool update reads the mask of that room");

    static SharedPlayer player;
    CVector3 spot = {1.0f, 2.0f, 3.0f};
    floor_polygon = room;
    Test_Check(Playerai_SetPositionAndFloor(&player, &spot) == 1, "a player placed over a floor is told so");
    Test_Check(player.actor.model == room && player.weapon.model == room, "the player and its weapon take that room");

    free(room);
    puts("effect_room: ok");
    return 0;
}
