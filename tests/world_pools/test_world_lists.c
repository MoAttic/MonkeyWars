/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lists of a scene with far more actors, effects and sectors than the cartridge had room for. The real registration,
 * the real player pass, the real effect pass and the real grid loader fill them, and every thing is there in its order.
 * The frames after the first take nothing from the heap, and the end of a level gives all of it back. */
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/GAMEFLOW.H"
#include "SCENE/SCENE_STEP.H"
#include "game/g_world.h"
#include "test_check.h"

#define WRAPS(symbol) __asm__("__wrap_" #symbol)
#define REAL(symbol) __asm__("__real_" #symbol)

extern void Scene_ClearSceneObjectCounts(void *world);
extern void Scene_RegisterActorInSceneLists(Shared_World *world, LevelActor *actor);
extern void Scene_RequestVisibleGridSections(Shared_World *world);
extern void Scene_UnlockActiveSectionResources(void *world);
extern void Playerai_UpdatePlayerRenderResources(void *pool, void *world);

enum { MOVERS = 1500, SIDE = 40, SECTORS = SIDE * SIDE, EFFECTS = 700, FRAMES = 100 };

static int s_taken, s_given; /* blocks asked of the heap and given back to it */
static int s_unlocked;

void *real_malloc(size_t size) REAL(malloc);
void *real_calloc(size_t count, size_t size) REAL(calloc);
void *real_realloc(void *block, size_t size) REAL(realloc);
void real_free(void *block) REAL(free);

void *count_malloc(size_t size) WRAPS(malloc);
void *count_malloc(size_t size) {
    s_taken++;
    return real_malloc(size);
}
void *count_calloc(size_t count, size_t size) WRAPS(calloc);
void *count_calloc(size_t count, size_t size) {
    s_taken++;
    return real_calloc(count, size);
}
void *count_realloc(void *block, size_t size) WRAPS(realloc);
void *count_realloc(void *block, size_t size) {
    s_taken++;
    s_given += block != NULL;
    return real_realloc(block, size);
}
void count_free(void *block) WRAPS(free);
void count_free(void *block) {
    s_given += block != NULL;
    real_free(block);
}

typedef struct Cell {
    f32 minX, minZ, maxX, maxZ;
    s32 occupied;
} Cell;

/* The level grid as the pack lays it out: the low and high edges of the columns and the rows, then the cells. */
static struct {
    s32 stride, count;
    f32 edges[SIDE];
} s_edges[4];
static struct {
    s32 stride, count;
    Cell cells[SECTORS];
} s_cells;
static s32 s_placed = 1;
static struct CacheResourceNode s_nodes[SECTORS];

void *pack_section(void *table, s32 index) WRAPS(GetPackSection);
void *pack_section(void *table, s32 index) {
    (void)table;
    return index < 4 ? (void *)&s_edges[index] : (void *)&s_cells;
}
s32 locate_section(void *directory, s32 bank, s32 section, s32 *size) WRAPS(LocatePackSection);
s32 locate_section(void *directory, s32 bank, s32 section, s32 *size) {
    (void)directory, (void)bank;
    *size = 1;
    return section;
}
void *request(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct)
    WRAPS(Cache_RequestResource);
void *request(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct) {
    (void)unused, (void)source, (void)size, (void)mode, (void)owner, (void)tag, (void)spare, (void)direct;
    return &s_nodes[key];
}
void unlock(void *cache, struct CacheResourceNode *resource) WRAPS(Cache_UnlockResource);
void unlock(void *cache, struct CacheResourceNode *resource) {
    (void)cache, (void)resource;
    s_unlocked++;
}
void rotate_pose(void *actor) WRAPS(Gobjinst_RotatePoseMatrixBuffers);
void rotate_pose(void *actor) {
    (void)actor;
}
s32 interactive(LevelActor *actor) WRAPS(InstHdr_CanActorReceiveInteraction);
s32 interactive(LevelActor *actor) {
    (void)actor;
    return 1;
}
s32 moves(void *actor) WRAPS(InstHdr_HasEnabledMotionHooks);
s32 moves(void *actor) {
    (void)actor;
    return 1;
}

static LevelActor s_actors[MOVERS];
static SharedPlayer s_player;
static SceneEffect s_effects[EFFECTS];
static EffectSlotPool s_effectPool;

static void build_level(void) {
    static s32 definition[8];
    for (int i = 0; i < SIDE; i++) {
        s_edges[0].edges[i] = s_edges[2].edges[i] = (f32)i * 10.0f;
        s_edges[1].edges[i] = s_edges[3].edges[i] = (f32)i * 10.0f + 10.0f;
    }
    for (int axis = 0; axis < 4; axis++) {
        s_edges[axis].count = SIDE;
    }
    for (int i = 0; i < SECTORS; i++) {
        const f32 x = (f32)(i % SIDE) * 10.0f, z = (f32)(i / SIDE) * 10.0f;
        s_cells.cells[i] = (Cell){.minX = x, .minZ = z, .maxX = x + 10.0f, .maxZ = z + 10.0f};
        s_nodes[i].data = &s_placed;
    }
    for (int i = 0; i < MOVERS; i++) {
        s_actors[i].definition = (void *)definition;
    }
    for (int i = 0; i < EFFECTS; i++) {
        s_effects[i].flags = 2;
        s_effects[i].minX = s_effects[i].minZ = 2.0f;
        s_effects[i].maxX = s_effects[i].maxZ = 3.0f;
        s_effects[i].next = i + 1 < EFFECTS ? (void *)&s_effects[i + 1] : NULL;
    }
    s_effectPool.head = (void *)&s_effects[0];
    g_world.gridBoundsAndSections = &s_cells;
    g_gameSession.menu[0].m_ActiveList.head = &s_player;
}

/* One frame: the lists start empty, then take the first movers and a square of cells, side cells long. */
static void frame(int movers, int side) {
    Scene_ClearSceneObjectCounts(&g_world);
    for (int i = 0; i < movers; i++) {
        Scene_RegisterActorInSceneLists(&g_world, &s_actors[i]);
        G_WorldAddDrawable(&g_world, &s_actors[i]);
    }
    Playerai_UpdatePlayerRenderResources(g_gameSession.menu, &g_world);
    g_stepVolumeBounds = (Box){.min = {1.0f, -1.0f, 1.0f}, .max = {(f32)side * 10.0f - 1.0f, 1.0f, (f32)side * 10.0f - 1.0f}};
    CollectVisibleEffectNodes(&s_effectPool, &g_world);
    Scene_RequestVisibleGridSections(&g_world);
}

static void check_frame(int movers, int side) {
    Test_Check(g_world.moverCount == movers + 1, "every mover and the player are listed");
    Test_Check(g_world.movers[movers] == (void *)&s_player, "the player comes after the movers");
    Test_Check(g_world.drawableCount == movers, "every drawable is listed");
    Test_Check(g_world.registeredCount == movers, "every actor is registered");
    Test_Check(g_world.interactiveCount == movers + 1 + EFFECTS, "every actor, the player and every effect can be touched");
    Test_Check(g_world.interactive[movers] == (void *)&s_player, "the player comes after the actors");
    for (int i = 0; i < EFFECTS; i++) {
        Test_Check(g_world.interactive[movers + 1 + i] == (void *)&s_effects[i], "an effect keeps its place");
    }
    for (int i = 0; i < movers; i++) {
        Test_Check(g_world.movers[i] == &s_actors[i], "a mover keeps its place");
        Test_Check(g_world.drawables[i] == &s_actors[i], "a drawable keeps its place");
        Test_Check(g_world.registered[i] == &s_actors[i], "a registered actor keeps its place");
        Test_Check(g_world.interactive[i] == &s_actors[i], "an interactive actor keeps its place");
    }
    Test_Check(g_world.sectorCount == side * side, "every cell in reach is a sector");
    Test_Check(g_world.sectorEntryCount == side * side, "the light query sees every sector");
    for (int i = 0; i < side * side; i++) {
        const WorldSector *sector = &g_world.sectors[i];
        const int x = i % side, z = i / side;
        Test_Check(sector->ids[0] == x && sector->ids[1] == z, "a sector knows its cell");
        Test_Check(sector->resource == &s_nodes[x + z * SIDE], "a sector holds the resource of its cell");
        Test_Check(sector->bounds == &s_cells.cells[x + z * SIDE], "a sector holds the bounds of its cell");
    }
}

static void finish(int side) {
    s_unlocked = 0;
    Scene_UnlockActiveSectionResources(&g_world);
    Test_Check(s_unlocked == side * side, "every sector is unlocked");
}

static void play_level(void) {
    const int before = s_taken - s_given;
    frame(MOVERS, SIDE);
    check_frame(MOVERS, SIDE);
    finish(SIDE);
    Test_Check(s_taken - s_given == before + 5, "five lists hold one block each");
    const int taken = s_taken, given = s_given;
    for (int i = 0; i < FRAMES; i++) {
        frame(MOVERS, SIDE);
        finish(SIDE);
        /* A smaller scene gives no room back, so the next large one asks for none. */
        frame(MOVERS / 10, SIDE / 4);
        finish(SIDE / 4);
    }
    Test_Check(s_taken == taken && s_given == given, "a later frame asks nothing of the heap");
    frame(MOVERS, SIDE);
    check_frame(MOVERS, SIDE);
    finish(SIDE);
    G_WorldFreeLists(&g_world);
    Test_Check(s_taken - s_given == before, "the end of a level gives every block back");
    Test_Check(g_world.interactive == NULL && g_world.registered == NULL && g_world.movers == NULL && g_world.drawables == NULL && g_world.sectors == NULL, "no list is left");
}

int main(void) {
    build_level();
    play_level();
    play_level();
    puts("world_lists: ok");
    return 0;
}
