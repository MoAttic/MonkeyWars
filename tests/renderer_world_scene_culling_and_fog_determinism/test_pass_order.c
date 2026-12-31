/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Opaque, alpha tested, additive and translucent draws keep the order they were submitted in:
 * nothing sorts by depth, neighbours that draw alike share a batch or a pass, and only a change a
 * backend must see starts a new one. */
#include "scene.h"

#include <math.h>

enum { OPAQUE, MASKED, ADDITIVE, TRANSLUCENT, KINDS };

static const uint32_t corners[3] = {0, 1, 2};
static const uint8_t texel[4] = {1, 2, 3, 255};
static const R_Texture table[1] = {{1, 1, texel, 0}};
static const R_Material surface = {.texture_index = 0};
static const R_Batch whole = {.index_count = 3};

/* A triangle at one depth with the draw state of a kind. */
typedef struct Draw {
    R_Vertex vertices[3];
    R_DrawState state;
    R_Pass pass;
} Draw;

static R_DrawState kind_state(int kind) {
    R_Material material = surface;
    material.alpha_mode = kind == MASKED        ? R_ALPHA_MASK
                          : kind == TRANSLUCENT ? R_ALPHA_BLEND
                                                : R_ALPHA_OPAQUE;
    material.alpha_cutoff = kind == MASKED ? 0.5f : 0.0f;
    R_DrawState state = R_DrawStateFromMaterial(&material);
    if (kind == ADDITIVE) {
        state.blend_mode = R_BLEND_ADDITIVE;
        state.depth_write = false;
    }
    return state;
}

static void draw_init(Draw *draw, int kind, float depth) {
    *draw = (Draw){.vertices = {{{0, 0, depth}, {1, 1, 1, 1}, {0, 0}},
                                {{1, 0, depth}, {1, 1, 1, 1}, {1, 0}},
                                {{0, 1, depth}, {1, 1, 1, 1}, {0, 1}}},
                   .state = kind_state(kind)};
    R_PassInit(&draw->pass);
    draw->pass.has_mesh = true;
    draw->pass.mesh = (R_Mesh){.vertices = draw->vertices,
                               .vertex_count = 3,
                               .indices = corners,
                               .index_count = 3,
                               .textures = table,
                               .texture_count = 1,
                               .materials = &surface,
                               .material_count = 1,
                               .batches = &whole,
                               .batch_count = 1};
    draw->pass.draw_states = &draw->state;
    draw->pass.draw_state_count = 1;
}

static void test_material_states(void) {
    const R_DrawState opaque = kind_state(OPAQUE), masked = kind_state(MASKED),
                      glass = kind_state(TRANSLUCENT), glow = kind_state(ADDITIVE);
    Test_Check(opaque.depth_test && opaque.depth_write && opaque.blend_mode == R_BLEND_NONE &&
                   opaque.alpha_compare == R_ALPHA_COMPARE_NONE,
               "opaque tests and writes depth");
    Test_Check(masked.depth_write && masked.alpha_compare == R_ALPHA_COMPARE_THRESHOLD &&
                   masked.alpha_cutoff == 0.5f,
               "alpha tested writes depth and compares alpha");
    Test_Check(glass.depth_test && !glass.depth_write && glass.blend_mode == R_BLEND_ALPHA,
               "translucent tests depth and does not write it");
    Test_Check(glow.depth_test && !glow.depth_write && glow.blend_mode == R_BLEND_ADDITIVE,
               "additive tests depth and does not write it");
}

/* The kinds and depths of a mixed frame, far and near interleaved so that any sort would show. */
static void test_mixed_order(void) {
    static const int kinds[] = {OPAQUE, TRANSLUCENT, TRANSLUCENT, ADDITIVE, OPAQUE,
                                MASKED, ADDITIVE,    TRANSLUCENT, OPAQUE,   OPAQUE};
    static const float depths[] = {0.9f, 0.1f, 0.8f, 0.2f, 0.7f, 0.3f, 0.6f, 0.4f, 0.5f, 0.05f};
    enum { COUNT = sizeof kinds / sizeof *kinds, BATCHES = 8 };
    static Draw draws[COUNT];
    uint64_t first_digest = 0;
    for (int round = 0; round < 2; ++round) {
        R_CommandList list = {0};
        for (int i = 0; i < COUNT; ++i) {
            draw_init(&draws[i], kinds[i], depths[i]);
            Test_Check(R_SubmitPass(&list, &draws[i].pass), "a draw is submitted");
        }
        Test_Check(R_Validate(&list) && list.pass_count == 1,
                   "draws of one camera and depth test are one pass");
        const R_Pass *pass = &list.passes[0];
        Test_Check(pass->mesh.batch_count == BATCHES,
                   "only unlike neighbours start a batch: two pairs merge");
        for (int i = 0; i < COUNT; ++i)
            Test_Check(pass->mesh.vertices[pass->mesh.indices[(size_t)i * 3u]].position[2] ==
                           depths[i],
                       "triangles keep their submission order whatever their depth");
        static const int batch_kind[BATCHES] = {OPAQUE, TRANSLUCENT, ADDITIVE,    OPAQUE,
                                                MASKED, ADDITIVE,    TRANSLUCENT, OPAQUE};
        static const uint32_t batch_triangles[BATCHES] = {1, 2, 1, 1, 1, 1, 1, 2};
        uint32_t cursor = 0;
        for (size_t b = 0; b < BATCHES; ++b) {
            const R_DrawState want = kind_state(batch_kind[b]);
            Test_Check(pass->mesh.batches[b].first_index == cursor &&
                           pass->mesh.batches[b].index_count == batch_triangles[b] * 3u &&
                           R_DrawStateEqual(scene_batch_state(pass, b), &want),
                       "each batch is one run of one state");
            cursor += pass->mesh.batches[b].index_count;
        }
        const uint64_t digest = digest_list(&list);
        Test_Check(round == 0 || digest == first_digest, "the same submissions give the same list");
        first_digest = digest;
        R_Free(&list);
    }
}

/* A change of depth write or depth test splits a batch and never the pass. */
static void test_depth_toggles(void) {
    static Draw draws[4];
    R_CommandList list = {0};
    for (int i = 0; i < 4; ++i)
        draw_init(&draws[i], OPAQUE, 0.1f * (float)(i + 1));
    draws[1].state.depth_write = false;
    draws[2].state.depth_test = false;
    for (int i = 0; i < 4; ++i)
        Test_Check(R_SubmitPass(&list, &draws[i].pass), "a toggled draw is submitted");
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 4,
               "depth write and depth test split batches and not passes");
    Test_Check(!scene_batch_state(&list.passes[0], 1)->depth_write &&
                   !scene_batch_state(&list.passes[0], 2)->depth_test &&
                   scene_batch_state(&list.passes[0], 3)->depth_test,
               "each batch keeps its depth use");
    R_Free(&list);
}

/* The same kinds through the model, ribbon and sky draws of the renderer. */
static void test_world_draws(void) {
    const Scene scene = scene_open(R_FOG_LEVEL_LINEAR);
    const FrameInput in = {640, 480, 60, 1, false};
    R_FramePacket packet = {0};
    scene_record(&scene, &in);
    scene_end(&packet);
    Test_Check(packet.list.pass_count == 4, "sky with world, moving actor, HUD and overlay");
    const R_Pass *world = &packet.list.passes[0];
    Test_Check(!scene_batch_state(world, 0)->depth_test &&
                   !scene_batch_state(world, 0)->depth_write,
               "the sky neither tests nor writes depth");
    /* Flat and textured parts of the opaque, alpha tested and translucent models and the ribbon. */
    enum { WORLD_BATCHES = 5 }; /* the three flat opaque parts are one batch */
    Test_Check(world->mesh.batch_count == WORLD_BATCHES + 1,
               "the sky, then the opaque parts by kind, then what blends");
    static const uint32_t blends[WORLD_BATCHES] = {R_BLEND_NONE, R_BLEND_NONE, R_BLEND_NONE, R_BLEND_ALPHA,
                                                   R_BLEND_ADDITIVE};
    const R_Pass *actor = &packet.list.passes[1];
    Test_Check(actor->moves && actor->mesh.batch_count == 1 && scene_batch_state(actor, 0)->blend_mode == R_BLEND_NONE &&
                   scene_batch_state(actor, 0)->depth_test,
               "the actor follows the world as a pass of its own");
    for (size_t b = 0; b < WORLD_BATCHES; ++b)
        Test_Check(scene_batch_state(world, b + 1)->blend_mode == blends[b] &&
                       scene_batch_state(world, b + 1)->depth_test,
                   "blended batches keep their submission order behind the opaque ones");
    Test_Check(scene_batch_state(world, 3)->alpha_compare == R_ALPHA_COMPARE_THRESHOLD,
               "the alpha tested part keeps its compare");
    Test_Check(!scene_batch_state(world, 5)->depth_write, "the additive draw writes no depth");
    R_FramePacketFree(&packet);
    scene_shutdown();
}

int main(void) {
    test_material_states();
    test_mixed_order();
    test_depth_toggles();
    test_world_draws();
    return 0;
}
