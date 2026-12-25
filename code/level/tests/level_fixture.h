/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one arena of the code/level tests, made in code: yard of an invented pack. A floor of
 * 20 by 20 metres at height 0 in cells of 2 metres, a pool of 4 by 4 metres with its bed at -3 and
 * its water at -0.5, a ledge at height 3 with one lift up and one drop back, a pit with its floor
 * at -8 under a kill box, 8 starts and 3 items. level_fixture_init fills the loaded form.
 * level_fixture_mount writes the files a builder reads through the VFS: spawns.json, lights.json,
 * atmosphere.json and levels/0000/collision.bin, whose first region record is the default one. A
 * test is built with _GNU_SOURCE and checks with CHECK.
 */
#ifndef LEVEL_FIXTURE_H
#define LEVEL_FIXTURE_H

#include <stdint.h>
#include <string.h>

#include "../../assets/tests/pack_fixture.h"
#include "level/level_build.h"
#include "renderer/r_model.h"

enum { FIXTURE_VERTS = 512, FIXTURE_TRIS = 512, FIXTURE_LIFT_VERTS = 8, FIXTURE_LIFT_TRIS = 12 };
enum { FIXTURE_GROUND, FIXTURE_WATER };

#define FIXTURE_DIRECTORY "levels/fixture/yard"

/* The pit's kill box is low (-6, -12, 2) to high (-2, -6, 6). The lift rests with its deck top at
 * 0.2 and rises to 3. */
[[maybe_unused]] static const char fixture_spawns[] =
    "{\"schema\":\"motech.spawns/"
    "1\",\"bounds\":{\"low\":[-10,-12,-10],\"high\":[10,6,10]},\"starts\":["
    "{\"position\":[-8,0,8],\"yaw\":0},{\"position\":[0,0,8],\"yaw\":0},{\"position\":[8,0,8],"
    "\"yaw\":0},"
    "{\"position\":[-8,0,0],\"yaw\":90},{\"position\":[8,0,0],\"yaw\":270},{\"position\":[0,0,-8],"
    "\"yaw\":180},"
    "{\"position\":[8,0,-8],\"yaw\":180},{\"position\":[0,0,0],\"yaw\":180}],\"items\":["
    "{\"kind\":\"health\",\"position\":[-8,3,-8],\"seconds\":20},"
    "{\"kind\":\"ammo\",\"position\":[8,0,4],\"seconds\":30},"
    "{\"kind\":\"weapon\",\"position\":[0,0,-4],\"seconds\":40}],"
    "\"kill\":[{\"low\":[-6,-12,2],\"high\":[-2,-6,6]}]}";

[[maybe_unused]] static const char fixture_lights[] =
    "{\"schema\":\"motech.lights/1\","
    "\"authentic\":{\"ambient\":[0.2,0.4,0.6],\"lights\":[{\"type\":\"directional\",\"color\":[1,1,"
    "1],\"intensity\":1,"
    "\"shadow\":true,\"direction\":[0,-1,0]}]},"
    "\"dynamic\":{\"ambient\":[0.5,0.5,0.5],\"lights\":[]}}";

[[maybe_unused]] static const char fixture_atmosphere[] =
    "{\"schema\":\"motech.atmosphere/1\",\"fog\":{\"color\":[0.1,0.2,0.3],\"near\":10,\"far\":60},"
    "\"underwater\":{\"color\":[0,0.2,0.4],\"near\":0,\"far\":15},"
    "\"sky\":{\"top\":[0,0,1],\"horizon\":[1,0,0]},\"sampling\":\"bilinear\"}";

typedef struct LevelFixture {
    Pack_Arena arena;
    Pack_ArenaFile file;
    R_Rig rig;
    Pack_Surface surfaces[2];
    float verts[FIXTURE_VERTS][3];
    uint32_t tris[FIXTURE_TRIS][3];
    uint16_t surface[FIXTURE_TRIS];
    uint8_t bytes[16 + FIXTURE_VERTS * 12 + FIXTURE_TRIS * 14];
    Pack_Lift lift;
    float lift_verts[FIXTURE_LIFT_VERTS][3];
    uint32_t lift_tris[FIXTURE_LIFT_TRIS][3];
    uint16_t lift_surface[FIXTURE_LIFT_TRIS];
    uint8_t lift_bytes[16 + FIXTURE_LIFT_VERTS * 12 + FIXTURE_LIFT_TRIS * 14];
    Pack_Model models[2];
    Pack_ModelPart parts[2];
    R_MaterialDef materials[2];
    Pack_SceneNode nodes[2];
} LevelFixture;

/** The index of a vertex of a mesh, added when it is new so that neighbours share their edges. */
[[maybe_unused]] static uint32_t level_fixture_vertex(Pack_CollisionMesh *mesh, const float at[3]) {
    for (uint32_t i = 0; i < mesh->vert_count; ++i)
        if (mesh->verts[i][0] == at[0] && mesh->verts[i][1] == at[1] && mesh->verts[i][2] == at[2])
            return i;
    memcpy(mesh->verts[mesh->vert_count], at, sizeof mesh->verts[0]);
    return mesh->vert_count++;
}

/** Adds two triangles for four corners that run counterclockwise seen from the front. */
[[maybe_unused]] static void level_fixture_quad(Pack_CollisionMesh *mesh, const float corners[4][3],
                                                uint16_t surface) {
    uint32_t at[4];
    for (int i = 0; i < 4; ++i)
        at[i] = level_fixture_vertex(mesh, corners[i]);
    for (int i = 0; i < 2; ++i) {
        uint32_t *tri = mesh->tris[mesh->tri_count];
        tri[0] = at[0];
        tri[1] = at[i + 1];
        tri[2] = at[i + 2];
        mesh->surface[mesh->tri_count++] = surface;
    }
}

/** A floor seen from above. */
[[maybe_unused]] static void level_fixture_floor(Pack_CollisionMesh *mesh, float x0, float z0,
                                                 float x1, float z1, float y, uint16_t surface) {
    const float corners[4][3] = {{x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0}};
    level_fixture_quad(mesh, corners, surface);
}

/** A wall on the line from (x0, z0) to (x1, z1) from low to high, its front on the left of that
 * line seen from above. */
[[maybe_unused]] static void level_fixture_wall(Pack_CollisionMesh *mesh, float x0, float z0,
                                                float x1, float z1, float low, float high,
                                                uint16_t surface) {
    const float corners[4][3] = {{x0, low, z0}, {x1, low, z1}, {x1, high, z1}, {x0, high, z0}};
    level_fixture_quad(mesh, corners, surface);
}

/** The floor and the four walls of a hole, its walls facing inward. */
[[maybe_unused]] static void level_fixture_hole(Pack_CollisionMesh *mesh, float x0, float z0,
                                                float x1, float z1, float bed, uint16_t surface) {
    level_fixture_floor(mesh, x0, z0, x1, z1, bed, surface);
    level_fixture_wall(mesh, x0, z1, x0, z0, bed, 0, surface);
    level_fixture_wall(mesh, x1, z0, x1, z1, bed, 0, surface);
    level_fixture_wall(mesh, x0, z0, x1, z0, bed, 0, surface);
    level_fixture_wall(mesh, x1, z1, x0, z1, bed, 0, surface);
}

/** Writes the MTLM bytes of a mesh into out and points the mesh at them. */
[[maybe_unused]] static void level_fixture_mtlm(Pack_CollisionMesh *mesh, uint8_t *out) {
    const uint32_t head[3] = {1, mesh->vert_count, mesh->tri_count};
    size_t at = 0;
    memcpy(out, (const char[4]){'M', 'T', 'L', 'M'}, 4);
    at += 4;
    memcpy(out + at, head, sizeof head);
    at += sizeof head;
    memcpy(out + at, mesh->verts, mesh->vert_count * sizeof mesh->verts[0]);
    at += mesh->vert_count * sizeof mesh->verts[0];
    memcpy(out + at, mesh->tris, mesh->tri_count * sizeof mesh->tris[0]);
    at += mesh->tri_count * sizeof mesh->tris[0];
    memcpy(out + at, mesh->surface, mesh->tri_count * sizeof mesh->surface[0]);
    at += mesh->tri_count * sizeof mesh->surface[0];
    mesh->bytes = out;
    mesh->size = at;
}

/** One scene node with a model of one part, placed where its box says. */
[[maybe_unused]] static void level_fixture_node(LevelFixture *f, int i, const char *name,
                                                const float low[3], const float high[3]) {
    Pack_SceneNode *node = &f->nodes[i];
    node->model = (uint32_t)i;
    node->matrix[0] = node->matrix[5] = node->matrix[10] = node->matrix[15] = 1.0f;
    memcpy(node->low, low, sizeof node->low);
    memcpy(node->high, high, sizeof node->high);
    node->variation = R_VARIATION_CYCLE;
    memcpy(node->name, name, strlen(name) + 1);
    f->materials[i].prim[0] = f->materials[i].prim[1] = f->materials[i].prim[2] =
        f->materials[i].prim[3] = 255;
    f->models[i] = (Pack_Model){
        .parts = &f->parts[i], .part_count = 1, .materials = &f->materials[i], .material_count = 1};
}

/**
 * Fills the loaded form of the arena. The fixture points into itself, so it stays where it was
 * filled.
 * @param f The fixture.
 */
[[maybe_unused]] static void level_fixture_init(LevelFixture *f) {
    memset(f, 0, sizeof *f);
    f->arena = (Pack_Arena){.level = PACK_LEVEL_FIRST,
                            .pack = "fixture",
                            .id = "yard",
                            .name = "fixture:yard",
                            .title = "Yard",
                            .directory = FIXTURE_DIRECTORY};
    f->surfaces[FIXTURE_GROUND] = (Pack_Surface){.solid = true};
    f->surfaces[FIXTURE_WATER] = (Pack_Surface){.solid = true, .wet = true, .water_y = -0.5f};

    Pack_CollisionMesh *mesh = &f->file.solid;
    *mesh = (Pack_CollisionMesh){.verts = f->verts, .tris = f->tris, .surface = f->surface};
    for (int i = 0; i < 10; ++i)
        for (int j = 0; j < 10; ++j) {
            const float x = -10.0f + 2.0f * (float)i, z = -10.0f + 2.0f * (float)j;
            const bool pool = x >= 2 && x < 6 && z >= 2 && z < 6;
            const bool pit = x >= -6 && x < -2 && z >= 2 && z < 6;
            if (!pool && !pit)
                level_fixture_floor(mesh, x, z, x + 2, z + 2, 0, FIXTURE_GROUND);
        }
    level_fixture_hole(mesh, 2, 2, 6, 6, -3, FIXTURE_WATER);
    level_fixture_hole(mesh, -6, 2, -2, 6, -8, FIXTURE_GROUND);
    level_fixture_floor(mesh, -10, -10, -6, -6, 3, FIXTURE_GROUND);
    level_fixture_wall(mesh, -6, -6, -6, -10, 0, 3, FIXTURE_GROUND);
    level_fixture_wall(mesh, -10, -6, -6, -6, 0, 3, FIXTURE_GROUND);
    level_fixture_mtlm(mesh, f->bytes);

    Pack_CollisionMesh *deck = &f->lift.mesh;
    *deck = (Pack_CollisionMesh){
        .verts = f->lift_verts, .tris = f->lift_tris, .surface = f->lift_surface};
    level_fixture_floor(deck, -6, -9, -4, -7, 0.2f, FIXTURE_GROUND);
    level_fixture_wall(deck, -6, -9, -4, -9, 0, 0.2f, FIXTURE_GROUND);
    level_fixture_wall(deck, -4, -7, -6, -7, 0, 0.2f, FIXTURE_GROUND);
    level_fixture_wall(deck, -6, -7, -6, -9, 0, 0.2f, FIXTURE_GROUND);
    level_fixture_wall(deck, -4, -9, -4, -7, 0, 0.2f, FIXTURE_GROUND);
    const float under[4][3] = {{-6, 0, -9}, {-4, 0, -9}, {-4, 0, -7}, {-6, 0, -7}};
    level_fixture_quad(deck, under, FIXTURE_GROUND);
    level_fixture_mtlm(deck, f->lift_bytes);
    f->lift.node = 1;
    const float stops[2][3] = {{-5, 0.2f, -8}, {-5, 3, -8}};
    memcpy(f->lift.stops, stops, sizeof stops);
    f->lift.speed = 1.0f;
    f->lift.rest[0] = f->lift.rest[1] = 2.0f;

    level_fixture_node(f, 0, "floor", (const float[3]){-10, -8, -10}, (const float[3]){10, 3, 10});
    level_fixture_node(f, 1, "lift0", (const float[3]){-6, 0, -9}, (const float[3]){-4, 0.2f, -7});
    f->file.surfaces = f->surfaces;
    f->file.surface_count = 2;
    f->file.lifts = &f->lift;
    f->file.lift_count = 1;
    f->file.scene =
        (Pack_Scene){.models = f->models, .model_count = 2, .nodes = f->nodes, .node_count = 2};

    f->rig = (R_Rig){.ambient = {0.5f, 0.5f, 0.5f},
                     .fog_color = {0.1f, 0.2f, 0.3f},
                     .fog_near = 500,
                     .fog_far = 3000,
                     .underwater = true,
                     .underwater_color = {0, 0.2f, 0.4f},
                     .underwater_far = 750};
}

/**
 * Writes the base collision section whose first region record is the default one: a directory of
 * four plane leaves, one record of 100 bytes and no vertex, triangle or block.
 * @param out Receives the section.
 * @return Its bytes.
 */
[[maybe_unused]] static size_t level_fixture_base_collision(uint8_t out[176]) {
    static const uint32_t row[4] = {100, 16, 20, 20};
    uint8_t record[100] = {0};
    const uint8_t colors[8] = {0, 0, 0, 255, 0, 42, 190, 127};
    const float far = 2816, view = 75, wet_far = 1536, wet_view = 47.5f, one = 1;
    memcpy(record, colors, sizeof colors);
    memcpy(record + 0x10, &far, 4);
    memcpy(record + 0x14, &view, 4);
    memcpy(record + 0x18, &wet_far, 4);
    memcpy(record + 0x1C, &wet_view, 4);
    memcpy(record + 0x24, &one, 4);
    memset(out, 0, 176);
    /* The head is 24 bytes, the record leaf 112 with its padding and each empty leaf 8. */
    const uint32_t head[6] = {4, 24, 136, 144, 152, 160};
    memcpy(out, head, sizeof head);
    for (int i = 0; i < 4; ++i) {
        const uint32_t leaf[2] = {row[i], i == 0 ? 1u : 0u};
        memcpy(out + head[1 + i], leaf, sizeof leaf);
    }
    memcpy(out + 32, record, sizeof record); /* one row, so its byte planes are the row itself */
    return 160;
}

/**
 * Writes the files of the arena into a fresh tree and mounts it.
 * @param root Receives the tree path, given to fx_drop afterwards.
 * @param capacity Size of root.
 * @return The VFS, destroyed by the caller.
 */
[[maybe_unused]] static MoTechVfs *level_fixture_mount(char *root, size_t capacity) {
    uint8_t collision[176];
    const size_t size = level_fixture_base_collision(collision);
    fx_tree(root, capacity);
    fx_write(root, "base", "levels/0000/collision.bin", collision, size);
    fx_write(root, "base", FIXTURE_DIRECTORY "/spawns.json", fixture_spawns,
             sizeof fixture_spawns - 1);
    fx_write(root, "base", FIXTURE_DIRECTORY "/lights.json", fixture_lights,
             sizeof fixture_lights - 1);
    fx_write(root, "base", FIXTURE_DIRECTORY "/atmosphere.json", fixture_atmosphere,
             sizeof fixture_atmosphere - 1);
    return fx_mount(root, nullptr);
}

#endif
