/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Edge cases of the native model, ribbon, sky and view calls (renderer/r_model.h) on a fake platform: missing
 * arrays, zero and huge counts, degenerate meshes, bad bone and material indices and values that are not finite.
 */
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TARGET_W = 1337, TARGET_H = 777 };

static uint32_t size_w, size_h;

static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }

static bool fake_present(void) { return true; }

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void fake_free_capture(unsigned char *rgb) { free(rgb); }

static const R_HostSys platform = {.present = fake_present,
                                   .capture_to_memory = fake_capture,
                                   .free_capture = fake_free_capture,
                                   .render_target_size = fake_render_target_size,
                                   .update_resources = fake_update_resources,
                                   .render = fake_render,
                                   .set_render_size = fake_set_render_size};

/* One triangle in one part with one untextured material and one bone. */
typedef struct Mesh {
    R_Vertex vertices[3];
    uint16_t indices[3];
    Pack_ModelPart part;
    R_MaterialDef material;
    Pack_Model model;
} Mesh;

static void mesh_init(Mesh *m) {
    *m = (Mesh){0};
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 4; ++k)
            m->vertices[i].color[k] = 1.0f;
    m->vertices[1].position[0] = 1.0f;
    m->vertices[2].position[1] = 1.0f;
    m->indices[1] = 1;
    m->indices[2] = 2;
    m->part = (Pack_ModelPart){.index_count = 3};
    m->model = (Pack_Model){.vertices = m->vertices,
                            .vertex_count = 3,
                            .indices = m->indices,
                            .index_count = 3,
                            .parts = &m->part,
                            .part_count = 1,
                            .materials = &m->material,
                            .material_count = 1,
                            .bone_count = 1};
}

static bool refused(const Mesh *m) { return R_ModelRegister(&m->model) == R_MODEL_INVALID; }

static R_ModelState plain_state(void) {
    R_ModelState s = {0};
    s.view = (R_Viewport){0, 0, TARGET_W, TARGET_H, 0.0f, 1.0f, true};
    memset(s.prim, 255, sizeof s.prim);
    s.zbuffer = true;
    return s;
}

static void view_identity(void) {
    float m[16];
    R_MatrixIdentity(m);
    Test_Check(R_ViewSet(0, m, m) == MOTECH_OK, "a view is set");
}

static void test_missing_and_counts(void) {
    Test_Check(R_ModelRegister(nullptr) == R_MODEL_INVALID, "a null model is refused");
    Mesh m;
    mesh_init(&m);
    m.model.vertices = nullptr;
    Test_Check(refused(&m), "no vertex array is refused");
    mesh_init(&m);
    m.model.indices = nullptr;
    Test_Check(refused(&m), "no index array is refused");
    mesh_init(&m);
    m.model.parts = nullptr;
    Test_Check(refused(&m), "no part array is refused");
    mesh_init(&m);
    m.model.materials = nullptr;
    Test_Check(refused(&m), "no material array is refused");

    mesh_init(&m);
    m.model.vertex_count = 0;
    Test_Check(refused(&m), "zero vertices are refused");
    mesh_init(&m);
    m.model.index_count = 0;
    Test_Check(refused(&m), "zero indices are refused");
    mesh_init(&m);
    m.model.part_count = 0;
    Test_Check(refused(&m), "zero parts are refused");
    mesh_init(&m);
    m.model.material_count = 0;
    Test_Check(refused(&m), "zero materials are refused");
    mesh_init(&m);
    m.model.vertices = nullptr;
    m.model.vertex_count = UINT32_MAX;
    m.model.indices = nullptr;
    m.model.index_count = UINT32_MAX;
    Test_Check(refused(&m), "huge counts with no arrays are refused");

    mesh_init(&m);
    m.indices[2] = 3;
    Test_Check(refused(&m), "an index equal to the vertex count is refused");
    m.indices[2] = UINT16_MAX;
    Test_Check(refused(&m), "the largest index is refused");

    static const uint32_t bad_counts[] = {0, 1, 2, 4, 6, UINT32_MAX};
    for (size_t i = 0; i < sizeof bad_counts / sizeof bad_counts[0]; ++i) {
        mesh_init(&m);
        m.part.index_count = bad_counts[i];
        Test_Check(refused(&m), "a part count that is empty, ragged or past the indices is refused");
    }
    mesh_init(&m);
    m.part.first_index = 4;
    Test_Check(refused(&m), "a part starting past the indices is refused");
    m.part.first_index = UINT32_MAX - 1u;
    Test_Check(refused(&m), "a part whose range would wrap 32 bits is refused");
}

static void test_bone_and_material_indices(void) {
    Mesh m;
    mesh_init(&m);
    m.part.material = 1;
    Test_Check(refused(&m), "a material equal to the material count is refused");
    m.part.material = R_MATERIAL_INVALID;
    Test_Check(refused(&m), "the invalid material sentinel is refused");
    mesh_init(&m);
    m.part.bone = 1;
    Test_Check(refused(&m), "a part bone equal to the bone count is refused");
    m.part.bone = UINT32_MAX;
    Test_Check(refused(&m), "the largest part bone is refused");

    uint16_t bones[3] = {0, 0, 1};
    mesh_init(&m);
    m.model.vertex_bones = bones;
    Test_Check(refused(&m), "a vertex bone past the skeleton is refused");
    bones[2] = 0;
    m.model.bone_count = 0;
    Test_Check(refused(&m), "vertex bones with no skeleton are refused");

    uint32_t slots[3] = {PACK_LIT_NONE, 0, 1};
    mesh_init(&m);
    m.model.lit_slots = slots;
    m.model.lit_count = 1;
    Test_Check(refused(&m), "a lit slot equal to the lit count is refused");
    slots[2] = UINT32_MAX - 1u;
    Test_Check(refused(&m), "a huge lit slot is refused");
}

static void test_material_values(void) {
    Mesh m;
    mesh_init(&m);
    uint32_t *const fields[] = {&m.material.wrap_u,     &m.material.wrap_v,     &m.material.filter,
                                &m.material.alpha_mode, &m.material.blend_mode, &m.material.cull_mode};
    const uint32_t past[] = {R_WRAP_MIRROR + 1,   R_WRAP_MIRROR + 1,  R_FILTER_LINEAR + 1,
                             R_ALPHA_BLEND + 1,   R_BLEND_SCREEN + 1, R_CULL_BACK + 1};
    for (size_t i = 0; i < sizeof past / sizeof past[0]; ++i) {
        mesh_init(&m);
        *fields[i] = past[i];
        Test_Check(refused(&m), "a material enum one past its range is refused");
        *fields[i] = UINT32_MAX;
        Test_Check(refused(&m), "a material enum at the 32 bit limit is refused");
    }
    static const float cutoffs[] = {NAN, INFINITY, -INFINITY, -0.001f, 1.001f};
    for (size_t i = 0; i < sizeof cutoffs / sizeof cutoffs[0]; ++i) {
        mesh_init(&m);
        m.material.alpha_cutoff = cutoffs[i];
        Test_Check(refused(&m), "an alpha cutoff outside 0 to 1 is refused");
    }

    char paths[2][PACK_IMAGE_PATH_BYTES] = {"", "a.png"};
    mesh_init(&m);
    m.material.image_count = 1;
    Test_Check(refused(&m), "an image count with no paths is refused");
    m.material.images = paths;
    Test_Check(refused(&m), "an empty image path is refused");
    memset(paths[0], 'a', sizeof paths[0]);
    Test_Check(refused(&m), "a path that does not end inside its buffer is refused");
    memcpy(paths[0], "b.png", sizeof "b.png");
    m.material.image_count = 2;
    Test_Check(refused(&m), "two images with no frame time are refused");
}

static void test_values_that_are_not_finite(void) {
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Mesh m;
        mesh_init(&m);
        m.vertices[2].position[2] = bad[i];
        Test_Check(refused(&m), "a position that is not finite is refused");
        mesh_init(&m);
        m.vertices[1].color[3] = bad[i];
        Test_Check(refused(&m), "a colour that is not finite is refused");
        mesh_init(&m);
        m.vertices[0].uv[1] = bad[i];
        Test_Check(refused(&m), "a texture coordinate that is not finite is refused");
        Test_Check(R_ModelAlphaSet(bad[i]) == MOTECH_ERR_INVALID, "an alpha that is not finite is refused");
    }
    Test_Check(R_ModelAlphaSet(-FLT_MIN) == MOTECH_ERR_INVALID &&
                   R_ModelAlphaSet(nextafterf(1.0f, 2.0f)) == MOTECH_ERR_INVALID,
               "an alpha just outside 0 to 1 is refused");
    Test_Check(R_ModelAlphaSet(0.0f) == MOTECH_OK && R_ModelAlphaSet(1.0f) == MOTECH_OK, "both alpha ends are taken");
}

static void test_views(void) {
    float identity[16], broken[16], back[16];
    R_MatrixIdentity(identity);
    R_MatrixIdentity(broken);
    broken[15] = INFINITY;
    Test_Check(R_ViewSet(INT_MAX, identity, identity) == MOTECH_OK, "the largest player index is taken");
    Test_Check(R_ViewSet(INT_MAX, identity, broken) == MOTECH_ERR_INVALID, "an infinite modelview is refused");
    Test_Check(R_ViewGet(INT_MAX, nullptr, back) == MOTECH_OK, "the view is read back");
    for (int i = 0; i < 16; ++i)
        Test_Check(back[i] == identity[i], "a refused view leaves the stored one");
    Test_Check(R_ViewSet(1, nullptr, identity) == MOTECH_ERR_INVALID &&
                   R_ViewSet(1, identity, nullptr) == MOTECH_ERR_INVALID &&
                   R_ViewSet(INT_MIN, identity, identity) == MOTECH_ERR_INVALID,
               "a missing matrix and a negative player are refused");
    Test_Check(R_ViewGet(1, nullptr, nullptr) == MOTECH_ERR_NOT_FOUND &&
                   R_ViewGet(-1, nullptr, nullptr) == MOTECH_ERR_NOT_FOUND,
               "no view is stored for a refused player");
}

static void test_draw_arguments(void) {
    R_ModelShutdown(); /* drops the views the tests before stored */
    Mesh m;
    mesh_init(&m);
    const R_ModelHandle model = R_ModelRegister(&m.model);
    Test_Check(model != R_MODEL_INVALID, "the triangle registers");
    float bones[1][16];
    R_MatrixIdentity(bones[0]);
    R_ModelState s = plain_state();

    Test_Check(R_FrameBegin(TARGET_W, TARGET_H) == MOTECH_OK, "a frame opens");
    Test_Check(R_ModelDrawStatic(model, bones[0], &s) == MOTECH_ERR_NOT_FOUND, "a draw before any view is refused");
    view_identity();
    Test_Check(R_ModelDraw(UINT32_MAX, 0, bones, 1, &s) == MOTECH_ERR_NOT_FOUND &&
                   R_ModelDrawStatic(model + 1u, bones[0], &s) == MOTECH_ERR_NOT_FOUND,
               "a handle past the table is not found");
    R_ModelRelease(UINT32_MAX);
    Test_Check(R_ModelDraw(model, UINT32_MAX, bones, 1, &s) == MOTECH_ERR_INVALID, "the largest part is refused");
    Test_Check(R_ModelDraw(model, 0, bones, 0, &s) == MOTECH_ERR_INVALID, "no bones for the part are refused");

    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        float world[1][16];
        R_MatrixIdentity(world[0]);
        world[0][13] = bad[i];
        Test_Check(R_ModelDraw(model, 0, world, 1, &s) == MOTECH_ERR_INVALID &&
                       R_ModelDrawStatic(model, world[0], &s) == MOTECH_ERR_INVALID,
                   "a transform that is not finite is refused");
        R_ModelState broken = s;
        broken.view.width = bad[i];
        Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "a view bound is refused");
        broken = s;
        broken.lights.enabled = true;
        broken.lights.ambient[0] = bad[i];
        Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "an ambient light is refused");
        broken = s;
        broken.fog.enabled = true;
        broken.fog.color[0] = bad[i];
        Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "a fog colour is refused");
    }
    R_ModelState broken = s;
    broken.view.width = 0.0f;
    Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "an empty view is refused");
    broken = s;
    broken.scissor = (R_Scissor){0, 0, 0, TARGET_H, true};
    Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "an empty scissor is refused");
    broken = s;
    broken.variation = R_VARIATION_CYCLE - 1;
    Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID, "a variation below cycle is refused");
    broken.variation = INT32_MIN;
    Test_Check(R_ModelDraw(model, 0, bones, 1, &broken) == MOTECH_ERR_INVALID, "the smallest variation is refused");
    const uint8_t light[1][3] = {{255, 255, 255}};
    broken = s;
    broken.vertex_light = light;
    broken.vertex_light_count = 1;
    Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_INVALID,
               "vertex light for a model with no lit slot is refused");
    broken = s;
    broken.owner = UINT64_MAX;
    Test_Check(R_ModelDrawStatic(model, bones[0], &broken) == MOTECH_ERR_NOT_FOUND,
               "an owner that published no pose is not drawn");

    R_ModelState edge = s;
    edge.variation = INT32_MAX;
    edge.clock = UINT32_MAX;
    Test_Check(R_ModelDrawStatic(model, bones[0], &edge) == MOTECH_OK, "the largest variation and clock draw");
    float huge[16];
    R_MatrixIdentity(huge);
    huge[0] = FLT_MAX;
    huge[12] = FLT_MAX;
    Test_Check(R_ModelDrawStatic(model, huge, &s) == MOTECH_ERR_INVALID,
               "a finite transform that overflows the placed vertices is refused");

    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.index_count == 3,
               "only the one good draw is recorded");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/* Meshes with no area, an unused skeleton and a flat matrix register and draw without a value that is not finite. */
static void test_degenerate_meshes(void) {
    Mesh m;
    mesh_init(&m);
    m.indices[1] = 0;
    m.indices[2] = 0;
    m.part.flags = PACK_PART_UNSHADED;
    const R_ModelHandle point = R_ModelRegister(&m.model);
    mesh_init(&m);
    m.model.bone_count = 0;
    m.part.bone = UINT32_MAX;
    const R_ModelHandle boneless = R_ModelRegister(&m.model);
    Test_Check(point != R_MODEL_INVALID && boneless != R_MODEL_INVALID, "degenerate meshes register");

    float flat[16] = {0};
    R_ModelState s = plain_state();
    Test_Check(R_FrameBegin(TARGET_W, TARGET_H) == MOTECH_OK, "a frame opens");
    view_identity();
    Test_Check(R_ModelDrawStatic(point, flat, &s) == MOTECH_OK, "a point triangle draws under a zero matrix");
    float bones[1][16];
    R_MatrixIdentity(bones[0]);
    Test_Check(R_ModelDraw(boneless, 0, bones, 1, &s) == MOTECH_ERR_INVALID,
               "a part bone past the given bones is refused at the draw");
    Test_Check(R_ModelDrawStatic(boneless, bones[0], &s) == MOTECH_OK, "a static draw needs no skeleton");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Test_Check(packet.list.pass_count >= 1, "the degenerate draws are recorded");
    R_FramePacketFree(&packet);
    R_ModelRelease(point);
    R_ModelRelease(boneless);
}

static void test_ribbon_and_sky(void) {
    R_Vertex v[3] = {0};
    v[1].position[0] = 1.0f;
    v[2].position[1] = 1.0f;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 4; ++k)
            v[i].color[k] = 1.0f;
    const R_ModelState s = plain_state();
    Test_Check(R_FrameBegin(TARGET_W, TARGET_H) == MOTECH_OK, "a frame opens");
    view_identity();
    static const uint32_t counts[] = {0, 1, 2, UINT32_MAX / 3u + 3u, UINT32_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        Test_Check(R_RibbonDraw(v, counts[i], R_MATERIAL_INVALID, &s) == MOTECH_ERR_INVALID,
                   "a ribbon count below 3 or past 32 bit indices is refused unread");
        Test_Check(R_SkyDraw(v, counts[i], R_TEXTURE_INVALID, &s) == MOTECH_ERR_INVALID,
                   "a sky count below 3 or past 32 bit indices is refused unread");
    }
    Test_Check(R_RibbonDraw(nullptr, 3, R_MATERIAL_INVALID, &s) == MOTECH_ERR_INVALID &&
                   R_SkyDraw(nullptr, 3, R_TEXTURE_INVALID, &s) == MOTECH_ERR_INVALID,
               "no vertices are refused");
    Test_Check(R_RibbonDraw(v, 3, R_MATERIAL_INVALID, nullptr) == MOTECH_ERR_INVALID &&
                   R_SkyDraw(v, 3, R_TEXTURE_INVALID, nullptr) == MOTECH_ERR_INVALID,
               "no state is refused");
    Test_Check(R_RibbonDraw(v, 3, R_MATERIAL_INVALID, &s) == MOTECH_ERR_NOT_FOUND, "an invalid material is not found");
    Test_Check(R_SkyDraw(v, 3, R_TEXTURE_INVALID - 1u, &s) != MOTECH_OK, "a texture past the table is refused");
    R_Vertex broken[3];
    memcpy(broken, v, sizeof broken);
    broken[2].uv[0] = NAN;
    Test_Check(R_SkyDraw(broken, 3, R_TEXTURE_INVALID, &s) == MOTECH_ERR_INVALID, "a vertex that is not finite");
    Test_Check(R_SkyDraw(v, 3, R_TEXTURE_INVALID, &s) == MOTECH_OK, "a flat sky draws");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    Test_Check(packet.list.pass_count == 1, "only the flat sky is recorded");
    R_FramePacketFree(&packet);
}

int main(void) {
    Test_Check(R_PluginBind(&platform, false) == MOTECH_OK, "the fake platform binds");
    test_missing_and_counts();
    test_bone_and_material_indices();
    test_material_values();
    test_values_that_are_not_finite();
    test_views();
    test_draw_arguments();
    test_degenerate_meshes();
    test_ribbon_and_sky();
    R_PluginShutdown();
    R_ModelShutdown();
    return 0;
}
