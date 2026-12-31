/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Many models in a frame: batch order, pass joining, texture animation and what a new frame
 * forgets.
 */
#include "harness.h"

#include <math.h>
#include <string.h>

enum { MANY = 64, HEAVY = 1500 };

static R_ModelHandle one_part(const char *const *names, uint32_t count, uint32_t ticks) {
    Rig rig;
    rig_init(&rig, 1);
    if (count)
        rig_images(&rig, 0, names, count, ticks);
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    Test_Check(model != R_MODEL_INVALID, "a one part model registers");
    return model;
}

static void draw_at(R_ModelHandle model, float x, const R_ModelState *s) {
    float world[16];
    translation(world, x, 0.0f, 0.0f);
    Test_Check(R_ModelDrawStatic(model, world, s) == MOTECH_OK, "a model draws");
}

/* The painted byte of the image a batch shows. */
static uint8_t batch_texel(const R_Mesh *mesh, size_t batch) {
    const R_Material *m = &mesh->materials[mesh->batches[batch].material_index];
    Test_Check(m->texture_index < mesh->texture_count, "a batch names a texture of the table");
    return mesh->textures[m->texture_index].rgba8[0];
}

static void test_order_and_joining(bool smp) {
    stage_open(smp);
    Test_Check(image_byte("red") != image_byte("blue"), "the two images differ");
    const R_ModelHandle red = one_part((const char *const[]){"red"}, 1, 0);
    const R_ModelHandle red_too = one_part((const char *const[]){"red"}, 1, 0);
    const R_ModelHandle blue = one_part((const char *const[]){"blue"}, 1, 0);
    const R_ModelState s = state_of(TARGET, TARGET);
    view_at(0, 0.0f, 0.0f);

    frame_open(TARGET, TARGET);
    for (int i = 0; i < MANY; ++i)
        draw_at(i % 2 ? red_too : red, (float)i, &s);
    R_FramePacket packet = frame_close();
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(packet.list.pass_count == 1 && mesh->batch_count == 1 &&
                   mesh->index_count == (size_t)MANY * 3u && mesh->texture_count == 2,
               "models that share an image share one texture and one batch");
    for (size_t i = 0; i < MANY; ++i)
        Test_Check(close_to(mesh->vertices[i * 3u].position[0], (float)i) &&
                       mesh->indices[i * 3u] == i * 3u,
                   "a joined batch keeps the order of submission");
    R_FramePacketFree(&packet);

    for (int grouped = 0; grouped < 2; ++grouped) {
        frame_open(TARGET, TARGET);
        for (int i = 0; i < MANY; ++i)
            draw_at((grouped ? i < MANY / 2 : i % 2 == 0) ? red : blue, (float)i, &s);
        packet = frame_close();
        mesh = &packet.list.passes[0].mesh;
        Test_Check(packet.list.pass_count == 1 && mesh->batch_count == 2u,
                   "opaque models of one image are one batch, whatever was drawn between them");
        for (size_t b = 0; b < mesh->batch_count; ++b)
            Test_Check(batch_texel(mesh, b) == image_byte(b == 0 ? "red" : "blue"),
                       "images stand in the order they were first submitted");
        R_FramePacketFree(&packet);
    }

    /* A second player splits passes and nothing is moved across the split. */
    frame_open(TARGET, TARGET);
    for (int i = 0; i < 6; ++i) {
        view_at(i % 2, (float)(i % 2), 0.0f);
        draw_at(red, (float)i, &s);
    }
    packet = frame_close();
    Test_Check(packet.list.pass_count == 6, "alternating views never join");
    for (size_t i = 0; i < 6; ++i)
        Test_Check(close_to(packet.list.passes[i].mesh.vertices[0].position[0], (float)i) &&
                       close_to(packet.list.passes[i].projection.matrix[12], (float)(i % 2)),
                   "each pass keeps its place and its view");
    R_FramePacketFree(&packet);

    /* A draw without depth is its own batch. An overlay goes last, whatever the order of
     * submission. */
    view_at(0, 0.0f, 0.0f);
    R_ModelState flat = s, over = s;
    flat.zbuffer = false;
    over.overlay = true;
    frame_open(TARGET, TARGET);
    draw_at(red, 0.0f, &over);
    draw_at(red, 1.0f, &s);
    draw_at(red, 2.0f, &flat);
    draw_at(red, 3.0f, &s);
    packet = frame_close();
    Test_Check(packet.list.pass_count == 2 && packet.list.passes[0].mesh.batch_count == 3,
               "depth use splits batches and not passes");
    const R_Pass *world = &packet.list.passes[0], *last = &packet.list.passes[1];
    Test_Check(last->overlay && (last->clear_flags & (uint32_t)R_CLEAR_DEPTH) &&
                   close_to(last->mesh.vertices[0].position[0], 0.0f),
               "the overlay lies over the world on a clear depth");
    for (size_t i = 0; i < 3; ++i)
        Test_Check(
            !world->overlay &&
                close_to(
                    world->mesh.vertices[world->mesh.indices[world->mesh.batches[i].first_index]]
                        .position[0],
                    (float)i + 1.0f),
            "world draws keep their order");
    R_FramePacketFree(&packet);
    stage_close();
}

static void test_texture_animation(void) {
    static const char *const frames[3] = {"walk0", "walk1", "walk2"};
    stage_open(false);
    Test_Check(image_byte(frames[0]) != image_byte(frames[1]) &&
                   image_byte(frames[1]) != image_byte(frames[2]) &&
                   image_byte(frames[0]) != image_byte(frames[2]),
               "the three images differ");
    const R_ModelHandle first = one_part(frames, 3, 4);
    const R_ModelHandle second = one_part(frames, 3, 4);
    const R_ModelHandle slow = one_part(frames, 3, 7);
    view_at(0, 0.0f, 0.0f);
    R_ModelState s = state_of(TARGET, TARGET);
    s.variation = R_VARIATION_CYCLE;
    static const uint32_t clocks[] = {0, 3, 4, 7, 8, 11, 12, 27, 28, UINT32_MAX};
    for (size_t i = 0; i < sizeof clocks / sizeof *clocks; ++i) {
        s.clock = clocks[i];
        frame_open(TARGET, TARGET);
        draw_at(first, 0.0f, &s);
        draw_at(second, 1.0f, &s);
        draw_at(slow, 2.0f, &s);
        R_FramePacket packet = frame_close();
        const R_Mesh *mesh = &packet.list.passes[0].mesh;
        const uint32_t fast_frame = clocks[i] / 4u % 3u, slow_frame = clocks[i] / 7u % 3u;
        Test_Check(mesh->texture_count == 3, "three models register three images once");
        Test_Check(batch_texel(mesh, 0) == image_byte(frames[fast_frame]),
                   "the clock steps the image");
        Test_Check(mesh->batch_count == (fast_frame == slow_frame ? 1u : 2u),
                   "models on one image share a batch and models on two do not");
        Test_Check(batch_texel(mesh, mesh->batch_count - 1u) == image_byte(frames[slow_frame]),
                   "each material steps by its own time");
        R_FramePacketFree(&packet);
    }

    /* A named variation wraps around the images and ignores the clock. */
    frame_open(TARGET, TARGET);
    for (int32_t variation = 0; variation < 7; ++variation) {
        s.variation = variation;
        s.clock = 1000u + (uint32_t)variation * 13u;
        draw_at(first, (float)variation, &s);
    }
    s.variation = INT32_MAX;
    draw_at(first, 7.0f, &s);
    R_FramePacket packet = frame_close();
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->batch_count == 3, "the eight draws are one batch for each of the three images");
    size_t drawn = 0;
    for (size_t b = 0; b < mesh->batch_count; ++b) {
        const R_Batch *batch = &mesh->batches[b];
        Test_Check(batch_texel(mesh, b) == image_byte(frames[b]), "images stand in the order first drawn");
        for (uint32_t i = 0; i < batch->index_count; i += 3u, ++drawn) {
            /* Each model draws one triangle and stands at the place of its variation. */
            const float place = mesh->vertices[mesh->indices[batch->first_index + i]].position[0];
            const uint32_t variation = place < 6.5f ? (uint32_t)lroundf(place) : (uint32_t)INT32_MAX;
            Test_Check(variation % 3u == b, "a named variation is taken modulo the images");
        }
    }
    Test_Check(drawn == 8, "every draw is in one batch");
    R_FramePacketFree(&packet);
    stage_close();
}

static void add_lights(float x, bool viewmodel) {
    R_LightsBeginFrame();
    R_LightsAdd(x, 0.0f, 2.0f, 100.0f, 1.0f, 0.5f, 0.5f, 1.0f, R_LIGHT_ROCKET);
    if (viewmodel)
        R_LightsAdd(0.0f, 0.0f, 3.0f, 100.0f, 0.5f, 1.0f, 0.5f, 1.0f, R_LIGHT_VIEWMODEL);
    R_LightsCommitFrame();
}

static void test_lit_batches(void) {
    stage_open(false);
    const R_ModelHandle model = one_part(nullptr, 0, 0);
    view_at(0, 0.0f, 0.0f);
    const R_ModelState s = state_of(TARGET, TARGET);
    add_lights(0.0f, true);
    frame_open(TARGET, TARGET);
    draw_at(model, 0.0f, &s);
    draw_at(model, 1.0f, &s);
    R_ModelWeaponSet(true);
    draw_at(model, 2.0f, &s);
    R_ModelWeaponSet(false);
    add_lights(900.0f, false); /* mid frame: the open frame keeps the lights it started with */
    draw_at(model, 3.0f, &s);
    R_FramePacket packet = frame_close();
    Test_Check(packet.list.pass_count == 3, "the weapon draw splits the world draws");
    Test_Check(packet.list.passes[0].lit && packet.list.passes[0].mesh.vertex_count == 6 &&
                   !packet.list.passes[0].weapon_pass && packet.list.passes[1].weapon_pass,
               "lit world draws join and the weapon stays apart");
    for (size_t i = 0; i < 3; ++i)
        Test_Check(packet.list.passes[i].lights->light_count == 2 &&
                       packet.list.passes[i].lights->world_light_count == 1 &&
                       close_to(packet.list.passes[i].lights->lights[0].position[0], 0.0f),
                   "every pass of a frame reads one light set");
    R_FramePacketFree(&packet);
    frame_open(TARGET, TARGET);
    draw_at(model, 0.0f, &s);
    packet = frame_close();
    Test_Check(close_to(packet.list.passes[0].lights->lights[0].position[0], 900.0f),
               "the next frame reads the new lights");
    R_FramePacketFree(&packet);
    stage_close();
}

static uint64_t small_frame(R_ModelHandle model) {
    R_ModelState s = state_of(TARGET, TARGET);
    frame_open(TARGET, TARGET);
    draw_at(model, 0.25f, &s);
    s.blend = R_BLEND_ADDITIVE;
    draw_at(model, 0.5f, &s);
    R_FramePacket packet = frame_close();
    const uint64_t digest = packet_digest(&packet);
    R_FramePacketFree(&packet);
    return digest;
}

static void test_frame_isolation(void) {
    stage_open(false);
    const R_ModelHandle model = one_part((const char *const[]){"red"}, 1, 0);
    view_at(0, 0.0f, 0.0f);
    const uint64_t reference = small_frame(model);
    const R_ModelState s = state_of(TARGET, TARGET);
    for (int round = 0; round < 2; ++round) {
        frame_open(TARGET, TARGET);
        for (int i = 0; i < HEAVY; ++i)
            draw_at(model, (float)i, &s);
        R_FramePacket heavy = frame_close();
        Test_Check(heavy.list.pass_count == 1 &&
                       heavy.list.passes[0].mesh.index_count == (size_t)HEAVY * 3u,
                   "a heavy frame holds every draw across many arena blocks");
        Test_Check(
            close_to(heavy.list.passes[0].mesh.vertices[0].position[0], 0.0f) &&
                close_to(heavy.list.passes[0].mesh.vertices[(size_t)(HEAVY - 1) * 3u].position[0],
                         (float)(HEAVY - 1)),
            "no draw overwrites another");
        R_FramePacketFree(&heavy);
        Test_Check(small_frame(model) == reference, "nothing of a heavy frame reaches the next");
    }

    /* A model released inside a frame keeps its draws, its slot waits for the next frame. */
    frame_open(TARGET, TARGET);
    draw_at(model, 1.0f, &s);
    R_ModelRelease(model);
    const R_ModelHandle other = one_part((const char *const[]){"blue"}, 1, 0);
    Test_Check(other != model, "a slot released in this frame is not reused in it");
    draw_at(other, 2.0f, &s);
    R_FramePacket packet = frame_close();
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->batch_count == 2 && batch_texel(mesh, 0) == image_byte("red") &&
                   batch_texel(mesh, 1) == image_byte("blue"),
               "the released model's draw survives to the end of its frame");
    R_FramePacketFree(&packet);
    frame_open(TARGET, TARGET);
    float world[16];
    translation(world, 0.0f, 0.0f, 0.0f);
    Test_Check(R_ModelDrawStatic(model, world, &s) == MOTECH_ERR_NOT_FOUND, "the model is gone");
    packet = frame_close();
    Test_Check(packet.list.pass_count == 0, "an empty frame holds nothing of the last");
    R_FramePacketFree(&packet);
    stage_close();
}

void test_batching(void) {
    test_order_and_joining(false);
    test_order_and_joining(true);
    test_texture_animation();
    test_lit_batches();
    test_frame_isolation();
}
