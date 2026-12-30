/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A controller profile asks the pads only about a port that exists, and a released scene leaves no
 * surface normal cached for the geometry of the next one, which may stand at the same address. The
 * real units run. */
#include <limits.h>
#include <math.h>
#include <string.h>

#include "COMMON/CONTROLLER_SESSION_OPERATIONS.H"
#include "input/in_players.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJB.H"
#include "COMMON/WORLD.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "test_check.h"

extern void Scene_FreeSceneResources(Shared_World *scene);
extern CVector3 *Graphu64_GetCachedSurfaceNormal(CVector3 *out, Node75 *node);

GameSession g_gameSession;
struct Node75 *g_regionCachedEdgePolygon;
struct Node75 *g_regionCachedNormalPolygon;
void *g_cachedCeilingCrossProductNode;
void *g_cachedSurfaceNormalNode;
void *g_spawnReferenceFloorPolygon;
CVector3 g_cachedCeilingCrossProduct;
int g_cachedSurfaceNormal[3];
float g_cachedSurfaceDefaultNormalY = 1.0f;
float g_defaultCeilingNormalY = -1.0f;

static int pad_queries, stray_queries;

int Control_IsControllerConnected(int port) {
    pad_queries++;
    if (port < 0 || port >= IN_PLAYERS) {
        stray_queries++;
    }
    return 1;
}

void Rumble_InitPoolNodes(char *pool, char *nodes, s32 count) {
    (void)pool;
    (void)nodes;
    (void)count;
}

void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

void Graphu64_NormalizeVec3(f32 *v) {
    const float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    int i;
    for (i = 0; length != 0.0f && i < 3; i++) {
        v[i] /= length;
    }
}

void *Playerai_GetFirstPlayer(void *pool) {
    (void)pool;
    return NULL;
}

void Player_ReleaseObjectHandles(void *player) {
    (void)player;
}
void G_SoundStopAll(void) {}
void R_RigClear(void) {}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
}
void Scene_ReleaseCachedGeometry(void *scene) {
    (void)scene;
}
void Cache_LevelClose(CacheSectionSet *set) {
    (void)set;
}
void Cache_FreeMemory(void *allocation) {
    (void)allocation;
}

static void check_ports(void) {
    static const s32 missing[] = {INT_MIN, -4, -1, IN_PLAYERS, IN_PLAYERS + 1, INT_MAX};
    ControllerProfile profile;
    size_t i;
    s32 port;

    for (port = 0; port < IN_PLAYERS; port++) {
        Test_Check(Ovlgame_ResetControllerProfile(&profile, port) == 1,
                   "a pad in a port is connected");
    }
    Test_Check(pad_queries == IN_PLAYERS && stray_queries == 0, "each port is asked once");
    for (i = 0; i < sizeof(missing) / sizeof(missing[0]); i++) {
        profile.connected = 1;
        Test_Check(Ovlgame_ResetControllerProfile(&profile, missing[i]) == 0 &&
                       profile.connected == 0,
                   "a port that does not exist has no pad");
    }
    Test_Check(stray_queries == 0, "the pads are not asked about a port that does not exist");
}

static void check_surface_normal(void) {
    static Shared_World world;
    static CollisionBuildVertex vertices[3] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {0, 0, 1, 0}};
    static Node75 node;
    CVector3 normal;

    node.prev = &vertices[0];
    node.cur = &vertices[1];
    node.next = &vertices[2];
    Graphu64_GetCachedSurfaceNormal(&normal, &node);
    Test_Check(fabsf(normal.y) == 1.0f && normal.x == 0.0f, "a level floor has an upright normal");

    Scene_FreeSceneResources(&world);
    /* The next level puts a steep triangle where the old one stood. */
    vertices[1].ceiling = 1.0f;
    Graphu64_GetCachedSurfaceNormal(&normal, &node);
    Test_Check(fabsf(normal.x) > 0.7f && fabsf(normal.y) < 0.71f,
               "the normal comes from the geometry of the new level");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_game_ovlgame_live_fixes ports|surface");
    if (strcmp(argv[1], "ports") == 0) {
        check_ports();
    } else {
        check_surface_normal();
    }
    puts("game_ovlgame_live_fixes: ok");
    return 0;
}
