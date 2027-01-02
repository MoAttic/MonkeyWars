/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What one tick of the players costs, which no test runs. Player_UpdateWorldPlayers, the move against the level, the
 * camera, the aim sweeps and the model registry are the game's own. The level is made here: floor tiles, pillars, crates and
 * stairs in sixteen sectors. The digest at the end holds the motion, aim and camera of every player of every tick, so two builds
 * that print the same digest played the same match.
 *
 *   bench_player_step [ticks] [seats] [views] [detail]
 *
 * detail cuts every face of the level into detail x detail pieces. Actors do not touch each other, and effects, sounds and
 * routes are the stand ins of soak_arena.h.
 */
#define _POSIX_C_SOURCE 200809L /* the clock of the processor */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/PROBE.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "OVLGAME/OVLGAME_INITIALIZEPLAYERPOOL.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "modes/modes.h"
#include "qcommon/com_rng.h"
#include "soak_arena.h"
#include "test_check.h"

extern float g_frameElapsedTime;
extern void CCollision_Initialize(void);
extern void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);

enum { SEATS = COM_SEAT_MAX, SECTORS_A_SIDE = 4, SECTORS = SECTORS_A_SIDE * SECTORS_A_SIDE };
enum { TILES_A_SIDE = 2, THINGS = 20, PROPS = TILES_A_SIDE * TILES_A_SIDE + THINGS };
enum { MODEL_TILE, MODEL_PILLAR, MODEL_CRATE, MODEL_STAIRS, MODELS, PARTS = 4, PILLAR_SIDES = 16, STEPS = 6 };
static const float k_sector = 2048.0f, k_tile = 1024.0f;

/* ---- the level */

/** One mesh while it grows. The corners of a face turn counter clockwise seen from outside. */
typedef struct Mesh {
    R_Vertex *vertices;
    uint16_t *indices;
    uint32_t count, room;
} Mesh;

static uint32_t s_models[MODELS][2]; /* the model block of each resource */
static void *s_blocks[MODELS];
static struct {
    uint32_t sections, offset, size;
    _Alignas(8) s32 bytes; /* the props follow the two words of their header without a gap */
    s32 count;
    PlacedProp props[PROPS];
} s_packs[SECTORS];
static void *s_resources[SECTORS];
static float s_bounds[SECTORS][4];
static WorldSector s_sectors[SECTORS];

static float roll(float low, float high) {
    static uint32_t state = 2463534242u;
    state ^= state << 13U;
    state ^= state >> 17U;
    state ^= state << 5U;
    return low + (high - low) * ((float)(state >> 8U) / 16777216.0f);
}

static void add_corner(Mesh *mesh, CVector3 at) {
    if (mesh->count == mesh->room) {
        mesh->room = mesh->room ? mesh->room * 2 : 256;
        mesh->vertices = realloc(mesh->vertices, mesh->room * sizeof *mesh->vertices);
        mesh->indices = realloc(mesh->indices, mesh->room * sizeof *mesh->indices);
        Test_Check(mesh->vertices && mesh->indices, "memory for the level");
    }
    Test_Check(mesh->count < UINT16_MAX, "a mesh has 16 bit indices, so take less detail");
    mesh->vertices[mesh->count] = (R_Vertex){.position = {at.x, at.y, at.z}};
    mesh->indices[mesh->count] = (uint16_t)mesh->count;
    ++mesh->count;
}

static CVector3 between(const CVector3 quad[4], float u, float v) {
    const float w[4] = {(1 - u) * (1 - v), u * (1 - v), u * v, (1 - u) * v};
    CVector3 at = {0};
    for (int i = 0; i < 4; ++i) {
        at.x += quad[i].x * w[i];
        at.y += quad[i].y * w[i];
        at.z += quad[i].z * w[i];
    }
    return at;
}

/** Adds a face in pieces x pieces squares. The game winds a face clockwise. */
static void add_face(Mesh *mesh, CVector3 a, CVector3 b, CVector3 c, CVector3 d, int pieces) {
    const CVector3 quad[4] = {a, b, c, d};
    for (int row = 0; row < pieces; ++row) {
        for (int column = 0; column < pieces; ++column) {
            const float u = (float)column / (float)pieces, v = (float)row / (float)pieces, step = 1.0f / (float)pieces;
            const CVector3 p[4] = {between(quad, u, v), between(quad, u + step, v), between(quad, u + step, v + step),
                                   between(quad, u, v + step)};
            static const int order[6] = {0, 2, 1, 0, 3, 2};
            for (int i = 0; i < 6; ++i) {
                add_corner(mesh, p[order[i]]);
            }
        }
    }
}

/** A box that stands on the floor, without its underside. */
static void add_box(Mesh *mesh, CVector3 low, CVector3 high, int pieces) {
    const CVector3 a = {low.x, low.y, high.z}, b = {high.x, low.y, high.z}, c = {high.x, low.y, low.z}, d = low;
    const CVector3 e = {low.x, high.y, high.z}, f = high, g = {high.x, high.y, low.z}, h = {low.x, high.y, low.z};
    add_face(mesh, a, b, f, e, pieces);
    add_face(mesh, b, c, g, f, pieces);
    add_face(mesh, c, d, h, g, pieces);
    add_face(mesh, d, a, e, h, pieces);
    add_face(mesh, e, f, g, h, pieces);
}

static CVector3 rim(int side, float radius, float height) {
    const float turn = 6.2831853f * (float)side / (float)PILLAR_SIDES;
    return (CVector3){radius * sinf(turn), height, radius * cosf(turn)};
}

static void build_mesh(Mesh *mesh, int model, int detail) {
    const float half = k_tile * 0.5f;
    switch (model) {
    case MODEL_TILE:
        add_face(mesh, (CVector3){-half, 0, half}, (CVector3){half, 0, half}, (CVector3){half, 0, -half}, (CVector3){-half, 0, -half},
                 8 * detail);
        break;
    case MODEL_PILLAR:
        for (int side = 0; side < PILLAR_SIDES; ++side) {
            for (int ring = 0; ring < 3; ++ring) {
                const float low = 120.0f * (float)ring, high = low + 120.0f;
                add_face(mesh, rim(side, 60, low), rim(side + 1, 60, low), rim(side + 1, 60, high), rim(side, 60, high), detail);
            }
        }
        break;
    case MODEL_CRATE:
        add_box(mesh, (CVector3){-70, 0, -70}, (CVector3){70, 110, 70}, detail);
        break;
    default:
        for (int step = 0; step < STEPS; ++step) {
            const float deep = 40.0f * (float)step;
            add_box(mesh, (CVector3){-120, 0, -120 + deep}, (CVector3){120, 20.0f * (float)(step + 1), -80 + deep}, detail);
        }
        break;
    }
}

/** Hands a model to the registry of the game, its triangles in even parts. */
static void adopt_model(int number, int detail) {
    Mesh mesh = {0};
    build_mesh(&mesh, number, detail);
    Pack_Model model = {.vertices = mesh.vertices, .vertex_count = mesh.count, .indices = mesh.indices, .index_count = mesh.count};
    model.parts = calloc(PARTS, sizeof *model.parts);
    Test_Check(model.parts != nullptr, "memory for the level");
    const uint32_t triangles = mesh.count / 3;
    for (uint32_t part = 0; part < PARTS; ++part) {
        const uint32_t from = triangles * part / PARTS, to = triangles * (part + 1) / PARTS;
        model.parts[part] = (Pack_ModelPart){.first_index = from * 3, .index_count = (to - from) * 3};
    }
    model.part_count = PARTS;
    const uint32_t key = GEOMETRY_PACK_KEY + (uint32_t)number;
    Geometry_ModelAdopt(key, (R_ModelHandle)(number + 1), &model);
    Geometry_ModelBlockWrite(s_models[number], key);
    s_blocks[number] = s_models[number];
}

/** The box of a prop in the world, from the corners of its mesh. */
static void bound_prop(PlacedProp *prop, const Pack_Model *model) {
    float matrix[16];
    memcpy(matrix, prop->matrix, sizeof matrix);
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        const float *p = model->vertices[v].position;
        float at[3];
        for (int axis = 0; axis < 3; ++axis) {
            at[axis] = p[0] * matrix[axis] + p[1] * matrix[4 + axis] + p[2] * matrix[8 + axis] + matrix[12 + axis];
        }
        prop->min = (CVector3){v ? fminf(prop->min.x, at[0]) : at[0], v ? fminf(prop->min.y, at[1]) : at[1],
                               v ? fminf(prop->min.z, at[2]) : at[2]};
        prop->max = (CVector3){v ? fmaxf(prop->max.x, at[0]) : at[0], v ? fmaxf(prop->max.y, at[1]) : at[1],
                               v ? fmaxf(prop->max.z, at[2]) : at[2]};
    }
}

static void place_prop(PlacedProp *prop, int model, CVector3 at, float turn) {
    const float c = cosf(turn), s = sinf(turn);
    const float matrix[16] = {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, at.x, at.y, at.z, 1};
    memcpy(prop->matrix, matrix, sizeof matrix);
    prop->position = at;
    prop->loadedResource = (void *)&s_blocks[model];
    bound_prop(prop, Geometry_ModelPack(GEOMETRY_PACK_KEY + (uint32_t)model));
}

static void fill_sector(int number) {
    const float x = ((float)(number % SECTORS_A_SIDE) - SECTORS_A_SIDE / 2) * k_sector;
    const float z = ((float)(number / SECTORS_A_SIDE) - SECTORS_A_SIDE / 2) * k_sector;
    typeof(s_packs[0]) *const pack = &s_packs[number];
    pack->sections = 1;
    pack->offset = (uint32_t)offsetof(typeof(s_packs[0]), bytes);
    pack->size = (uint32_t)sizeof *pack;
    pack->count = PROPS;
    for (int i = 0; i < PROPS; ++i) {
        if (i < TILES_A_SIDE * TILES_A_SIDE) {
            const float column = (float)(i % TILES_A_SIDE) + 0.5f, row = (float)(i / TILES_A_SIDE) + 0.5f;
            place_prop(&pack->props[i], MODEL_TILE, (CVector3){x + column * k_tile, 0, z + row * k_tile}, 0.0f);
        } else {
            const CVector3 at = {x + roll(150.0f, k_sector - 150.0f), 0, z + roll(150.0f, k_sector - 150.0f)};
            place_prop(&pack->props[i], MODEL_PILLAR + i % (MODELS - 1), at, roll(-3.1f, 3.1f));
        }
    }
    s_resources[number] = pack;
    const float bounds[4] = {x, z, x + k_sector, z + k_sector};
    memcpy(s_bounds[number], bounds, sizeof bounds);
    s_sectors[number] = (WorldSector){.resource = (void *)&s_resources[number], .bounds = s_bounds[number]};
}

static void build_level(int detail) {
    for (int model = 0; model < MODELS; ++model) {
        adopt_model(model, detail);
    }
    for (int sector = 0; sector < SECTORS; ++sector) {
        fill_sector(sector);
    }
    g_world.sectors = s_sectors;
    g_world.sectorCount = SECTORS;
    g_world.resources.minimumCollisionY = -2000.0f;
}

/* ---- the match */

/** The camera takes the shape of the picture from the window, and no window is open here. */
bool picture_size(uint32_t *width, uint32_t *height) __asm__("__wrap_Sys_RenderTargetSize");
bool picture_size(uint32_t *width, uint32_t *height) {
    *width = 1920;
    *height = 1080;
    return true;
}

static void start_match(int seats, int views) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed(1);
    g_gameSession.mode = SOAK_MATCH_MODE;
    g_gameSettings.local = 1;
    g_gameSettings.counters.transitionActive = 1;
    g_gameSettings.counters.mask = 2560;
    ((Shared_Game *)(void *)&g_gameSettings)->speedFactor = 1.0f;
    g_currentResultMode.kind = MODES_KIND_BLOOD_LUST;
    for (int seat = 0; seat < seats; ++seat) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        record->enabled = 1;
        record->locked = seat >= views;
        record->slot = (u8)seat;
        record->character = (s8)(seat % SOAK_SLOTS);
        record->yawSensitivity = record->sensitivity = 128;
    }
    Pools_ResetActorPools(g_gameSession.players, views);
    G_GameModeStart(MODES_KIND_BLOOD_LUST);
    Player_InitializePlayerPool(g_gameSession.menu, seats, 0);
    Soak_ArenaStand(g_gameSession.menu);
    for (SharedPlayer *player = g_gameSession.menu->m_ActiveList.head; player != nullptr; player = player->next) {
        Resource_u1 *const body = (void *)player->actor.definition;
        body->collisionExtent = 20.48f;
        body->valueEC = 40.96f;
        body->valueF4 = 91.0f;
        ((MovementDescriptor *)(void *)body)->speed = 1.0f;
        player->controlKind = 1;
        player->marker = 1;
        player->actor.position0.y = 1.0f;
    }
}

static uint64_t s_digest = 14695981039346656037u;

static void digest(const void *bytes, size_t size) {
    const uint8_t *at = bytes;
    for (size_t i = 0; i < size; ++i) {
        s_digest = (s_digest ^ at[i]) * 1099511628211u;
    }
}

static void digest_player(const SharedPlayer *player) {
    const LevelActor *const body = &player->actor;
    digest(&body->position0, sizeof body->position0);
    digest(&body->position1, sizeof body->position1);
    digest(&body->floorHeight, sizeof body->floorHeight);
    digest(&body->floorDirection, sizeof body->floorDirection);
    digest(&body->motionState, sizeof body->motionState);
    digest(&body->yaw, sizeof body->yaw);
    digest(&player->actionState, sizeof player->actionState);
    digest(&player->aim, sizeof player->aim);
    digest(&player->aimPoint, sizeof player->aimPoint);
    digest(&player->aimRotation, sizeof player->aimRotation);
    digest(&player->carriedPosition, sizeof player->carriedPosition);
    digest(&player->targetPosition, sizeof player->targetPosition);
    const GameplayCamera *const view = player->view;
    if (view != nullptr) {
        digest(view->worldToView, sizeof view->worldToView);
        digest(view->viewProjection, sizeof view->viewProjection);
        digest(view->clipPlanes, sizeof view->clipPlanes);
    }
}

/** Where the first player stands. */
static CVector3 first_place(void) {
    const SharedPlayer *const first = g_gameSession.menu->m_ActiveList.head;
    return first->actor.position0;
}

static double cpu_microseconds(void) {
    struct timespec now;
    (void)clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now);
    return (double)now.tv_sec * 1e6 + (double)now.tv_nsec * 1e-3;
}

static int argument(int argc, char **argv, int number, int otherwise, int most) {
    const int value = argc > number ? atoi(argv[number]) : otherwise;
    Test_Check(value >= 0 && value <= most, "bench_player_step [ticks] [seats] [views] [detail]");
    return value;
}

int main(int argc, char **argv) {
    const int ticks = argument(argc, argv, 1, 1800, 1000000), seats = argument(argc, argv, 2, 4, SEATS);
    const int views = argument(argc, argv, 3, 4, seats), detail = argument(argc, argv, 4, 1, 16);
    MoTechEngine *engine = Soak_ArenaOpen();
    CCollision_Initialize();
    build_level(detail);
    start_match(seats, views);
    double spent = 0.0, longest = 0.0, walked = 0.0;
    for (int tick = 0; tick < ticks; ++tick) {
        g_frameElapsedTime = GAME_AUTHORED_STEP;
        g_tickSeconds = GAME_AUTHORED_SECONDS;
        Com_RngSharedAdvance();
        const CVector3 before = first_place();
        const double start = cpu_microseconds();
        Player_UpdateWorldPlayers(g_gameSession.menu);
        const double took = cpu_microseconds() - start;
        spent += took;
        longest = fmax(longest, took);
        const CVector3 after = first_place();
        walked += hypot((double)(after.x - before.x), (double)(after.z - before.z));
        for (const SharedPlayer *player = g_gameSession.menu->m_ActiveList.head; player != nullptr; player = player->next) {
            digest_player(player);
        }
    }
    Test_Check(walked > (double)ticks, "the players walk, so the numbers say something");
    (void)printf("player_step: %d seats, %d views, detail %d: %.2f us a tick, longest %.1f us, walked %.0f, digest %016llx\n", seats,
                 views, detail, spent / (double)ticks, longest, walked, (unsigned long long)s_digest);
    Soak_ArenaClose(engine);
    return 0;
}
