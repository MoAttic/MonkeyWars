/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Articulated parts: bone chains, part masks, per part tint and light, owner poses and
 * refusals.
 */
#include "harness.h"
#include "test_combiner.h"

#include <math.h>
#include <string.h>

enum { CHAIN = 4 };

/* A quarter turn about z followed by a translation, column major. */
static void quarter_turn(float m[16], float x, float y) {
    translation(m, x, y, 0.0f);
    m[0] = m[5] = 0.0f;
    m[1] = 1.0f;
    m[4] = -1.0f;
}

/* A four bone chain: every bone turns a quarter and sits two units along its parent. */
static void chain_pose(float bones[CHAIN][16]) {
    float local[16];
    quarter_turn(local, 2.0f, 0.0f);
    quarter_turn(bones[0], 10.0f, 0.0f);
    for (int i = 1; i < CHAIN; ++i)
        R_MatrixMultiply(bones[i], bones[i - 1], local);
}

static bool vertex_at(const R_Vertex *v, float x, float y) {
    return close_to(v->position[0], x) && close_to(v->position[1], y);
}

/* Where the three corners of each part of the chain land, worked out by hand. */
static const float chain_want[CHAIN][3][2] = {{{10, 0}, {10, 1}, {9, 0}},
                                              {{10, 2}, {9, 2}, {10, 1}},
                                              {{8, 2}, {8, 1}, {9, 2}},
                                              {{8, 0}, {9, 0}, {8, 1}}};

static void test_hierarchy_and_masks(void) {
    stage_open(false);
    Rig rig;
    rig_init(&rig, CHAIN);
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    Test_Check(model != R_MODEL_INVALID, "the chain registers");
    float bones[CHAIN][16];
    chain_pose(bones);
    view_at(0, 0.0f, 0.0f);
    const R_ModelState s = state_of(TARGET, TARGET);
    for (uint32_t mask = 0; mask < (1u << (uint32_t)CHAIN); ++mask) {
        frame_open(TARGET, TARGET);
        uint32_t shown = 0;
        for (uint32_t part = 0; part < CHAIN; ++part)
            if (mask & (1u << part)) {
                Test_Check(R_ModelDraw(model, part, bones, CHAIN, &s) == MOTECH_OK,
                           "a shown part draws");
                ++shown;
            }
        R_FramePacket packet = frame_close();
        Test_Check(packet.list.pass_count == (shown ? 1u : 0u),
                   "a fully hidden model adds no pass");
        if (shown) {
            const R_Mesh *mesh = &packet.list.passes[0].mesh;
            Test_Check(mesh->vertex_count == (size_t)shown * 3u, "hidden parts add no vertex");
            uint32_t at = 0;
            for (uint32_t part = 0; part < CHAIN; ++part) {
                if (!(mask & (1u << part)))
                    continue;
                for (int k = 0; k < 3; ++k, ++at)
                    Test_Check(vertex_at(&mesh->vertices[at], chain_want[part][k][0],
                                         chain_want[part][k][1]),
                               "a part follows the whole chain above its bone");
            }
        }
        R_FramePacketFree(&packet);
    }
    stage_close();
}

static void test_tint_and_opacity(void) {
    stage_open(false);
    Rig rig;
    rig_init(&rig, CHAIN);
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    float bones[CHAIN][16];
    chain_pose(bones);
    view_at(0, 0.0f, 0.0f);
    frame_open(TARGET, TARGET);
    for (uint32_t part = 0; part < CHAIN; ++part) {
        R_ModelState s = state_of(TARGET, TARGET);
        s.mix = R_MIX_FLAT_LIT;
        s.prim[0] = (uint8_t)(50u * part);
        s.prim[3] = (uint8_t)(255u - 60u * part);
        if (part == 3) {
            s.fill = R_FILL_TINT_FADE;
            memcpy(s.env, (const uint8_t[4]){0, 0, 255, 255}, sizeof s.env);
        }
        Test_Check(R_ModelDraw(model, part, bones, CHAIN, &s) == MOTECH_OK, "a tinted part draws");
    }
    R_FramePacket packet = frame_close();
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count == CHAIN,
               "every tint keeps its own batch in one pass");
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (uint32_t part = 0; part < CHAIN; ++part) {
        float out[4];
        combiner_color(&packet.list.passes[0].draw_states[part], white, white, out);
        const float red = part == 3 ? 0.0f : (float)(50u * part) / 255.0f;
        const float alpha = (float)(255u - 60u * part) / 255.0f;
        /* A tint fade takes the prim alpha a second time. */
        Test_Check(close_to(out[0], red) && close_to(out[2], 1.0f) &&
                       close_to(out[3], part == 3 ? alpha * alpha : alpha),
                   "each part shows its own tint and opacity");
    }
    R_FramePacketFree(&packet);
    stage_close();
}

static void test_part_lighting(void) {
    stage_open(false);
    Rig rig;
    rig_init(&rig, 3);
    uint32_t slots[9];
    for (int i = 0; i < 9; ++i)
        slots[i] = i >= 3 && i < 6 ? (uint32_t)(i - 3) : PACK_LIT_NONE;
    float authored[9][3] = {{0}};
    for (int i = 0; i < 6; ++i)
        authored[i][2] = 1.0f;
    rig.model.lit_slots = slots;
    rig.model.lit_count = 3;
    rig.model.normals = authored;
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    Test_Check(model != R_MODEL_INVALID, "a model with lit slots registers");
    float bones[3][16];
    for (int i = 0; i < 3; ++i)
        translation(bones[i], 0.0f, 0.0f, 0.0f);
    view_at(0, 0.0f, 0.0f);
    const uint8_t computed[3][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
    R_ModelState s = state_of(TARGET, TARGET);
    s.lights = (R_LightState){.enabled = true,
                              .ambient = {0.25f, 0.25f, 0.25f},
                              .diffuse_color = {0.5f, 0.5f, 0.5f},
                              .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    s.vertex_light = computed;
    frame_open(TARGET, TARGET);
    s.vertex_light_count = 2;
    Test_Check(R_ModelDraw(model, 1, bones, 3, &s) == MOTECH_ERR_INVALID &&
                   R_ModelDrawStatic(model, bones[0], &s) == MOTECH_ERR_INVALID,
               "a vertex light that does not cover the model is refused");
    s.vertex_light_count = 3;
    for (uint32_t part = 0; part < 3; ++part)
        Test_Check(R_ModelDraw(model, part, bones, 3, &s) == MOTECH_OK, "a lit part draws");
    R_FramePacket packet = frame_close();
    Test_Check(packet.list.pass_count == 1, "the three parts share a pass");
    const R_Vertex *v = packet.list.passes[0].mesh.vertices;
    Test_Check(close_to(v[0].color[0], 0.75f) && close_to(v[2].color[2], 0.75f),
               "an authored part takes the light state");
    for (int k = 0; k < 3; ++k)
        for (int c = 0; c < 3; ++c)
            Test_Check(close_to(v[3 + k].color[c], k == c ? 1.0f : 0.0f),
                       "a game lit vertex takes its own computed light");
    Test_Check(close_to(v[6].color[0], 0.25f) && close_to(v[8].color[2], 0.25f),
               "a part with no normal takes the ambient light alone");
    R_FramePacketFree(&packet);
    stage_close();
}

static void publish(uint64_t owner, uint32_t kind, uint32_t bones, float x) {
    R_InterpGlobalBeginTick();
    for (uint32_t bone = 0; bone < bones; ++bone) {
        float pose[16];
        translation(pose, x, (float)bone * 3.0f, 0.0f);
        R_InterpGlobalRecord(owner, kind, bone, 1, 0, pose, R_INTERP_FLAG_NONE);
    }
}

static void test_owner_poses(void) {
    stage_open(false);
    Rig rig;
    rig_init(&rig, CHAIN);
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    float bones[CHAIN][16];
    chain_pose(bones);
    view_at(0, 0.0f, 0.0f);
    publish(7, R_INTERP_ACTOR_BONE, CHAIN - 1, 1.0f);
    publish(7, R_INTERP_ACTOR_BONE, CHAIN - 1, 2.0f);
    R_ModelState s = state_of(TARGET, TARGET);
    s.owner = 7;
    frame_open(TARGET, TARGET);
    for (uint32_t part = 0; part < CHAIN - 1; ++part)
        Test_Check(R_ModelDraw(model, part, bones, CHAIN, &s) == MOTECH_OK, "a posed part draws");
    Test_Check(R_ModelDraw(model, CHAIN - 1, bones, CHAIN, &s) == MOTECH_ERR_NOT_FOUND,
               "a part whose bone was never published is refused");
    Test_Check(R_ModelDrawStatic(model, bones[0], &s) == MOTECH_ERR_NOT_FOUND,
               "a static draw reads its own kind of pose, not the bones");
    R_FramePacket packet = frame_close();
    /* Every part moved since the tick before, so each is a pass of its own that a picture can move. */
    Test_Check(packet.list.pass_count == CHAIN - 1, "a refused part leaves nothing in the frame");
    for (size_t part = 0; part < CHAIN - 1; ++part)
        Test_Check(packet.list.passes[part].moves && packet.list.passes[part].mesh.vertex_count == 3u &&
                       vertex_at(&packet.list.passes[part].mesh.vertices[0], 2.0f, (float)part * 3.0f),
                   "each bone stands at its newest tick");
    R_FramePacketFree(&packet);

    publish(8, R_INTERP_SIMPLE, 1, 4.0f);
    publish(8, R_INTERP_SIMPLE, 1, 6.0f);
    s.owner = 8;
    frame_open(TARGET, TARGET);
    Test_Check(R_ModelDrawStatic(model, bones[0], &s) == MOTECH_OK, "a posed static model draws");
    packet = frame_close();
    Test_Check(packet.list.pass_count == CHAIN, "a pass for each moving part");
    for (uint32_t part = 0; part < CHAIN; ++part)
        Test_Check(vertex_at(&packet.list.passes[part].mesh.vertices[0], 6.0f, 0.0f),
                   "a static draw places every part by the one pose");
    R_FramePacketFree(&packet);
    stage_close();
}

/* Each entry breaks one thing of a good rig. */
static void break_rig(Rig *rig, uint16_t vbones[9], uint32_t slots[9], int which) {
    switch (which) {
    case 0:
        rig->model.vertex_count = 0;
        break;
    case 1:
        rig->model.index_count = 0;
        break;
    case 2:
        rig->model.part_count = 0;
        break;
    case 3:
        rig->model.material_count = 0;
        break;
    case 4:
        rig->model.vertices = nullptr;
        break;
    case 5:
        rig->parts[1].index_count = 0;
        break;
    case 6:
        rig->parts[1].index_count = 2;
        break;
    case 7:
        rig->parts[2].first_index = UINT32_MAX;
        break;
    case 8:
        rig->parts[2].material = 3;
        break;
    case 9:
        rig->parts[2].bone = 3;
        break;
    case 10:
        rig->vertices[4].position[1] = NAN;
        break;
    case 11:
        rig->vertices[8].color[3] = INFINITY;
        break;
    case 12:
        vbones[8] = 3;
        rig->model.vertex_bones = vbones;
        break;
    case 13:
        rig->model.vertex_bones = vbones;
        rig->model.bone_count = 0;
        break;
    case 14:
        slots[0] = 1;
        rig->model.lit_slots = slots;
        rig->model.lit_count = 1;
        break;
    case 15:
        rig->materials[2].alpha_cutoff = 2.0f;
        break;
    case 16:
        rig->materials[2].wrap_u = R_WRAP_MIRROR + 1;
        break;
    case 17:
        rig->materials[2].cull_mode = R_CULL_BACK + 1;
        break;
    case 18:
        rig->materials[0].image_count = 1;
        break;
    case 19:
        rig->paths[0][0][0] = '\0';
        break;
    default:
        memset(rig->paths[0][0], 'a', PACK_IMAGE_PATH_BYTES);
        break;
    }
}

static void test_refusals(void) {
    stage_open(false);
    for (int which = 0; which <= 20; ++which) {
        Rig rig;
        rig_init(&rig, 3);
        if (which >= 19)
            rig_images(&rig, 0, (const char *const[]){"skin"}, 1, 0);
        uint16_t vbones[9] = {0};
        uint32_t slots[9] = {0};
        break_rig(&rig, vbones, slots, which);
        Test_Check(R_ModelRegister(&rig.model) == R_MODEL_INVALID, "a broken model is refused");
    }
    Rig rig;
    rig_init(&rig, 3);
    const R_ModelHandle model = R_ModelRegister(&rig.model);
    Test_Check(model == 1u, "refused models take no slot");
    float bones[3][16];
    for (int i = 0; i < 3; ++i)
        translation(bones[i], 0.0f, 0.0f, 0.0f);
    const R_ModelState s = state_of(TARGET, TARGET);
    view_at(0, 0.0f, 0.0f);
    frame_open(TARGET, TARGET);
    Test_Check(R_ModelDraw(model, 0, bones, 0, &s) == MOTECH_ERR_INVALID, "no bone is too few");
    Test_Check(R_ModelDraw(model + 1u, 0, bones, 3, &s) == MOTECH_ERR_NOT_FOUND &&
                   R_ModelDrawStatic(UINT32_MAX, bones[0], &s) == MOTECH_ERR_NOT_FOUND,
               "a handle past the table is refused");
    R_FramePacket packet = frame_close();
    Test_Check(packet.list.pass_count == 0, "refusals leave the frame empty");
    R_FramePacketFree(&packet);
    stage_close();
}

/* Fails each allocation of a registration in turn: it is refused whole or it succeeds. */
static void test_register_without_memory(void) {
    stage_open(false);
    Rig rig;
    rig_init(&rig, 3);
    rig_images(&rig, 1, (const char *const[]){"a", "b", "c"}, 3, 2);
    rig.parts[0].flags = PACK_PART_CPU_LIT;
    uint16_t vbones[9] = {0, 1, 2, 1, 1, 1, 2, 2, 2};
    rig.model.vertex_bones = vbones;
    bool fired = true;
    uint32_t skip = 0;
    for (; fired && skip < 200; ++skip) {
        fault_arm(skip);
        const R_ModelHandle model = R_ModelRegister(&rig.model);
        fired = fault_fired();
        Test_Check(fired || model != R_MODEL_INVALID, "with memory the model registers");
        R_ModelRelease(model);
        frame_open(TARGET, TARGET);
        R_FramePacket packet = frame_close();
        R_FramePacketFree(&packet);
    }
    Test_Check(!fired && skip > 20, "every allocation of a registration was failed once");
    stage_close();
}

/* Fails each allocation of a frame's first draw in turn: the draw is refused whole or is complete.
 */
static void test_draw_without_memory(void) {
    bool fired = true;
    uint32_t skip = 0;
    for (; fired && skip < 100; ++skip) {
        stage_open(false);
        Rig rig;
        rig_init(&rig, 3);
        rig_images(&rig, 0, (const char *const[]){"skin"}, 1, 0);
        uint16_t vbones[9] = {0, 1, 2, 0, 1, 2, 0, 1, 2};
        rig.model.vertex_bones = vbones;
        const R_ModelHandle model = R_ModelRegister(&rig.model);
        Test_Check(model != R_MODEL_INVALID, "the model registers");
        float bones[3][16];
        for (int i = 0; i < 3; ++i)
            translation(bones[i], (float)i, 0.0f, 0.0f);
        view_at(0, 0.0f, 0.0f);
        R_LightsBeginFrame();
        R_LightsAdd(0.0f, 0.0f, 2.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_ROCKET);
        R_LightsCommitFrame();
        const R_ModelState s = state_of(TARGET, TARGET);
        frame_open(TARGET, TARGET);
        fault_arm(skip);
        const int status = R_ModelDraw(model, 0, bones, 3, &s);
        fired = fault_fired();
        Test_Check(fired || status == MOTECH_OK, "with memory the draw is taken");
        const int again = R_ModelDraw(model, 1, bones, 3, &s);
        Test_Check(again == MOTECH_OK, "the draw after a failed one is taken");
        R_FramePacket packet = frame_close();
        Test_Check(packet.list.pass_count == 1 &&
                       packet.list.passes[0].mesh.index_count == (status == MOTECH_OK ? 6u : 3u),
                   "a refused draw leaves nothing behind");
        R_FramePacketFree(&packet);
        stage_close();
    }
    Test_Check(!fired && skip > 3, "every allocation of a draw was failed once");
}

void test_rigging(void) {
    test_hierarchy_and_masks();
    test_tint_and_opacity();
    test_part_lighting();
    test_owner_poses();
    test_refusals();
    test_register_without_memory();
    test_draw_without_memory();
}
