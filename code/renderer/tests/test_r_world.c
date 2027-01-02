/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Focused test of the static level (r_world.h) on the real renderer plugin, with a fake platform.
 */
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "renderer/r_world.h"
#include "test_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TARGET = 64, VIEWS = 65 };

static uint32_t size_w = TARGET, size_h = TARGET;

static bool fake_set_render_size(uint32_t w, uint32_t h) {
    size_w = w;
    size_h = h;
    return true;
}
static bool fake_render_target_size(uint32_t *w, uint32_t *h) {
    *w = size_w;
    *h = size_h;
    return true;
}
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) {
    *rgb = calloc((size_t)size_w * size_h, 3u);
    *w = size_w;
    *h = size_h;
    return *rgb != nullptr;
}
static void fake_free_capture(unsigned char *rgb) { free(rgb); }

/* True when the box of a static range is the one that its own indices span. */
static bool box_is_tight(const R_Pass *pass) {
    R_Pass own;
    if (!R_PassResolve(pass, &own))
        return false;
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (size_t i = 0; i < own.mesh.index_count; ++i)
        for (size_t axis = 0; axis < 3; ++axis) {
            const float at = own.mesh.vertices[own.mesh.indices[i]].position[axis];
            low[axis] = fminf(low[axis], at);
            high[axis] = fmaxf(high[axis], at);
        }
    const MoTechLightBox *box = &pass->mesh.box;
    const bool lowest = box->low.x == low[0] && box->low.y == low[1] && box->low.z == low[2];
    return lowest && box->high.x == high[0] && box->high.y == high[1] && box->high.z == high[2];
}

/* True when a static range says that its one triangle, which lies in a plane of x and y, faces along z. */
static bool faces_are_known(const R_Pass *pass) {
    const MoTechLightBox *faces = &pass->mesh.faces;
    const bool flat = faces->low.x == 0.0f && faces->high.x == 0.0f && faces->low.y == 0.0f && faces->high.y == 0.0f;
    return flat && faces->low.z == 1.0f && faces->high.z == 1.0f;
}

static void run(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the fake platform binds");

    R_Vertex vertices[3] = {{.position = {0, 0, 0}, .color = {1, 1, 1, 1}},
                            {.position = {10, 0, 0}, .color = {1, 1, 1, 1}},
                            {.position = {0, 10, 0}, .color = {1, 1, 1, 1}}};
    uint16_t indices[3] = {0, 1, 2};
    Pack_ModelPart part = {.index_count = 3};
    R_MaterialDef material = {0};
    const Pack_Model pack = {.vertices = vertices, .vertex_count = 3, .indices = indices, .index_count = 3,
                             .parts = &part, .part_count = 1, .materials = &material, .material_count = 1, .bone_count = 1};
    const R_ModelHandle model = R_ModelRegister(&pack);
    Test_Check(model != R_MODEL_INVALID, "the model registers");

    R_ModelState look = {0};
    look.view = (R_Viewport){0, 0, TARGET, TARGET, 0.0f, 1.0f, true};
    memset(look.prim, 255, sizeof look.prim);
    look.zbuffer = true;

    float at[16];
    R_MatrixIdentity(at);
    uint32_t near_prop = 9, far_prop = 9;
    Test_Check(R_WorldDraw(&look) == MOTECH_ERR_NOT_FOUND, "no part, nothing to draw");
    Test_Check(R_WorldAdd(model, 1, at, &look, &near_prop) == MOTECH_ERR_INVALID, "a part past the model is refused");
    Test_Check(R_WorldAdd(model, 0, at, &look, &near_prop) == MOTECH_OK && near_prop == 0, "a part is added");
    at[12] = 51.2f;
    Test_Check(R_WorldAdd(model, 0, at, &look, &far_prop) == MOTECH_OK && far_prop == 1, "a second part is added");
    Test_Check(R_WorldBuild() == MOTECH_OK && R_WorldBuilt(), "the world builds");

    R_ModelState baked = look;
    baked.level = true;
    baked.bake = 1;
    float bones[1][16];
    R_MatrixIdentity(bones[0]);

    float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    R_MatrixIdentity(modelview);
    projection[0] = projection[5] = 0.005f; /* every prop is in view, so World culls none */
    R_FramePacket packet = {0};
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    for (int player = 0; player < VIEWS; ++player) {
        Test_Check(R_ViewSet(player, projection, modelview) == MOTECH_OK, "a view is set");
        Test_Check(R_WorldDraw(&look) == MOTECH_OK, "the world draws in each view");
    }
    Test_Check(R_ModelDraw(model, 0, bones, 1, &baked) == MOTECH_ERR_INVALID, "a baked prop is not drawn outside the world");
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Test_Check(packet.list.pass_count >= VIEWS, "every view has its passes");
    const R_Pass *first = &packet.list.passes[0];
    const uint32_t mesh = first->mesh.world_mesh;
    Test_Check(mesh != 0 && !first->mesh.vertices && first->mesh.vertex_count == 6, "a pass names the static mesh");
    for (size_t i = 1; i < packet.list.pass_count; ++i)
        Test_Check(packet.list.passes[i].mesh.world_mesh == mesh, "all views share one upload");
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        Test_Check(box_is_tight(&packet.list.passes[i]), "a pass brings the box that its indices span");
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        Test_Check(faces_are_known(&packet.list.passes[i]), "a pass brings the way that its triangle faces");
    R_Pass boxless = *first;
    boxless.mesh.box.low.x = boxless.mesh.box.high.x + 1.0f;
    Test_Check(R_ValidateMesh(&first->mesh) && !R_ValidateMesh(&boxless.mesh), "a range with its box inside out is refused");

    Test_Check(R_WorldShow(near_prop, nullptr) == MOTECH_OK, "a part is hidden");
    Test_Check(R_WorldShow(7, nullptr) == MOTECH_ERR_NOT_FOUND, "an unknown part is refused");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_ViewSet(0, projection, modelview) == MOTECH_OK &&
                   R_WorldDraw(&look) == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK,
               "the next frame draws");
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.first_index == 3 &&
                   packet.list.passes[0].mesh.index_count == 3 && packet.list.passes[0].mesh.world_mesh == mesh,
               "the hidden part draws nothing and the mesh is not uploaded again");
    Test_Check(R_WorldReveal(7) == MOTECH_ERR_NOT_FOUND, "an unknown part is not revealed");
    Test_Check(R_WorldReveal(near_prop) == MOTECH_OK && R_FrameBegin(TARGET, TARGET) == MOTECH_OK &&
                   R_ViewSet(0, projection, modelview) == MOTECH_OK && R_WorldDraw(&look) == MOTECH_OK &&
                   R_FrameEnd(&packet) == MOTECH_OK && packet.list.passes[0].mesh.first_index == 0,
               "a revealed part draws again");
    Test_Check(R_WorldShow(near_prop, nullptr) == MOTECH_OK, "and is hidden again");

    R_ModelState shade = look;
    shade.lights.enabled = true;
    shade.lights.ambient[0] = shade.lights.ambient[1] = shade.lights.ambient[2] = 0.5f;
    Test_Check(R_WorldShade(far_prop, &shade) == MOTECH_OK, "a new light");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_ViewSet(0, projection, modelview) == MOTECH_OK &&
                   R_WorldDraw(&look) == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK &&
                   packet.list.passes[0].mesh.world_mesh == mesh,
               "a new light sends colours and keeps the mesh");

    at[12] = 102.4f;
    uint32_t streamed = 9;
    Test_Check(R_WorldAdd(model, 0, at, &look, &streamed) == MOTECH_OK && !R_WorldBuilt(), "a streamed part is taken");
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK && R_ViewSet(0, projection, modelview) == MOTECH_OK &&
                   R_WorldDraw(&look) == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK,
               "the world builds anew");
    Test_Check(packet.list.passes[0].mesh.vertex_count == 9 && packet.list.passes[0].mesh.first_index == 3,
               "the new mesh holds all parts and the hidden one stays hidden");
    R_FramePacketFree(&packet);
    R_WorldForget();
    Test_Check(!R_WorldBuilt(), "the world is forgotten");
    R_ModelRelease(model);
    R_PluginShutdown();
}

int main(void) {
    run(false);
    run(true);
    return 0;
}
