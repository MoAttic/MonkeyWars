/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the native model, ribbon and sky draws on a fake platform, run with r_smp 0 and again with r_smp 1.
 *
 * Covers registration and its refusals, bone placement, the dynamic light and shadow set of lit passes, owner poses
 * for 1 to 32 players with one view each, the freeze of a paused frame and the sky and ribbon draws.
 */
#include "renderer/r_interp.h"
#include "renderer/r_level_light.h"
#include "renderer/r_lights.h"
#include "renderer/r_rig.h"
#include "renderer/r_model.h"
#include "renderer/r_outline.h"
#include "renderer/r_plugin.h"
#include "renderer/r_prop_lights.h"
#include "renderer/r_weld.h"
#include "renderer/r_world.h"
#include "test_check.h"
#include "test_combiner.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The shader's own text of the flash on the weapon, built as C. */
typedef struct vec3 {
    float r, g, b;
} vec3;
#define vec3(x, y, z) ((vec3){(float)(x), (float)(y), (float)(z)})
#define dot(one, two) ((one).r * (two).r + (one).g * (two).g + (one).b * (two).b)
#define max(one, two) fmaxf((float)(one), (float)(two))
#define min(one, two) fminf((float)(one), (float)(two))
vec3 weapon_flash(vec3 room, vec3 shots, float most);
#include "sys/shaders/weapon_flash.glsl"
#undef min
#undef max

enum { TARGET = 64, PLAYERS = 32 };

static uint32_t size_w, size_h;

/**
 * Fake platform: records the fixed render size.
 *
 * @param width Requested width.
 * @param height Requested height.
 * @return Always true.
 */
static bool fake_set_render_size(uint32_t width, uint32_t height) {
    size_w = width;
    size_h = height;
    return true;
}

/**
 * Fake platform: reports the size last set.
 *
 * @param width Receives the width.
 * @param height Receives the height.
 * @return Always true.
 */
static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = size_w;
    *height = size_h;
    return true;
}

/**
 * Fake platform: accepts every texture upload.
 *
 * @param resources Texture table.
 * @param keep Textures kept from the previous table.
 * @return Always true.
 */
static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

/**
 * Fake platform: accepts every list that validates.
 *
 * @param commands List drawn.
 * @return True when the list is valid.
 */
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }

/**
 * Fake platform: presents nothing.
 *
 * @return Always true.
 */
static bool fake_present(void) { return true; }

/**
 * Fake platform: a grey frame of the render size.
 *
 * @param rgb Receives the pixels.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when memory was available.
 */
static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = calloc((size_t)size_w * size_h, 3u);
    *width = size_w;
    *height = size_h;
    return *rgb != nullptr;
}

/**
 * Fake platform: frees a capture.
 *
 * @param rgb Pixels from fake_capture.
 */
static void fake_free_capture(unsigned char *rgb) { free(rgb); }

static int image_loads;

/**
 * Image source: a 2 by 2 image for any path except one that names a missing file.
 *
 * @param user Unused.
 * @param path Pack path asked for.
 * @param out Receives the image.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for the path missing.png.
 */
static int image_load(void *user, const char *path, Pack_Image *out) {
    (void)user;
    ++image_loads;
    if (strcmp(path, "images/world/missing.png") == 0)
        return MOTECH_ERR_NOT_FOUND;
    out->width = 2;
    out->height = 2;
    out->rgba = malloc(16);
    if (!out->rgba)
        return MOTECH_ERR_NOMEM;
    for (int i = 0; i < 16; ++i)
        out->rgba[i] = (uint8_t)(40 + i);
    return MOTECH_OK;
}

/**
 * Image source: frees the pixels of image_load.
 *
 * @param user Unused.
 * @param image Image to release.
 */
static void image_release(void *user, Pack_Image *image) {
    (void)user;
    free(image->rgba);
    *image = (Pack_Image){0};
}

/**
 * Writes a column major translation matrix.
 *
 * @param m Receives the matrix.
 * @param x Translation along x.
 * @param y Translation along y.
 * @param z Translation along z.
 */
static void translation(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

/**
 * Compares two floats to a tolerance.
 *
 * @param a First value.
 * @param b Second value.
 * @return True when they differ by less than 1e-4.
 */
static bool near(float a, float b) { return fabsf(a - b) < 1e-4f; }

/** Puts one prop alone into the static world. */
static void world_alone(R_ModelHandle model, const float at[16], const R_ModelState *look) {
    uint32_t prop = 0;
    R_WorldForget();
    Test_Check(R_WorldAdd(model, 0, at, look, &prop) == MOTECH_OK && R_WorldBuild() == MOTECH_OK, "a baked wall is added");
}

/** Storage of the pack model the tests register, two triangles in two parts. */
typedef struct Fixture {
    R_Vertex vertices[4];
    uint16_t indices[6];
    Pack_ModelPart parts[2];
    R_MaterialDef materials[2];
    char wall[1][PACK_IMAGE_PATH_BYTES];
    Pack_Model model;
} Fixture;

/**
 * Names the wall image of the fixture's textured material.
 *
 * @param f Fixture to name it in.
 * @param path Image path, shorter than a pack image path.
 */
static void wall_name(Fixture *f, const char *path) {
    const int length = snprintf(f->wall[0], sizeof f->wall[0], "%s", path);
    Test_Check(length > 0 && (size_t)length < sizeof f->wall[0], "the image path fits");
}

/**
 * Fills the fixture: part 0 uses the flat material and bone 0, part 1 the textured material and bone 1.
 *
 * @param f Fixture to fill.
 */
static void fixture_init(Fixture *f) {
    *f = (Fixture){0};
    const float corner[4][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    for (int i = 0; i < 4; ++i) {
        memcpy(f->vertices[i].position, corner[i], sizeof corner[i]);
        f->vertices[i].color[0] = f->vertices[i].color[1] = f->vertices[i].color[2] = f->vertices[i].color[3] = 1.0f;
        f->vertices[i].uv[0] = corner[i][0];
        f->vertices[i].uv[1] = corner[i][1];
    }
    const uint16_t index[6] = {0, 1, 2, 1, 3, 2};
    memcpy(f->indices, index, sizeof index);
    f->parts[0] = (Pack_ModelPart){.first_index = 0, .index_count = 3, .material = 0, .bone = 0, .flags = 0};
    f->parts[1] = (Pack_ModelPart){.first_index = 3, .index_count = 3, .material = 1, .bone = 1, .flags = 0};
    wall_name(f, "images/world/wall.png");
    f->materials[1].images = f->wall;
    f->materials[1].image_count = 1;
    f->materials[0].wrap_u = f->materials[0].wrap_v = R_WRAP_REPEAT;
    f->materials[0].cull_mode = PACK_CULL_NONE;
    f->materials[1].wrap_u = f->materials[1].wrap_v = R_WRAP_CLAMP;
    f->materials[1].filter = R_FILTER_LINEAR;
    f->materials[1].cull_mode = PACK_CULL_BACK;
    f->model = (Pack_Model){.vertices = f->vertices,
                            .vertex_count = 4,
                            .indices = f->indices,
                            .index_count = 6,
                            .parts = f->parts,
                            .part_count = 2,
                            .materials = f->materials,
                            .material_count = 2,
                            .bone_count = 2};
}

/**
 * Builds a draw state that draws opaque with the depth buffer, the whole target and no fog or lights.
 *
 * @param owner Interpolation owner, or zero.
 * @return The state.
 */
static R_ModelState plain_state(uint64_t owner) {
    R_ModelState s = {0};
    s.view = (R_Viewport){0, 0, TARGET, TARGET, 0.0f, 1.0f, true};
    memset(s.prim, 255, sizeof s.prim);
    s.zbuffer = true;
    s.owner = owner;
    return s;
}

/**
 * Opens a frame.
 */
static void frame_open(void) { Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens"); }

/**
 * Closes the frame into a packet.
 *
 * @param packet Receives the frame.
 */
static void frame_close(R_FramePacket *packet) {
    Test_Check(R_FrameEnd(packet) == MOTECH_OK, "the frame ends into a packet");
}

/**
 * Sets an identity projection and a modelview that moves the world by a translation, as the view of one player.
 *
 * @param player Player index.
 * @param x Modelview translation along x.
 * @param y Modelview translation along y.
 */
static void view_with(int player, float x, float y) {
    float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    translation(modelview, x, y, 0.0f);
    Test_Check(R_ViewSet(player, projection, modelview) == MOTECH_OK, "a view is set");
}

/** Registers a model and releases it, again and again. */
static void *load_and_release(void *model) {
    for (int i = 0; i < 200; ++i) {
        const R_ModelHandle made = R_ModelRegister(model);
        Test_Check(made != R_MODEL_INVALID, "a model loads on the loading thread");
        R_ModelRelease(made);
    }
    return nullptr;
}

/**
 * Registration, its refusals and the views.
 */
static void test_register_and_views(void) {
    Fixture f;
    fixture_init(&f);
    Test_Check(R_ModelRegister(nullptr) == R_MODEL_INVALID, "no model is refused");
    Pack_Model empty = {0};
    Test_Check(R_ModelRegister(&empty) == R_MODEL_INVALID, "an empty model is refused");
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "a textured material with no image source is refused");
    const R_ModelImageSource source = {.load = image_load, .release = image_release, .user = nullptr};
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){.load = nullptr, .release = image_release, .user = nullptr}) == MOTECH_ERR_INVALID,
               "a source without load is refused");
    Test_Check(R_ModelBindImages(&source) == MOTECH_OK, "an image source binds");
    wall_name(&f, "images/world/missing.png");
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "a missing image is refused, never a white texture");
    wall_name(&f, "images/world/wall.png");
    f.materials[1].image_count = 2;
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "several images with no time to show are refused");
    f.materials[1].image_count = 1;
    f.parts[1].index_count = 6;
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "a part past the index array is refused");
    f.parts[1].index_count = 3;
    f.indices[5] = 9;
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "an index past the vertices is refused");
    f.indices[5] = 2;
    f.materials[1].blend_mode = 99;
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "a blend mode out of range is refused");
    f.materials[1].blend_mode = R_BLEND_NONE;

    const int loads = image_loads;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID && image_loads == loads + 1, "a model registers and loads its one image");
    const R_ModelHandle twin = R_ModelRegister(&f.model);
    Test_Check(twin != R_MODEL_INVALID && image_loads == loads + 1, "a second model with that image loads nothing");
    R_ModelImagesForget();
    const R_ModelHandle remounted = R_ModelRegister(&f.model);
    Test_Check(remounted != R_MODEL_INVALID && image_loads == loads + 2, "forgotten paths load again");
    R_RegistryClear();
    const R_ModelHandle cleared = R_ModelRegister(&f.model);
    Test_Check(cleared != R_MODEL_INVALID && image_loads == loads + 3, "a cleared registry loads the image again");
    R_ModelRelease(twin);
    R_ModelRelease(remounted);
    R_ModelRelease(cleared);
    R_ModelRelease(model);
    R_ModelRelease(model);
    R_ModelRelease(R_MODEL_INVALID);
    /* Flush the retired model slot so the next test begins with a clean table. */
    R_FramePacket flush = {0};
    frame_open();
    frame_close(&flush);
    Test_Check(R_RegistryTexelBytes() == 0, "the released models leave no texels of their images");
    const R_ModelHandle first = R_ModelRegister(&f.model);
    const R_ModelHandle second = R_ModelRegister(&f.model);
    const size_t image_bytes = R_RegistryTexelBytes();
    Test_Check(first != R_MODEL_INVALID && second != R_MODEL_INVALID && image_bytes > 0, "two models hold one image");
    R_ModelRelease(first);
    frame_open();
    frame_close(&flush);
    Test_Check(R_RegistryTexelBytes() == image_bytes, "the image stays while a model shows it");
    R_ModelRelease(second);
    frame_open();
    frame_close(&flush);
    Test_Check(R_RegistryTexelBytes() == 0, "and goes with the last one");

    /* Models load on a thread of their own while this one frees those released. */
    pthread_t loader;
    Test_Check(!pthread_create(&loader, nullptr, load_and_release, &f.model), "a loading thread starts");
    for (int i = 0; i < 100; ++i) {
        frame_open();
        frame_close(&flush);
    }
    Test_Check(!pthread_join(loader, nullptr), "the loading thread ends");
    for (int i = 0; i < 2; ++i) {
        frame_open();
        frame_close(&flush);
    }
    Test_Check(R_RegistryTexelBytes() == 0, "nothing is left of what it loaded");
    R_FramePacketFree(&flush);

    float projection[16], modelview[16], back_p[16], back_m[16];
    R_MatrixIdentity(projection);
    R_MatrixIdentity(modelview);
    Test_Check(R_ViewSet(-1, projection, modelview) == MOTECH_ERR_INVALID, "a negative player is refused");
    projection[3] = NAN;
    Test_Check(R_ViewSet(0, projection, modelview) == MOTECH_ERR_INVALID, "a matrix that is not finite is refused");
    Test_Check(R_ViewGet(5, back_p, back_m) == MOTECH_ERR_NOT_FOUND, "a player without a view has none");
    R_MatrixIdentity(projection);
    modelview[12] = 3.0f;
    Test_Check(R_ViewSet(5, projection, modelview) == MOTECH_OK && R_ViewGet(5, back_p, back_m) == MOTECH_OK &&
                   near(back_m[12], 3.0f),
               "a view reads back");
}

/**
 * A frame that no picture shows checks its draws and records none, is refused as a picture and is dropped. The next one is whole.
 */
static void test_unseen_frame(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_ModelState s = plain_state(0);
    const R_Vertex strip[3] = {{.position = {0.0f, 0.0f, 0.0f}}, {.position = {1.0f, 0.0f, 0.0f}}, {.position = {0.0f, 1.0f, 0.0f}}};
    R_FramePacket packet = {0};
    Test_Check(R_FrameUnseen() == MOTECH_ERR_INVALID && R_FrameDrop() == MOTECH_ERR_INVALID, "no frame is open to leave out");
    frame_open();
    Test_Check(R_FrameUnseen() == MOTECH_OK, "a frame that no picture shows");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK && R_ModelDrawStatic(model, bones[0], &s) == MOTECH_OK &&
                   R_SkyDraw(strip, 3, R_TEXTURE_NONE, &s) == MOTECH_OK,
               "its draws are taken");
    Test_Check(R_ModelDraw(model, 2, bones, 2, &s) == MOTECH_ERR_INVALID &&
                   R_ModelDraw(R_MODEL_INVALID, 0, bones, 2, &s) == MOTECH_ERR_NOT_FOUND,
               "a wrong draw is refused in it too");
    Test_Check(R_FrameDrop() == MOTECH_OK && R_FrameDrop() == MOTECH_ERR_INVALID, "it is dropped once");
    Test_Check(!R_FrameReplayable(), "a dropped frame is no picture to show again");
    frame_open();
    Test_Check(R_FrameUnseen() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_ERR_CONTRACT, "an unseen frame is never a picture");
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the next frame draws");
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.index_count == 3, "and holds its own draw alone");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/**
 * Bone placement, the part meshes and the refusals of a draw.
 */
static void test_draw_and_refusals(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the model registers");
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 5.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 7.0f, 0.0f);
    R_ModelState s = plain_state(0);

    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) != MOTECH_OK, "a draw outside a frame is refused");
    frame_open();
    Test_Check(R_ModelDraw(R_MODEL_INVALID, 0, bones, 2, &s) == MOTECH_ERR_NOT_FOUND, "an unknown model is refused");
    Test_Check(R_ModelDraw(model, 2, bones, 2, &s) == MOTECH_ERR_INVALID, "a part past the model is refused");
    Test_Check(R_ModelDraw(model, 1, bones, 1, &s) == MOTECH_ERR_INVALID, "too few bones are refused");
    Test_Check(R_ModelDraw(model, 0, nullptr, 2, &s) == MOTECH_ERR_INVALID, "no bones are refused");
    Test_Check(R_ModelDraw(model, 0, bones, 2, nullptr) == MOTECH_ERR_INVALID, "no state is refused");
    R_ModelState bad = s;
    const int unknown = 99; /* stored by bytes, as a caller's garbage would be */
    memcpy(&bad.blend, &unknown, sizeof unknown);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a blend out of range is refused");
    bad = s;
    bad.variation = R_VARIATION_CYCLE - 1;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "an unknown texture variation is refused");
    bad = s;
    bad.mix = R_MIX_COUNT;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a colour mix out of range is refused");
    bad = s;
    bad.mix = R_MIX_TEXEL;
    bad.fill = R_FILL_COUNT;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a colour fill out of range is refused");
    bad.mix = R_MIX_DUOTONE;
    bad.fill = R_FILL_TINT;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a fill on a two colour mix is refused");
    float broken[2][16];
    memcpy(broken, bones, sizeof broken);
    broken[0][12] = INFINITY;
    Test_Check(R_ModelDraw(model, 0, broken, 2, &s) == MOTECH_ERR_INVALID, "a bone that is not finite is refused");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "part 0 draws");
    /* A view and a light that were sound a draw ago do not let another one through. */
    bad = s;
    bad.view.width = NAN;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a view of no size is refused");
    bad = s;
    bad.lights.enabled = true;
    bad.lights.ambient[1] = 2.0f;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "a light past full is refused");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bad) == MOTECH_ERR_INVALID, "and is refused again");
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "part 1 draws");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1, "two parts of one view are one pass");
    const R_Pass *p = &packet.list.passes[0];
    Test_Check(p->has_mesh && p->mesh.batch_count == 2 && p->mesh.index_count == 6 && p->mesh.vertex_count == 6,
               "each part is a compact mesh with its own batch");
    Test_Check(near(p->mesh.vertices[0].position[0], 5.0f) && near(p->mesh.vertices[0].position[1], 0.0f),
               "bone 0 places part 0");
    Test_Check(near(p->projection.matrix[10], 0.5f) && near(p->projection.matrix[14], 0.5f) &&
                   near(p->projection.matrix[12], 0.0f),
               "the pass holds the camera alone, with depth mapped from GL clip to GPU clip");
    Test_Check(near(p->mesh.vertices[3].position[0], 1.0f) && near(p->mesh.vertices[3].position[1], 7.0f),
               "bone 1 places part 1");
    Test_Check(p->mesh.materials[0].texture_index == R_TEXTURE_NONE && p->mesh.materials[1].texture_index != R_TEXTURE_NONE &&
                   p->mesh.texture_count > p->mesh.materials[1].texture_index,
               "the flat and the textured material keep their images");
    Test_Check(p->draw_states[0].depth_test && p->draw_states[0].depth_write, "the depth buffer follows the state");
    /* An identity view looks along +z with +x on the right, which is a mirror. */
    Test_Check(p->draw_states[0].cull_mode == R_CULL_NONE && p->draw_states[1].cull_mode == R_CULL_FRONT,
               "a mirrored view turns the culled side over and leaves a two sided material alone");
    Test_Check(!p->lit, "with no dynamic light a pass is not lit");
    Test_Check(p->viewport.enabled && near(p->viewport.width, (float)TARGET), "the viewport is the state's");
    R_FramePacketFree(&packet);

    /* A static draw puts every part under one world matrix. */
    float world[16];
    translation(world, 2.0f, 3.0f, 0.0f);
    frame_open();
    Test_Check(R_ModelDrawStatic(model, world, &s) == MOTECH_OK, "a static draw");
    s.blend = R_BLEND_ADDITIVE;
    s.prim[3] = 128;
    Test_Check(R_ModelDrawStatic(model, world, &s) == MOTECH_OK, "a static draw with a blend and a tint");
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count == 4,
               "two parts twice are one pass of four batches");
    Test_Check(near(packet.list.passes[0].mesh.vertices[3].position[0], 3.0f) &&
                   near(packet.list.passes[0].mesh.vertices[3].position[1], 3.0f),
               "every part takes the world matrix");
    const R_DrawState *tinted = &packet.list.passes[0].draw_states[2];
    Test_Check(tinted->blend_mode == R_BLEND_ADDITIVE && !tinted->depth_write && tinted->combiner_mode == R_COMBINER_GUEST &&
                   tinted->two_cycle && near(tinted->prim_color[3], 128.0f / 255.0f),
               "a blend and a primitive colour reach the draw state");
    R_FramePacketFree(&packet);

    /* A released model refuses draws at once, and its slot is free to reuse once the next frame begins. */
    frame_open();
    R_ModelRelease(model);
    Test_Check(R_ModelDrawStatic(model, nullptr, &s) == MOTECH_ERR_INVALID, "no world matrix is refused");
    s.blend = R_BLEND_NONE;
    s.prim[3] = 255;
    Test_Check(R_ModelDrawStatic(model, world, &s) == MOTECH_ERR_NOT_FOUND, "a released model is not drawn");
    frame_close(&packet);
    R_FramePacketFree(&packet);
    frame_open();
    Test_Check(R_ModelRegister(&f.model) == model, "the freed slot is reused after the next frame begins");
    frame_close(&packet);
    R_FramePacketFree(&packet);
}

/**
 * The side a single sided part loses: the back in a plain view, and the same side of the mesh in the mirrored view of the
 * game, under a placement that mirrors it, and under both.
 */
static void test_cull_side(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the model of the cull test registers");
    const R_ModelState s = plain_state(0);
    for (uint32_t row = 0; row < 4; ++row) {
        const bool flipped_view = row % 2u != 0, flipped_model = row / 2u != 0;
        /* A right handed lens from 1 to 100 that looks down -z, turned about the y axis and stood off by 9. */
        const float near_z = 1.0f, far_z = 100.0f, c = 0.8f, n = 0.6f;
        const float lens[16] = {[0] = flipped_view ? -1.5f : 1.5f, [5] = 2.0f, [10] = (far_z + near_z) / (near_z - far_z),
                                [11] = -1.0f, [14] = 2.0f * far_z * near_z / (near_z - far_z)};
        const float modelview[16] = {[0] = c, [2] = -n, [5] = 1.0f, [8] = n, [10] = c, [14] = -9.0f, [15] = 1.0f};
        float bones[2][16];
        translation(bones[0], 0.0f, 0.0f, 0.0f);
        translation(bones[1], 0.0f, 0.0f, 0.0f);
        if (flipped_model)
            bones[1][0] = -1.0f;
        Test_Check(R_ViewSet(0, lens, modelview) == MOTECH_OK, "the view of the cull test is set");
        frame_open();
        Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "the single sided part draws");
        R_FramePacket packet = {0};
        frame_close(&packet);
        /* What the GPU does: the sign of the area on the screen names the front, and the front must be the outside. */
        const R_Pass *p = &packet.list.passes[0];
        const float *m = p->projection.matrix;
        float at[3][2];
        for (int i = 0; i < 3; ++i) {
            const float *v = p->mesh.vertices[p->mesh.indices[i]].position;
            const float w = m[3] * v[0] + m[7] * v[1] + m[11] * v[2] + m[15];
            for (int k = 0; k < 2; ++k)
                at[i][k] = (m[k] * v[0] + m[4 + k] * v[1] + m[8 + k] * v[2] + m[12 + k]) / w;
        }
        const bool counter = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) -
                                 (at[2][0] - at[0][0]) * (at[1][1] - at[0][1]) > 0.0f;
        /* The part faces +z, towards this eye. */
        Test_Check(counter == (flipped_view == flipped_model), "a mirror turns the winding on the screen");
        Test_Check(p->draw_states[0].cull_mode == (counter ? R_CULL_BACK : R_CULL_FRONT),
                   "a single sided part shows its outside whatever mirrors it");
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
}

/**
 * Every colour mix and fill on a textured part, and the mixes that never read the texel on a flat one. The wanted colours
 * are worked out by hand for a texel of 0.5, 0.25, 0, 0.5, a shade of 0.5, 1, 1, 1, a prim of 200, 100, 0, 102 and an env of
 * 40, 20, 100, 51.
 */
static void test_mixes(void) {
    static const struct {
        const char *what;
        uint32_t part;
        R_ColorMix mix;
        R_ColorFill fill;
        float want[4];
    } rows[] = {
        {"texel by shade by prim", 1, R_MIX_MODULATE, R_FILL_NONE, {50, 25, 0, 51}},
        {"prim alone", 1, R_MIX_FLAT, R_FILL_NONE, {200, 100, 0, 102}},
        {"prim by shade", 1, R_MIX_FLAT_LIT, R_FILL_NONE, {100, 100, 0, 102}},
        {"prim by shade with no texture", 0, R_MIX_FLAT_LIT, R_FILL_NONE, {100, 100, 0, 102}},
        {"the texel", 1, R_MIX_TEXEL, R_FILL_NONE, {127.5f, 63.75f, 0, 51}},
        {"the texel by shade", 1, R_MIX_TEXEL_LIT, R_FILL_NONE, {63.75f, 63.75f, 0, 51}},
        {"env to prim by the texel", 1, R_MIX_DUOTONE, R_FILL_NONE, {120, 40, 100, 51}},
        {"env to prim by the texel, lit", 1, R_MIX_DUOTONE_LIT, R_FILL_NONE, {60, 40, 100, 51}},
        {"env to prim by the texel, faded by the shade", 1, R_MIX_DUOTONE_FADED, R_FILL_NONE, {120, 40, 100, 127.5f}},
        {"a fade takes the env alpha", 1, R_MIX_TEXEL_LIT, R_FILL_FADE, {63.75f, 63.75f, 0, 10.2f}},
        {"a tint moves a fifth of the way to env", 1, R_MIX_TEXEL, R_FILL_TINT, {110, 55, 20, 51}},
        {"a tint fade also takes the prim alpha", 0, R_MIX_FLAT_LIT, R_FILL_TINT_FADE, {88, 84, 20, 40.8f}},
    };
    const float texel[4] = {0.5f, 0.25f, 0.0f, 0.5f}, shade[4] = {0.5f, 1.0f, 1.0f, 1.0f};
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_FramePacket packet = {0};
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        R_ModelState s = plain_state(0);
        s.mix = rows[i].mix;
        s.fill = rows[i].fill;
        memcpy(s.prim, (const uint8_t[4]){200, 100, 0, 102}, sizeof s.prim);
        memcpy(s.env, (const uint8_t[4]){40, 20, 100, 51}, sizeof s.env);
        frame_open();
        Test_Check(R_ModelDraw(model, rows[i].part, bones, 2, &s) == MOTECH_OK, "a mix draws");
        frame_close(&packet);
        Test_Check(combiner_shows(&packet.list.passes[0].draw_states[0], texel, shade, rows[i].want), rows[i].what);
        R_FramePacketFree(&packet);
    }
    /* The two plain looks of a world keep the short fragment bodies, and show the same colour as the whole one would. */
    static const struct {
        R_ColorMix mix;
        uint32_t combiner;
        float want[4];
    } plain[] = {{R_MIX_TEXEL_LIT, R_COMBINER_MODULATE, {63.75f, 63.75f, 0, 127.5f}},
                 {R_MIX_TEXEL, R_COMBINER_TEXTURE_ONLY, {127.5f, 63.75f, 0, 127.5f}}};
    for (size_t i = 0; i < sizeof plain / sizeof *plain; ++i) {
        R_ModelState s = plain_state(0);
        s.mix = plain[i].mix;
        s.prim[0] = 9; /* neither mix reads the prim colour, only its alpha */
        frame_open();
        Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "an opaque texel draws");
        frame_close(&packet);
        const R_DrawState *ds = &packet.list.passes[0].draw_states[0];
        Test_Check(ds->combiner_mode == plain[i].combiner && combiner_shows(ds, texel, shade, plain[i].want),
                   "an opaque texel needs no combiner program");
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
    frame_open();
    frame_close(&packet);
    R_FramePacketFree(&packet);
}

/**
 * Makes the smallest whole bake of an empty profile: one piece, two images of one texel and one open probe.
 *
 * @return The bake. The caller hands it to the level or frees it.
 */
static Pack_BakedLight small_bake(void) {
    Pack_BakedLight bake = {.exposure = 1.0f, .ceiling = 1.0f, .piece_count = 1, .light_scale = 1.0f};
    bake.pieces = calloc(1, sizeof *bake.pieces);
    uint8_t *lit = calloc(1, 4);
    uint8_t *seen = calloc(1, 4);
    Test_Check(lit && seen, "memory for the images of a bake");
    bake.light = (Pack_Image){.rgba = lit, .width = 1, .height = 1};
    bake.visibility = (Pack_Image){.rgba = seen, .width = 1, .height = 1};
    bake.air = (Pack_LightProbes){.step = {1.0f, 1.0f, 1.0f}, .count = {1, 1, 1}, .sky_scale = 1.0f, .bounce_scale = 1.0f};
    bake.air.probes = malloc(37);
    Test_Check(bake.pieces && bake.light.rgba && bake.visibility.rgba && bake.air.probes, "memory for a small bake");
    memset(bake.air.probes, 255, 37);
    return bake;
}

/**
 * Makes the light of level 0 and puts it on screen.
 *
 * @param profile Its profile.
 * @param bake Its bake, empty afterwards.
 * @return The status of R_LevelLightMake.
 */
static int light_set(const Pack_LightProfile *profile, Pack_BakedLight *bake) {
    R_LevelLight *light = nullptr;
    const int status = R_LevelLightMake(0, profile, bake, &light);
    if (status == MOTECH_OK)
        R_LevelLightShow(light);
    return status;
}

/**
 * Shows a level with a light of its own colour.
 *
 * @param level The level.
 */
static void show_level(uint32_t level) {
    enum { SIDE = 64 };
    Pack_LightProfile profile = {0};
    Pack_BakedLight bake = small_bake();
    free(bake.light.rgba);
    uint8_t *lit = calloc((size_t)SIDE * SIDE, 4);
    Test_Check(lit != nullptr, "memory for the light of a level");
    bake.light = (Pack_Image){.rgba = lit, .width = SIDE, .height = SIDE};
    memcpy(bake.light.rgba, &level, sizeof level);
    R_LevelLight *light = nullptr;
    Test_Check(R_LevelLightMake(level, &profile, &bake, &light) == MOTECH_OK, "the light of a level is made");
    R_LevelLightShow(light);
}

/** A walk through the arenas holds the light on screen and those the budget has room for, and a light that is kept comes back
 * without its files. */
static void test_level_lights_have_a_budget(void) {
    enum { LEVELS = 40, KEPT = 3 };
    show_level(0);
    const size_t one = R_LevelLightGet()->bytes;
    Test_Check(one >= (size_t)64 * 64 * 4 * 2, "a light counts its pixels in memory and on the GPU");
    const size_t places = R_RegistryTextureCount();
    for (uint32_t level = 1; level < LEVELS; ++level) { /* no budget is set yet */
        show_level(level);
        R_LevelLightSweep();
        Test_Check(!R_LevelLightHeld(level - 1u) && R_LevelLightHeld(level), "without a budget none is kept");
    }
    Test_Check(R_RegistryTextureCount() <= places + 1, "the textures of the walk take the places of those before");

    R_LevelLightBudget(one * KEPT);
    for (uint32_t level = 0; level < LEVELS; ++level) {
        show_level(level);
        R_LevelLightSweep();
    }
    for (uint32_t level = 0; level < LEVELS; ++level)
        Test_Check(R_LevelLightHeld(level) == (level + 1 + KEPT >= LEVELS), "the last lights are kept, as many as fit");
    const size_t walked = R_RegistryTextureCount();
    const uint64_t generation = R_RegistryGeneration(), serial = R_LevelLightGet()->serial;
    Test_Check(R_LevelLightShowKept(LEVELS - 2) && R_LevelLightGet()->level == LEVELS - 2, "a kept light comes back");
    Test_Check(R_LevelLightGet()->serial > serial, "as another one on screen");
    Test_Check(R_LevelLightShowKept(LEVELS - 1) && R_LevelLightShowKept(LEVELS - 2), "and back and forth");
    R_LevelLightSweep();
    Test_Check(R_RegistryGeneration() == generation && R_RegistryTextureCount() == walked, "which makes and frees no texture");
    Test_Check(!R_LevelLightShowKept(0) && !R_LevelLightGet(), "a light that left for good does not");

    show_level(7);
    R_LevelLightForget();
    Test_Check(!R_LevelLightHeld(7) && !R_LevelLightHeld(LEVELS - 1) && R_LevelLightGet(), "other packs, other lights");
    R_LevelLightClear();
    R_LevelLightSweep();
    Test_Check(!R_LevelLightShowKept(7), "the one on screen goes too once it leaves");
    R_LevelLightBudget(0);
}

/** A profile without its whole bake never comes on screen, and the light that stands there stays. */
static void test_level_light_needs_its_bake(void) {
    Pack_LightProfile profile = {0};
    profile.level.exposure = profile.level.ceiling = 1.0f;
    Pack_BakedLight none = {0};
    R_LevelLightClear();
    Test_Check(light_set(&profile, nullptr) == MOTECH_ERR_INVALID, "a profile needs a bake");
    Test_Check(light_set(&profile, &none) == MOTECH_ERR_INVALID && !R_LevelLightGet(), "an empty bake is refused");

    Pack_BakedLight bake = small_bake();
    uint8_t *const probes = bake.air.probes;
    bake.air.probes = nullptr;
    Test_Check(light_set(&profile, &bake) == MOTECH_ERR_INVALID && !R_LevelLightGet(), "a bake needs its probes");
    bake.air.probes = probes;
    for (size_t k = 0; k < 3; ++k) {
        bake.air.count[k] = 0;
        Test_Check(light_set(&profile, &bake) == MOTECH_ERR_INVALID && !R_LevelLightGet(), "an axis needs a probe");
        bake.air.count[k] = 1;
    }
    Test_Check(bake.pieces && bake.light.rgba && bake.air.probes == probes, "a refused bake is left as it was");
    Test_Check(light_set(&profile, &bake) == MOTECH_OK && !bake.air.probes, "the whole bake is taken");
    const R_LevelLight *on = R_LevelLightGet();
    Test_Check(on && light_set(&profile, &none) == MOTECH_ERR_INVALID && R_LevelLightGet() == on,
               "a refused bake leaves the level its light");
    R_LevelLightClear();
}

/**
 * A menu screen that closes loads the next level after the picture was built and before it is shown. The picture keeps the
 * light it was built with, whether the next level has one or not, and the next picture has that of its own level.
 */
static void test_level_light_changes_under_a_frame(void) {
    static const R_Rig rig = {.fog_near = 1.0f, .fog_far = 2.0f};
    enum { STAYS, CLEARS, CHANGES, CLEARS_AND_CHANGES, CASES };
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    Pack_LightProfile profile = {0};
    profile.level.exposure = profile.level.ceiling = 1.0f;
    profile.level.rim_direction = (MoTechVec3){0.0f, -1.0f, 0.0f};
    Test_Check(motech_light_style_find("clean-directional", &profile.level.style), "the style is known");
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetWeaponLighting(1);
    R_RigSet(&rig);
    for (int i = 0; i < CASES; ++i) {
        const bool clears = i == CLEARS || i == CLEARS_AND_CHANGES, changes = i == CHANGES || i == CLEARS_AND_CHANGES;
        Pack_BakedLight bake = small_bake();
        Test_Check(light_set(&profile, &bake) == MOTECH_OK, "the level takes its light");
        frame_open();
        view_with(0, 0.0f, 0.0f);
        R_ModelState s = plain_state(0);
        s.caster = 7;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter in the level");
        R_ModelWeaponSet(true);
        s.caster = 8;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the weapon in the hand");
        R_ModelWeaponSet(false);
        if (clears)
            R_LevelLightClear();
        if (changes) {
            Pack_BakedLight dark = small_bake();
            memset(dark.air.probes + 1, 0, 36);
            Test_Check(light_set(&profile, &dark) == MOTECH_OK, "a dark level comes while the frame is open");
        }
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_LightSet *set = packet.list.passes[0].lights;
        Test_Check(set && set->linear, "the picture keeps the light it was built with");
        R_FramePacketFree(&packet);

        s.caster = 7;
        frame_open();
        view_with(0, 0.0f, 0.0f);
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter in the next picture");
        frame_close(&packet);
        set = packet.list.passes[0].lights;
        Test_Check(set && set->linear == (i != CLEARS), "the next picture has the light of its own level");
        R_FramePacketFree(&packet);
        R_LevelLightClear();
    }
    R_RigClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/** What the tiles of one body show in the test of many lamps. */
typedef struct CastBody {
    float x, z;        /* of its translation. The middle of the fixture's quad lies half a unit beyond in x. */
    float strength[2]; /* of the shadow of each lamp, 0 without a tile */
    float rest;        /* of the shadow of all other light */
} CastBody;

/**
 * Puts a new level on screen with one lamp on each side and weak light around.
 *
 * @param air How strong the weak light is.
 */
static void lamps_level(float air) {
    Pack_LightProfile profile = {.baked_light_count = 2};
    for (int i = 0; i < 2; ++i)
        profile.baked_lights[i] = (MoTechLight){.type = MOTECH_LIGHT_POINT,
                                                .position = {i ? 200.0f : -200.0f, 200.0f, 0.0f},
                                                .color = {1.0f, 1.0f, 1.0f},
                                                .intensity = 200000.0f,
                                                .attenuation = motech_attenuation_inverse_square(1000.0f),
                                                .source_radius = 5.0f};
    profile.level.exposure = profile.level.ceiling = 1.0f;
    profile.level.rim_direction = (MoTechVec3){0.0f, -1.0f, 0.0f};
    Test_Check(motech_light_style_find("clean-directional", &profile.level.style), "the style is known");
    Pack_BakedLight bake = small_bake();
    bake.air.sky_scale = bake.air.bounce_scale = air;
    Test_Check(light_set(&profile, &bake) == MOTECH_OK, "the level takes its two lamps");
}

/**
 * Builds one picture of bodies between the lamps and reads the shadows of each from its tiles. Every shadow of a lamp has to lie
 * on the line from that lamp through the body, whatever the pictures before showed.
 *
 * @param model Model of one part.
 * @param bodies The bodies, drawn in their order.
 * @param count Their number.
 */
static void cast_picture(R_ModelHandle model, CastBody *bodies, uint32_t count) {
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 40};
    float identity[16];
    R_MatrixIdentity(identity);
    frame_open();
    Test_Check(R_ViewSet(0, folded, identity) == MOTECH_OK, "a view of the bodies");
    for (uint32_t i = 0; i < count; ++i) {
        float bones[2][16];
        translation(bones[0], bodies[i].x, 0.0f, bodies[i].z);
        translation(bones[1], bodies[i].x, 0.0f, bodies[i].z);
        R_ModelState s = plain_state(0);
        s.caster = i + 1u;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a body between the lamps");
        bodies[i].strength[0] = bodies[i].strength[1] = bodies[i].rest = 0.0f;
    }
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_LightSet *set = packet.list.passes[0].lights;
    Test_Check(set && set->room_count == 3 && set->tile_count >= count, "two lamps and the rest, and every body casts");
    for (uint32_t t = 0; set && t < set->tile_count; ++t) {
        const MoTechShadowTile *tile = &set->tiles[t];
        const uint32_t number = (uint32_t)tile->light;
        Test_Check(tile->caster >= 1.0f && tile->caster <= (float)count && number < 3, "a tile names its body and its light");
        CastBody *body = &bodies[((uint32_t)tile->caster - 1u) % count];
        Test_Check(tile->strength >= 0.0f && tile->strength <= 1.0f, "a strength is a share");
        if (number > 1) {
            body->rest = tile->strength;
            continue;
        }
        body->strength[number] = tile->strength;
        /* The last row of a lamp's matrix is the way it looks, which is from the lamp to the middle of the body. */
        const MoTechVec3 looks = motech_vec3_normalize(
            (MoTechVec3){tile->world_to_clip[3], tile->world_to_clip[7], tile->world_to_clip[11]});
        const MoTechVec3 line = motech_vec3_normalize(
            (MoTechVec3){body->x + 0.5f - (number ? 200.0f : -200.0f), 0.5f - 200.0f, body->z});
        Test_Check(motech_vec3_dot(looks, line) > 0.99999f, "the shadow of a lamp falls away from that lamp");
    }
    R_FramePacketFree(&packet);
}

/**
 * A body between two lamps casts from both at once, each by its own light, and from the rest of the light. With a tile for one
 * lamp alone the shadow of the weaker lamp goes into that of the rest as the body walks, with no step and no turn. A picture
 * depends on nothing that an earlier one showed, and no body changes the shadows of another.
 */
static void test_shadows_of_many_lamps(void) {
    Fixture f;
    fixture_init(&f);
    f.model.part_count = 1;
    f.parts[0].index_count = 6;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    static const int whole[] = {R_SHADOW_MEDIUM, R_SHADOW_HIGH};
    lamps_level(0.05f);
    for (size_t tier = 0; tier < 2; ++tier) {
        R_LightsSetShadowQuality(whole[tier]);
        for (int step = 0; step <= 12; ++step) {
            const float x = -150.0f + 25.0f * (float)step;
            CastBody pair[2] = {{.x = x}, {.x = -x, .z = 60.0f}};
            cast_picture(model, pair, 2);
            for (int i = 0; i < 2; ++i)
                Test_Check(near(pair[i].strength[0], 1.0f) && near(pair[i].strength[1], 1.0f) && pair[i].rest > 0.0f &&
                               pair[i].rest < 0.5f,
                           "both lamps cast their whole shadow at once, and the weak light its small part");
        }
    }
    /* More weak light gives the shadow of the rest more, and takes nothing off that of a lamp. */
    CastBody dim = {.x = 10.0f}, bright = {.x = 10.0f};
    cast_picture(model, &dim, 1);
    lamps_level(0.5f);
    cast_picture(model, &bright, 1);
    Test_Check(bright.rest > dim.rest * 1.5f && near(bright.strength[0], 1.0f), "the rest weighs by its share of the light");
    lamps_level(0.05f);

    R_LightsSetShadowQuality(R_SHADOW_LOW);
    CastBody walker = {.x = -150.0f}, still = {.x = -150.0f, .z = 100.0f};
    CastBody last = walker;
    float middle_rest = 0.0f;
    for (int step = 0; step <= 300; ++step) {
        CastBody pair[2] = {{.x = -150.0f + (float)step}, {.x = still.x, .z = still.z}};
        cast_picture(model, pair, 2);
        walker = pair[0];
        Test_Check(step == 0 || (fabsf(walker.strength[0] - last.strength[0]) < 0.06f &&
                                 fabsf(walker.strength[1] - last.strength[1]) < 0.06f && fabsf(walker.rest - last.rest) < 0.06f),
                   "no shadow jumps on the way");
        Test_Check(walker.strength[0] == 0.0f || walker.strength[1] == 0.0f, "Low has a tile for one lamp");
        if (step == 0) {
            Test_Check(near(walker.strength[0], 1.0f), "the near lamp casts its whole shadow");
            still = pair[1];
        }
        Test_Check(near(pair[1].strength[0], still.strength[0]) && near(pair[1].rest, still.rest),
                   "a body that stands still keeps its shadows, whoever walks by");
        middle_rest = fmaxf(middle_rest, walker.rest);
        last = walker;
    }
    Test_Check(near(walker.strength[1], 1.0f) && walker.strength[0] == 0.0f, "the other lamp has it at the end");
    Test_Check(middle_rest > walker.rest * 1.5f && middle_rest > 0.9f * R_REST_BODY / R_REST_PLATFORM,
               "between them the rest holds the light of both");
    /* The next picture shows the body at the other side as if it had always stood there. */
    CastBody back = {.x = -150.0f};
    cast_picture(model, &back, 1);
    Test_Check(near(back.strength[0], 1.0f) && back.strength[1] == 0.0f, "a picture keeps nothing of the one before");

    /* A wall that holds one lamp off leaves the shadow of the other as it was. */
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    static const float wall[1][3][3] = {{{170.0f, 60.0f, -100.0f}, {90.0f, 140.0f, -100.0f}, {130.0f, 100.0f, 200.0f}}};
    const R_WallSkin skin = {.paint = {0.5f, 0.5f, 0.5f}, .known = true};
    Test_Check(R_LevelLightWallsAdd(1, wall, &skin, 1) == MOTECH_OK, "a wall before the second lamp");
    CastBody shaded = {.x = 60.0f};
    cast_picture(model, &shaded, 1);
    Test_Check(near(shaded.strength[0], 1.0f) && shaded.strength[1] == 0.0f, "a lamp behind a wall casts nothing");
    R_LevelLightForget();
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * A level with a light profile, seen by a bot whose number is past the seats. A lamp that only the bake holds lights the
 * fighter and throws its shadow, and the weapon in the hand takes its light from the scene in view.
 */
static void test_level_light(void) {
    static constexpr int BOT = 17;
    Fixture f;
    fixture_init(&f);
    f.model.part_count = 1;
    f.parts[0].index_count = 6;
    const uint32_t corners = 6;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Pack_LightProfile profile = {.baked_light_count = 1};
    profile.baked_lights[0] = (MoTechLight){.type = MOTECH_LIGHT_POINT,
                                            .position = {200.0f, 250.0f, 0.0f},
                                            .color = {1.0f, 1.0f, 1.0f},
                                            .intensity = 200000.0f,
                                            .attenuation = motech_attenuation_inverse_square(1000.0f),
                                            .source_radius = 5.0f};
    profile.level.exposure = profile.level.ceiling = 1.0f;
    profile.level.rim_direction = (MoTechVec3){0.0f, -1.0f, 0.0f};
    Test_Check(motech_light_style_find("clean-directional", &profile.level.style), "the style is known");
    Pack_BakedLight bake = {.exposure = 1.0f, .ceiling = 1.0f, .piece_count = 1, .light_scale = 1.0f};
    bake.pieces = calloc(1, sizeof *bake.pieces);
    bake.corners = calloc(corners, sizeof *bake.corners);
    bake.corner_count = corners;
    if (bake.pieces)
        bake.pieces[0].corner_count = corners;
    uint8_t *lit = malloc(4);
    if (lit)
        memset(lit, 255, 4);
    uint8_t *seen = calloc(1, 4);
    Test_Check(lit && seen, "memory for the images of a bake");
    bake.light = (Pack_Image){.rgba = lit, .width = 1, .height = 1};
    bake.visibility = (Pack_Image){.rgba = seen, .width = 1, .height = 1};
    bake.air = (Pack_LightProbes){.step = {1.0f, 1.0f, 1.0f}, .count = {1, 1, 1}, .sky_scale = 0.05f, .bounce_scale = 0.05f};
    bake.air.probes = malloc(37);
    Test_Check(bake.pieces && bake.corners && bake.light.rgba && bake.visibility.rgba && bake.air.probes,
               "memory for a small bake");
    memset(bake.air.probes, 255, 37);
    uint8_t *const probes = bake.air.probes; /* the level holds them from here on */
    Test_Check(light_set(&profile, &bake) == MOTECH_OK, "the level takes its light");

    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetWeaponLighting(1);
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    /* An eye at 0, 0, 40 that looks along -z, folded into the projection as the game does it. */
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 40};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState s = plain_state(0);
    s.caster = 7;
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "the view of a bot");
    R_ModelState room = plain_state(0);
    room.level = true;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall of the level");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter under a baked lamp");
    R_ModelWeaponSet(true);
    s.caster = 8;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the weapon of the bot");
    R_ModelWeaponSet(false);
    /* The display comes last and has a view of its own, far below the level, under the number of the same player. */
    const float display[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 9000, 0, 40};
    Test_Check(R_ViewSet(BOT, display, identity) == MOTECH_OK, "the view of the display");
    R_FramePacket packet = {0};
    frame_close(&packet);
    R_WeaponLight held;
    R_ModelWeaponLight(&held);
    Test_Check(near(held.eye[0], 0.0f) && near(held.eye[1], 0.0f) && near(held.eye[2], 40.0f),
               "the weapon looks from the eye of its player and not from that of the display");
    const R_Pass *body = &packet.list.passes[1], *weapon = &packet.list.passes[2];
    const R_LightSet *set = body->lights;
    Test_Check(set && set->linear && set->rig_count == 0 && set->room_count == 2,
               "the baked lamp follows the level lights, and the weak light comes last");
    Test_Check(set && set->tile_count == 2 && set->tiles[0].light == 0.0f && near(set->tiles[0].strength, 1.0f),
               "the fighter casts from the baked lamp at full");
    Test_Check(set && set->tiles[1].light == 1.0f && set->tiles[1].strength > 0.0f && set->tiles[1].strength < 0.5f,
               "and a little from the weak light around it");
    Test_Check(body->body_light && near(body->body_light->share[0], 1.0f) && near(body->body_light->level, 1.0f),
               "the lamp reaches the fighter, who takes all of it");
    Test_Check(weapon->body_light && weapon->body_light->level > 0.0f && weapon->body_light->level < 0.9f,
               "the weapon near a lamp is held to the darker scene in view");
    Test_Check(weapon->body_light && weapon->body_light->air[2][0] * weapon->body_light->level > 0.01f &&
                   weapon->body_light->air[2][0] * weapon->body_light->level < 0.05f,
               "and most of its light is even, so no side of it is black");
    R_FramePacketFree(&packet);

    /* A fighter that stands still keeps what the walls leave it of a lamp, until a wall comes or it moves. */
    R_ModelState still = plain_state(0);
    still.caster = 77;
    float behind[2][16];
    translation(behind[0], 0.0f, 0.0f, -500.0f);
    translation(behind[1], 0.0f, 0.0f, -500.0f);
    for (int i = 0; i < 2; ++i) {
        frame_open();
        Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view of a fighter that stands still");
        Test_Check(R_ModelDraw(model, 0, behind, 2, &still) == MOTECH_OK, "a fighter with no wall before the lamp");
        frame_close(&packet);
        const R_BodyLight *lit = packet.list.passes[0].body_light;
        Test_Check(lit && near(lit->share[0], 1.0f), "the lamp reaches it in every picture");
        R_FramePacketFree(&packet);
    }

    /* The same place in a picture that runs the other way, as the game has it. The lamp now stands at the left of the
     * weapon, which the player sees, and before it stood at the right, which nobody sees. */
    const float hidden = held.lamps;
    const float turned[16] = {-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 40};
    frame_open();
    Test_Check(R_ViewSet(BOT, turned, identity) == MOTECH_OK, "the view of a bot in the hand of the game");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall drawn with that view");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the weapon with a lamp at its left");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    R_ModelWeaponLight(&held);
    Test_Check(hidden > 0.0f && held.lamps > hidden * 1.2f, "a lamp counts on the side of the weapon that is in view");
    Test_Check(held.walls == 0 && held.shown == 0.0f && held.amount > 0.0f, "with no wall in view the air lights the weapon");
    R_FramePacketFree(&packet);

    /* A wall fills the picture. It has a full light of 1 in the bake and a paint of half that, so it shows 0.5. */
    const float dark = held.amount;
    static const float wall_places[1][3][3] = {{{-9000.0f, -9000.0f, -400.0f}, {9000.0f, -9000.0f, -400.0f}, {0.0f, 18000.0f, -400.0f}}};
    const R_WallSkin skin = {.paint = {0.5f, 0.5f, 0.5f}, .known = true};
    Test_Check(R_LevelLightWallsAdd(1, wall_places, nullptr, 1) == MOTECH_ERR_INVALID, "a wall needs its skin");
    Test_Check(R_LevelLightWallsAdd(1, wall_places, &skin, 1) == MOTECH_OK, "a wall before the eye");
    const R_LevelLight *const on = R_LevelLightGet();
    const R_LevelLook look = R_LevelLightLook(on, (const float[3]){0.0f, 0.0f, 40.0f}, (const float[3]){0.0f, 0.0f, -1.0f}, 3000.0f);
    Test_Check(look.met && fabsf(look.distance - 440.0f) < 0.01f && fabsf(look.place[2] + 400.0f) < 0.01f && near(look.normal[2], 1.0f) &&
                   near(look.baked[0], 1.0f) && near(look.open[0], 0.0f) && near(look.paint[1], 0.5f),
               "a look tells what the wall shows");
    const R_LevelLook sky = R_LevelLightLook(on, (const float[3]){0.0f, 0.0f, 40.0f}, (const float[3]){0.0f, 0.0f, 1.0f}, 3000.0f);
    Test_Check(!sky.met && near(sky.distance, 3000.0f), "a look the other way meets none");
    /* A frame that no picture shows leaves the light of the weapon as the last picture had it. */
    frame_open();
    Test_Check(R_FrameUnseen() == MOTECH_OK && R_ViewSet(BOT, turned, identity) == MOTECH_OK, "a view that nobody sees");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a weapon that nobody sees");
    R_ModelWeaponSet(false);
    Test_Check(R_FrameDrop() == MOTECH_OK, "the unseen frame goes");
    frame_open();
    Test_Check(R_ViewSet(BOT, turned, identity) == MOTECH_OK, "the view of a bot before a wall");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall drawn with that view");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the weapon before a bright wall");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    R_ModelWeaponLight(&held);
    Test_Check(held.walls == 30 && near(held.shown, 0.5f), "every look meets the wall and measures it");
    Test_Check(held.amount > dark * 2.0f, "a bright wall lights the weapon");
    Test_Check(held.level > 0.0f && held.lamps * held.level <= held.amount, "the lamps give no more than the whole amount");
    R_FramePacketFree(&packet);
    const float eased = held.amount;
    frame_open();
    Test_Check(R_ViewSet(BOT, turned, identity) == MOTECH_OK, "the same view once more");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall drawn with it");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the weapon before the same wall");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    R_ModelWeaponLight(&held);
    Test_Check(held.amount > eased * 1.01f, "the light still comes up, so it went on from the dark picture before the unseen frame");
    R_FramePacketFree(&packet);

    /* The wall stands between the lamp and the fighter now. */
    for (int i = 0; i < 4; ++i) {
        const bool free = i == 2; /* it steps out before the wall and goes back */
        translation(behind[0], 0.0f, 0.0f, free ? -200.0f : -500.0f);
        translation(behind[1], 0.0f, 0.0f, free ? -200.0f : -500.0f);
        frame_open();
        Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view of the fighter and the wall");
        Test_Check(R_ModelDraw(model, 0, behind, 2, &still) == MOTECH_OK, "a fighter by a wall");
        frame_close(&packet);
        const R_BodyLight *lit = packet.list.passes[0].body_light;
        Test_Check(lit && near(lit->share[0], free ? 1.0f : 0.0f), "a new wall and a step change what it keeps");
        R_FramePacketFree(&packet);
    }

    /* Far from the lamp only the weak light is left, and the fighter casts from that. */
    translation(bones[0], 5000.0f, 0.0f, 0.0f);
    translation(bones[1], 5000.0f, 0.0f, 0.0f);
    s.caster = 9;
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "the view of a bot again");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter that no lamp reaches");
    frame_close(&packet);
    set = packet.list.passes[0].lights;
    Test_Check(set && set->tile_count == 1 && set->tiles[0].light == 1.0f &&
                   near(set->tiles[0].strength, R_REST_BODY / R_REST_PLATFORM),
               "the fighter casts from the weak light");
    R_FramePacketFree(&packet);

    /* A wall of the bake is one draw that reads its light from the baked images. */
    R_ModelState wall = plain_state(0);
    wall.level = true;
    wall.bake = 1;
    float standing[16];
    translation(standing, 0.0f, 0.0f, 0.0f);
    world_alone(model, standing, &wall);
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view of the wall");
    Test_Check(R_WorldDraw(&wall) == MOTECH_OK, "a wall of the bake");
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].baked && packet.list.passes[0].mesh.index_count == corners,
               "the wall is one baked draw");
    R_FramePacketFree(&packet);

    /* A self lit part of the same piece takes no light of the bake. Its colour is its light and holds no place in the images. */
    wall.mix = R_MIX_TEXEL;
    world_alone(model, standing, &wall);
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view of the glowing wall");
    Test_Check(R_WorldDraw(&wall) == MOTECH_OK, "a self lit part of a baked wall");
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].self_lit && !packet.list.passes[0].baked &&
                   packet.list.passes[0].body_light &&
                   near(R_WorldMeshFind(packet.list.passes[0].mesh.world_mesh)->vertices[0].color[0], 1.0f) &&
                   near(R_WorldMeshFind(packet.list.passes[0].mesh.world_mesh)->vertices[0].color[1], 1.0f),
               "the self lit part keeps its own colour");
    R_FramePacketFree(&packet);

    /* The bay of a paused match stands in front of the lit level and keeps the light of the menu. */
    R_ModelState bay = plain_state(0);
    bay.preview = true;
    bay.lights = (R_LightState){.enabled = true, .ambient = {0.25f, 0.25f, 0.25f}, .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "the view of a bay");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a preview over a lit level draws");
    frame_close(&packet);
    Test_Check(!packet.list.passes[0].rig && !packet.list.passes[0].body_light, "the level gives a preview no light");
    Test_Check(near(packet.list.passes[0].mesh.vertices[0].color[0], 0.25f), "a preview keeps the light of the menu");
    R_FramePacketFree(&packet);

    /* A pickup that turns takes the light of the level with its paint in every picture, also between two built frames. */
    R_InterpGlobalReset();
    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        translation(bones[0], (float)tick, 0.0f, 0.0f);
        R_InterpGlobalRecord(4100, R_INTERP_ACTOR_BONE, 0, 1, 0, bones[0], R_INTERP_FLAG_NONE);
    }
    R_ModelState pickup = plain_state(4100);
    pickup.pickup = true;
    pickup.caster = 41;
    pickup.lights = bay.lights;
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "the view of a pickup");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &pickup) == MOTECH_OK, "a turning pickup under the light of the level");
    Test_Check(R_FramePhaseSet(0.5) == MOTECH_OK, "a picture between two frames");
    frame_close(&packet);
    Test_Check(packet.list.passes[0].rig && packet.list.passes[0].pickup && !packet.list.passes[0].self_lit &&
                   packet.list.passes[0].body_light && packet.list.passes[0].shadow_caster == 1 && packet.list.passes[0].moves &&
                   near(packet.list.passes[0].mesh.vertices[0].position[0], 0.5f) &&
                   near(packet.list.passes[0].mesh.vertices[0].color[0], 1.0f),
               "the pickup is on its way, lit by the level over its own paint");
    R_FramePacketFree(&packet);

    /* Every view of a split screen sees it in the one light around it. Another body and another room have a light of their own. */
    enum { VIEWS = 11 };
    frame_open();
    for (int view = 0; view < VIEWS; ++view) {
        Test_Check(R_ViewSet(view, folded, identity) == MOTECH_OK, "a view of many");
        Test_Check(R_ModelDraw(model, 0, bones, 2, &pickup) == MOTECH_OK, "each draws the pickup");
    }
    R_ModelState beside = pickup;
    beside.caster = 42;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &beside) == MOTECH_OK, "the same place as another body");
    beside = pickup;
    beside.lights.ambient[0] = 1.0f;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &beside) == MOTECH_OK, "the same place in another room");
    frame_close(&packet);
    Test_Check(packet.list.pass_count == VIEWS + 2, "a pass for each draw");
    const R_BodyLight *around = packet.list.passes[0].body_light;
    for (size_t i = 0; i < VIEWS; ++i)
        Test_Check(around && packet.list.passes[i].body_light == around, "every view shares the light");
    const R_BodyLight *apart = packet.list.passes[VIEWS].body_light, *redder = packet.list.passes[VIEWS + 1].body_light;
    Test_Check(apart && apart != around && apart->share[0] == around->share[0], "another body has its own");
    Test_Check(redder && redder != around && redder->air[0][0] > around->air[0][0], "another room gives its own");
    R_FramePacketFree(&packet);
    R_InterpGlobalReset();

    /* Its glass takes no light of the level. It keeps the shade of the original and never shows its bare paint. */
    pickup.owner = 0;
    pickup.blend = R_BLEND_ALPHA;
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "the view of the glass");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &pickup) == MOTECH_OK, "the glass of a pickup under the light of the level");
    frame_close(&packet);
    Test_Check(packet.list.passes[0].self_lit && !packet.list.passes[0].pickup &&
                   near(packet.list.passes[0].mesh.vertices[0].color[0], 0.25f),
               "the glass is no brighter than the original shows it");
    R_FramePacketFree(&packet);

    /* A fighter and the weapon in the hand keep the colour of their room and never show less of it than the original. */
    translation(bones[0], 5000.0f, 0.0f, 0.0f);
    translation(bones[1], 5000.0f, 0.0f, 0.0f);
    R_ModelState green = plain_state(0);
    green.caster = 12;
    green.lights = (R_LightState){.enabled = true, .ambient = {0.0f, 1.0f, 0.0f}, .diffuse_direction = {0.0f, 1.0f, 0.0f}};
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view in a green room");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a fighter in a green room");
    R_ModelWeaponSet(true);
    green.caster = 13;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a weapon in a green room");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    for (size_t i = 0; i < 2; ++i) {
        const R_BodyLight *lit = packet.list.passes[i].body_light;
        Test_Check(lit && lit->air[0][1] > lit->air[0][0] * 20.0f && lit->air[0][1] > lit->air[0][2] * 20.0f,
                   "the light around it has the colour of the room");
        /* Pure green at full has a brightness of 0.7152, which the exposure of 1 shows as it is. */
        Test_Check(lit && 0.7152f * lit->air[0][1] * lit->level > 0.7f, "and at least the strength of the original");
    }
    R_FramePacketFree(&packet);

    /* A black record neither darkens nor colours the weak light. */
    green.caster = 14;
    green.lights = (R_LightState){.enabled = true};
    frame_open();
    Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view in a black room");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a fighter in a black room");
    frame_close(&packet);
    const R_BodyLight *black = packet.list.passes[0].body_light;
    Test_Check(black && black->air[0][0] > 0.0f && fabsf(black->air[0][0] - black->air[0][1]) < 1e-4f,
               "the weak light of the level is left as it is");
    R_FramePacketFree(&packet);

    /* Beside warm stone, a fighter and its weapon keep the hue of their own room record, as the original shows it. */
    static const float peach[3] = {255.0f, 200.0f, 150.0f};
    for (size_t i = 0; i < 36; ++i)
        probes[1u + i] = (uint8_t)peach[i % 3u];
    static const struct {
        float record[3], linear[3]; /* the record as the game holds it, and the same as linear light */
        const char *what;
    } hues[] = {{{0.5f, 0.5f, 0.5f}, {0.2140f, 0.2140f, 0.2140f}, "a neutral record gives neutral light"},
                {{0.2275f, 0.3255f, 0.1059f}, {0.0423f, 0.0865f, 0.0110f}, "a lime record does not turn yellow"},
                {{0.45f, 0.15f, 0.8f}, {0.1706f, 0.0196f, 0.6038f}, "a violet room stays violet"},
                {{0.1f, 0.3f, 0.6f}, {0.0100f, 0.0732f, 0.3185f}, "a blue room stays blue"}};
    for (size_t h = 0; h < sizeof hues / sizeof hues[0]; ++h) {
        green.lights = (R_LightState){.enabled = true, .diffuse_direction = {0.0f, 1.0f, 0.0f}};
        memcpy(green.lights.ambient, hues[h].record, sizeof green.lights.ambient);
        green.caster = 15u + 2u * (uint32_t)h;
        frame_open();
        Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view beside warm stone");
        Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a fighter beside warm stone");
        R_ModelWeaponSet(true);
        ++green.caster;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a weapon beside warm stone");
        R_ModelWeaponSet(false);
        frame_close(&packet);
        for (size_t i = 0; i < 2; ++i) {
            const R_BodyLight *lit = packet.list.passes[i].body_light;
            for (size_t face = 0; face < 6; ++face)
                for (size_t k = 0; k < 3; ++k) {
                    /* Each channel stands to green as it does in the record. */
                    const float want = hues[h].linear[k] / hues[h].linear[1];
                    Test_Check(lit && lit->air[face][1] > 0.0f &&
                                   fabsf(lit->air[face][k] / lit->air[face][1] - want) < 0.08f * want,
                               hues[h].what);
                }
        }
        R_FramePacketFree(&packet);
    }

    /* The weapon fires in rooms of a strong hue, with a white lamp beside it and a wall in view that is brighter than the room.
     * Its flash is far stronger than any of them and pale gold. */
    static const struct {
        float record[3];
        const char *what;
    } fired[] = {{{0.35f, 0.45f, 0.05f}, "a flash keeps the olive of a green room"},
                 {{0.12f, 0.20f, 0.28f}, "a flash keeps the charcoal blue of a dark corridor before a bright door"},
                 {{0.40f, 0.05f, 0.03f}, "a flash keeps the red of a red room"},
                 {{0.30f, 0.05f, 0.45f}, "a flash keeps the violet of a violet room"}};
    static constexpr float MOST = 0.5f;
    const vec3 eye = vec3(0.2126f, 0.7152f, 0.0722f), gold = vec3(4.0f, 3.4f, 2.56f), none = vec3(0.0f, 0.0f, 0.0f);
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    for (size_t h = 0; h < sizeof fired / sizeof fired[0]; ++h) {
        green.lights = (R_LightState){.enabled = true, .diffuse_direction = {0.0f, 1.0f, 0.0f}};
        memcpy(green.lights.ambient, fired[h].record, sizeof green.lights.ambient);
        green.caster = 40u + (uint32_t)h;
        frame_open();
        Test_Check(R_ViewSet(BOT, folded, identity) == MOTECH_OK, "a view before a bright wall");
        Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall drawn with that view");
        R_ModelWeaponSet(true);
        Test_Check(R_ModelDraw(model, 0, bones, 2, &green) == MOTECH_OK, "a weapon that fires");
        R_ModelWeaponSet(false);
        frame_close(&packet);
        R_ModelWeaponLight(&held);
        Test_Check(held.walls == 30 && held.lamps > 0.0f, "the wall and the lamp count");
        const R_BodyLight *lit = packet.list.passes[1].body_light;
        for (size_t face = 0; lit && face < 6; ++face)
            for (int lamp = 0; lamp < 2; ++lamp) {
                const float white = lamp ? held.lamps : 0.0f;
                const vec3 given = vec3((lit->air[face][0] + white) * lit->level, (lit->air[face][1] + white) * lit->level,
                                        (lit->air[face][2] + white) * lit->level);
                const vec3 flash = weapon_flash(given, gold, MOST);
                const float before = dot(given, eye), after = before + dot(flash, eye);
                Test_Check(after > before * 1.1f && after < before * 1.41f + 0.02f, "a flash lifts the weapon a little");
                const float was[3] = {given.r, given.g, given.b};
                const float now[3] = {given.r + flash.r, given.g + flash.g, given.b + flash.b};
                for (size_t k = 0; k < 3; ++k)
                    Test_Check(fabsf(now[k] / after - was[k] / before) < 0.12f * was[k] / before, fired[h].what);
            }
        Test_Check(lit != nullptr, "the weapon has its light");
        R_FramePacketFree(&packet);
    }
    const vec3 dim = weapon_flash(none, gold, MOST), bright = weapon_flash(vec3(9.0f, 9.0f, 9.0f), gold, MOST);
    const vec3 quiet = weapon_flash(vec3(0.1f, 0.2f, 0.3f), none, MOST);
    Test_Check(dot(dim, eye) > 0.015f && dot(dim, eye) < 0.02f && fabsf(dim.b / dim.r - gold.b / gold.r) < 1e-3f,
               "a weapon in the dark shows a little of the flash in its own gold");
    Test_Check(dot(bright, eye) > 0.4f && dot(bright, eye) < MOST, "a bright room holds the flash to its limit");
    Test_Check(dot(quiet, eye) == 0.0f, "no shot adds no light");

    R_LevelLightClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/** The light from all sides is held to a shadow, and a dull sky turns the sun into its own weak light and gathers the lamps. */
static void test_rig_balance(void) {
    const R_Rig bright = {.ambient = {0.6f, 0.6f, 0.6f},
                          .light_count = 2,
                          .lights = {{.type = R_RIG_DIRECTIONAL, .color = {1.0f, 0.9f, 0.7f}, .intensity = 1.4f},
                                     {.type = R_RIG_POINT, .color = {1.0f, 0.5f, 0.2f}, .intensity = 1.2f, .range = 1500.0f}}};
    static const struct {
        float sky[3], overcast;
        const char *what;
    } rows[] = {{{0.0f, 0.0f, 0.0f}, 0.0f, "a black sky states nothing"},
                {{0.9f, 0.95f, 1.0f}, 0.0f, "a bright sky is clear"},
                {{0.6f, 0.2f, 0.1f}, 0.0f, "a dull red sky is no cloud"},
                {{0.3f, 0.35f, 0.4f}, 1.0f, "a dull grey sky is overcast"}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        R_Rig rig = bright;
        memcpy(rig.sky_top, rows[i].sky, sizeof rig.sky_top);
        memcpy(rig.sky_horizon, rows[i].sky, sizeof rig.sky_horizon);
        Test_Check(near(R_RigOvercast(&rig), rows[i].overcast), rows[i].what);
        R_RigBalance(&rig);
        Test_Check(near(rig.ambient[0], R_RIG_AMBIENT_MOST), "no sky lifts the light from all sides");
        const R_RigLight *sun = &rig.lights[0], *lamp = &rig.lights[1];
        if (rows[i].overcast > 0.0f)
            Test_Check(near(sun->intensity, 0.7f) && sun->color[2] > sun->color[0] && near(lamp->range, R_RIG_LAMP_POOL) &&
                           near(lamp->color[2], 0.2f),
                       "clouds leave a weak sun of their hue and warm pools");
        else
            Test_Check(near(sun->intensity, 1.4f) && near(sun->color[2], 0.7f) && near(lamp->range, 1500.0f),
                       "and its lights stay as they are");
    }
    R_Rig dark = {.ambient = {0.2f, 0.2f, 0.3f}};
    R_RigBalance(&dark);
    Test_Check(near(dark.ambient[0], 0.2f) && near(dark.ambient[2], 0.3f), "a dark level is not lifted");
}

/** A rig with one sun that casts. */
static const R_Rig k_sunny = {.ambient = {0.2f, 0.2f, 0.2f},
                              .lights = {{.type = R_RIG_DIRECTIONAL, .color = {1.0f, 1.0f, 1.0f}, .intensity = 1.0f,
                                          .direction = {0.18301f, -0.96593f, 0.18301f}, .shadow = true}},
                              .light_count = 1};

/**
 * The sixteen tiles of the Low tier go to the sixteen bodies nearest to the eye, also when the camera is folded into the projection
 * as the game does it, and no two tiles share a place.
 */
static void test_nearest_bodies_cast(void) {
    enum { BODIES = 17, TILES = 16 };
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    /* An eye at 16000, 0, 10 that looks along -z. */
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, -16000, 0, 0, 10};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetShadowQuality(R_SHADOW_LOW);
    R_RigSet(&k_sunny);
    frame_open();
    Test_Check(R_ViewSet(0, folded, identity) == MOTECH_OK, "a camera in the projection");
    float wall_bones[2][16];
    translation(wall_bones[0], 0.0f, 0.0f, 0.0f);
    translation(wall_bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState room = plain_state(0);
    room.level = true;
    Test_Check(R_ModelDraw(model, 0, wall_bones, 2, &room) == MOTECH_OK, "a wall of the level");
    for (int i = 0; i < BODIES; ++i) {
        float bones[2][16];
        translation(bones[0], 1000.0f * (float)i, 0.0f, 0.0f);
        translation(bones[1], 1000.0f * (float)i, 0.0f, 0.0f);
        R_ModelState s = plain_state(0);
        s.caster = 100u + (uint64_t)i;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a body in a row");
    }
    /* The display stands at the first body, so its view would choose the wrong ones. */
    const float display[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 10};
    Test_Check(R_ViewSet(0, display, identity) == MOTECH_OK, "the view of the display");
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_LightSet *set = packet.list.passes[0].lights;
    Test_Check(set && set->tile_count == TILES, "Low has sixteen tiles");
    for (size_t i = 0; set && i < set->tile_count; ++i) {
        Test_Check(set->tiles[i].caster > 1.0f, "the farthest body has no tile");
        for (size_t k = 0; k < i; ++k)
            Test_Check(set->tiles[i].offset[0] != set->tiles[k].offset[0] || set->tiles[i].offset[1] != set->tiles[k].offset[1],
                       "each tile has its own place");
    }
    R_FramePacketFree(&packet);
    R_RigClear();
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/**
 * The parts of a split fighter are rigid models of one bone, each drawn as a body of its own. Under Dynamic every part takes a
 * shadow tile at every tier, and with the shadows off or under Authentic none does.
 */
static void test_gib_parts_cast(void) {
    enum { PARTS = 6 };
    static const struct {
        int mode, quality;
        size_t tiles;
        const char *what;
    } rows[] = {{R_LIGHT_MODE_DYNAMIC, R_SHADOW_LOW, PARTS, "Low casts every part"},
                {R_LIGHT_MODE_DYNAMIC, R_SHADOW_MEDIUM, PARTS, "Medium casts every part"},
                {R_LIGHT_MODE_DYNAMIC, R_SHADOW_HIGH, PARTS, "High casts every part"},
                {R_LIGHT_MODE_DYNAMIC, R_SHADOW_OFF, 0, "no part casts with the shadows off"},
                {R_LIGHT_MODE_AUTHENTIC, R_SHADOW_HIGH, 0, "no part casts under Original lighting"}};
    Fixture f;
    fixture_init(&f);
    f.model.part_count = 1;
    f.model.bone_count = 1;
    f.parts[0].index_count = 6;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 10};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; ++row) {
        R_LightsReset();
        R_LightsSetMode(rows[row].mode);
        R_LightsSetShadowQuality(rows[row].quality);
        R_RigSet(&k_sunny);
        frame_open();
        Test_Check(R_ViewSet(0, folded, identity) == MOTECH_OK, "a camera in the projection");
        float bones[1][16];
        translation(bones[0], 0.0f, 0.0f, 0.0f);
        R_ModelState room = plain_state(0);
        room.level = true;
        Test_Check(R_ModelDraw(model, 0, bones, 1, &room) == MOTECH_OK, "a wall of the level");
        uint8_t records[PARTS][64]; /* the game names a part by the address of its matrix record */
        for (int i = 0; i < PARTS; ++i) {
            translation(bones[0], 40.0f * (float)i, 0.0f, 0.0f);
            R_ModelState s = plain_state(0);
            s.caster = (uint64_t)(uintptr_t)records[i];
            Test_Check(R_ModelDraw(model, 0, bones, 1, &s) == MOTECH_OK, "a part of a split fighter");
        }
        R_FramePacket packet = {0};
        frame_close(&packet);
        /* Draws that cast nothing may join into fewer passes. */
        size_t drawn = 0;
        for (size_t n = 0; n < packet.list.pass_count; ++n)
            drawn += packet.list.passes[n].mesh.index_count;
        Test_Check(drawn == (size_t)(PARTS + 1) * 6, "every part is drawn");
        Test_Check(rows[row].tiles == 0 || packet.list.pass_count == PARTS + 1, "every part that casts is a pass of its own");
        const R_LightSet *set = packet.list.passes[0].lights;
        Test_Check((set ? set->tile_count : 0u) == rows[row].tiles, rows[row].what);
        for (size_t n = 0; n < packet.list.pass_count && rows[row].tiles == 0; ++n)
            Test_Check(packet.list.passes[n].shadow_caster == 0, rows[row].what);
        for (int i = 0; i < PARTS && rows[row].tiles != 0; ++i) {
            const uint32_t caster = packet.list.passes[i + 1].shadow_caster;
            Test_Check(caster != 0, rows[row].what);
            size_t own = 0;
            for (size_t t = 0; set && t < set->tile_count; ++t)
                own += (uint32_t)set->tiles[t].caster == caster ? 1u : 0u;
            Test_Check(own == 1, "a part has a tile of its own");
            for (int k = 0; k < i; ++k)
                Test_Check(packet.list.passes[k + 1].shadow_caster != caster, "no two parts are one body");
        }
        R_FramePacketFree(&packet);
        R_RigClear();
    }
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/** Gives the placement of the square of the fixture as a flat square with its corner at a place. */
static void flat_square(float m[16], float x, float y, float z, float side, bool up, bool mirrored) {
    const float along = up == mirrored ? side : -side; /* where the second axis of the square goes along z */
    const float placed[16] = {side, 0, 0, 0, 0, 0, along, 0, 0, up ? 1.0f : -1.0f, 0, 0, x, y, along < 0.0f ? z + side : z, 1};
    memcpy(m, placed, sizeof placed);
}

/** The pieces of a small level with a platform: its floor, the bottom and the top of the platform. */
enum { YARD = 1, UNDERSIDE, TOPSIDE };
enum { YARD_PIECES = TOPSIDE };

/**
 * Draws a frame of the level with the platform and a crowd before it.
 *
 * @param model The square.
 * @param at Placement of each piece.
 * @param fighters How many fighters stand there.
 * @param lift Whether a platform that moves hangs there, drawn right after the pieces.
 * @param packet Receives the frame.
 */
static void yard_frame(R_ModelHandle model, const float (*at)[16], int fighters, bool lift, R_FramePacket *packet) {
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 40};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    R_WorldForget();
    for (uint32_t piece = YARD; piece <= YARD_PIECES; ++piece) {
        R_ModelState wall = plain_state(0);
        wall.level = true;
        wall.bake = piece;
        uint32_t prop = 0;
        Test_Check(R_WorldAdd(model, 0, at[piece], &wall, &prop) == MOTECH_OK, "a piece of the yard");
    }
    Test_Check(R_WorldBuild() == MOTECH_OK, "the yard builds");
    frame_open();
    Test_Check(R_ViewSet(0, folded, identity) == MOTECH_OK, "a view of the yard");
    const R_ModelState frame = plain_state(0);
    Test_Check(R_WorldDraw(&frame) == MOTECH_OK, "the yard draws");
    if (lift) {
        float bones[2][16];
        translation(bones[0], 500.0f, 0.0f, 0.0f);
        translation(bones[1], 500.0f, 0.0f, 0.0f);
        R_ModelState s = plain_state(0);
        s.caster = 99;
        R_ModelElevated(true);
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a lift over the yard");
        R_ModelElevated(false);
    }
    for (int i = 0; i < fighters; ++i) {
        float bones[2][16];
        translation(bones[0], (float)i * 3.0f, 0.0f, 0.0f);
        translation(bones[1], (float)i * 3.0f, 0.0f, 0.0f);
        R_ModelState s = plain_state(0);
        s.caster = 100u + (uint64_t)i;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter in the yard");
    }
    frame_close(packet);
}

/** Counts the tiles of one caster. */
static uint32_t tiles_of(const R_LightSet *set, uint32_t caster, const MoTechShadowTile **last) {
    uint32_t count = 0;
    for (size_t t = 0; set && t < set->tile_count; ++t)
        if ((uint32_t)set->tiles[t].caster == caster) {
            *last = &set->tiles[t];
            ++count;
        }
    return count;
}

/** Tells whether the light of a tile falls straight down: its depth grows with nothing but the way down. */
static bool falls_down(const MoTechShadowTile *tile) {
    const float *m = tile->world_to_clip;
    return near(m[2], 0.0f) && near(m[10], 0.0f) && m[6] < 0.0f;
}

/** Tells whether a tile reaches a place, and leaves the whole shadow there. */
static bool whole_at(const MoTechShadowTile *tile, float x, float y, float z) {
    MoTechVec3 uv;
    if (!motech_shadow_project(tile, (MoTechVec3){x, y, z}, (MoTechVec3){0.0f, 1.0f, 0.0f}, &uv))
        return false;
    const float depth = (uv.z + tile->depth_bias) * tile->far_plane;
    return depth <= tile->far_plane - tile->throw_length * 0.25f;
}

/** Checks the tile of a still platform 300 units wide and 300 over its floor at -400: its shadow is the floor right under it. */
static void platform_tile_check(const MoTechShadowTile *tile) {
    static constexpr float FLOOR = -400.0f, EDGE = 149.0f, STOREY = 150.0f;
    Test_Check(near(tile->strength, 1.0f) && tile->light == 0.0f, "the tile holds the light without a lamp, all of it");
    Test_Check(falls_down(tile), "the shadow falls straight down, so it lies on the floor under the platform");
    for (int corner = 0; corner < 4; ++corner) {
        const float x = (unsigned)corner & 1u ? EDGE : -EDGE, z = (unsigned)corner & 2u ? EDGE : -EDGE;
        Test_Check(whole_at(tile, x, FLOOR, z), "and is whole at each corner of it");
        MoTechVec3 uv;
        Test_Check(!motech_shadow_project(tile, (MoTechVec3){x, FLOOR - STOREY, z}, (MoTechVec3){0.0f, 1.0f, 0.0f}, &uv),
                   "but reaches no storey below");
    }
}

/**
 * A still platform of the level casts one shadow down to the floor under Dynamic at every quality, also over a crowd that would
 * take every tile, and the rest of the level casts none. Under Authentic and without shadows it is a wall like any other.
 */
static void test_still_platform(void) {
    Fixture f;
    fixture_init(&f);
    f.model.part_count = 1;
    f.parts[0].index_count = 6;
    f.model.bone_count = 0; /* a piece of a level has no bones, and a model with some is always lit as a body */
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Pack_LightProfile profile = {0};
    profile.level.exposure = profile.level.ceiling = 1.0f;
    profile.level.rim_direction = (MoTechVec3){0.0f, -1.0f, 0.0f};
    Test_Check(motech_light_style_find("clean-directional", &profile.level.style), "the style is known");
    Pack_BakedLight bake = small_bake();
    free(bake.pieces);
    bake.piece_count = YARD_PIECES;
    bake.pieces = calloc(YARD_PIECES, sizeof *bake.pieces);
    Test_Check(bake.pieces && light_set(&profile, &bake) == MOTECH_OK, "the level takes its light");
    float at[YARD_PIECES + 1][16];
    flat_square(at[YARD], -2000.0f, -400.0f, -2000.0f, 4000.0f, true, false);
    flat_square(at[UNDERSIDE], -150.0f, -100.0f, -150.0f, 300.0f, false, false);
    flat_square(at[TOPSIDE], -150.0f, -50.0f, -150.0f, 300.0f, true, true); /* a mirrored piece still looks up */
    for (uint32_t piece = YARD; piece <= YARD_PIECES; ++piece)
        Test_Check(R_ModelWallsAdd(model, at[piece], piece) == MOTECH_OK, "the walls of the yard");

    static const uint32_t budgets[R_SHADOW_LEVELS] = {[R_SHADOW_LOW] = 16, [R_SHADOW_MEDIUM] = 36, [R_SHADOW_HIGH] = 64};
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    for (int quality = R_SHADOW_LOW; quality < R_SHADOW_LEVELS; ++quality)
        for (int fighters = 0; fighters <= 80; fighters += 80) {
            R_LightsSetShadowQuality(quality);
            R_FramePacket packet = {0};
            yard_frame(model, (const float (*)[16])at, fighters, fighters == 0, &packet);
            const R_Pass *passes = packet.list.passes;
            Test_Check(passes[YARD - 1].shadow_caster == 0 && passes[TOPSIDE - 1].shadow_caster == 0, "only the platform casts");
            const uint32_t caster = passes[UNDERSIDE - 1].shadow_caster;
            Test_Check(caster != 0 && !passes[UNDERSIDE - 1].body, "the platform casts and stays a wall");
            const R_LightSet *set = passes[0].lights;
            const MoTechShadowTile *tile = nullptr;
            Test_Check(tiles_of(set, caster, &tile) == 1, "it has one tile, in a crowd too");
            Test_Check(set->tile_count <= budgets[quality], "the budget of the tier holds");
            if (tile)
                platform_tile_check(tile);
            const MoTechShadowTile *other = nullptr;
            Test_Check(tiles_of(set, passes[YARD_PIECES].shadow_caster, &other) == 1 && other, "the lift or a fighter has one too");
            const float taken = fighters == 0 ? 1.0f : R_REST_BODY / R_REST_PLATFORM;
            Test_Check(other && near(other->strength, taken) && falls_down(other) == (fighters == 0),
                       "a lift darkens the floor under it as a still platform, and a fighter less and on a slant");
            R_FramePacketFree(&packet);
        }
    for (int plain = 0; plain < 2; ++plain) {
        R_LightsSetMode(plain ? R_LIGHT_MODE_AUTHENTIC : R_LIGHT_MODE_DYNAMIC);
        R_LightsSetShadowQuality(plain ? R_SHADOW_HIGH : R_SHADOW_OFF);
        R_FramePacket packet = {0};
        yard_frame(model, (const float (*)[16])at, 0, false, &packet);
        for (size_t p = 0; p < packet.list.pass_count; ++p)
            Test_Check(packet.list.passes[p].shadow_caster == 0, "nothing of the level casts without shadows or under Authentic");
        R_FramePacketFree(&packet);
    }
    R_LevelLightForget();
    R_LevelLightClear();
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/** A caster that hangs or moves over a floor throws its shadow 8 metres down and more, a fighter as far as before. */
static void test_elevated_throws_far(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    const float folded[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, 0, 10};
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetShadowQuality(R_SHADOW_LOW);
    R_RigSet(&k_sunny);
    frame_open();
    Test_Check(R_ViewSet(0, folded, identity) == MOTECH_OK, "a camera in the projection");
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState room = plain_state(0);
    room.level = true;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &room) == MOTECH_OK, "a wall of the level");
    R_ModelState s = plain_state(0);
    s.caster = 1;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a fighter");
    s.caster = 2;
    R_ModelElevated(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a lift");
    R_ModelElevated(false);
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_LightSet *set = packet.list.passes[0].lights;
    Test_Check(set && set->tile_count == 2, "both take a tile");
    for (size_t i = 0; set && i < set->tile_count; ++i) {
        const bool lift = set->tiles[i].caster > 1.5f;
        Test_Check(lift ? set->tiles[i].throw_length >= 540.0f : set->tiles[i].throw_length == 250.0f,
                   "only the lift throws far");
    }
    R_FramePacketFree(&packet);
    R_RigClear();
    R_LightsReset();
    view_with(0, 0.0f, 0.0f);
    R_ModelRelease(model);
}

/**
 * Every preview shades itself in a row of its own. Under Dynamic a pickup is lit and takes its tile after the fighters, and a
 * clear part of it glows by itself. Under Authentic no light stands in for the original, so only a preview has a tile.
 */
static void test_self_shadow(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_Rig rig = {.ambient = {0.5f, 0.5f, 0.5f},
                       .lights = {{.type = R_RIG_DIRECTIONAL, .color = {1.0f, 1.0f, 1.0f}, .intensity = 1.0f,
                                   .direction = {0.0f, -1.0f, 0.0f}, .shadow = true}},
                       .light_count = 1};
    R_ModelState bay = plain_state(0), item = plain_state(0), fighter = plain_state(0);
    bay.preview = true;
    bay.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                .diffuse_direction = {0.0f, 0.6f, 0.8f}};
    item.pickup = true;
    item.caster = 600;
    fighter.caster = 601;
    for (int dynamic = 0; dynamic < 2; ++dynamic) {
        R_LightsReset();
        R_LightsSetMode(dynamic ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC);
        R_LightsSetShadowQuality(R_SHADOW_LOW);
        R_RigSet(&rig);
        frame_open();
        for (uint64_t n = 0; n < 2; ++n) {
            bay.caster = 500 + n;
            Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a preview");
        }
        Test_Check(R_ModelDraw(model, 0, bones, 2, &item) == MOTECH_OK, "a pickup");
        Test_Check(R_ModelDraw(model, 0, bones, 2, &fighter) == MOTECH_OK, "a fighter");
        item.blend = R_BLEND_ALPHA;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &item) == MOTECH_OK, "the glass of a pickup");
        item.blend = R_BLEND_NONE;
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *pass = packet.list.passes;
        const R_LightSet *set = pass[0].lights;
        if (!dynamic) {
            Test_Check(set && set->light_count == 0 && set->rig_count == 0, "under Authentic no light is added");
            Test_Check(set && set->preview_count == 2 && set->tile_count == 2, "only the previews cast, each on itself");
            Test_Check(set && set->atlas_side == 1024, "the previews have the larger map of Low");
            Test_Check(set && !set->soft, "and a hard edge");
            for (uint32_t n = 0; n < 2; ++n)
                Test_Check(pass[n].lit && !pass[n].rig && pass[n].own_shadow == 1u + n && pass[n].shadow_caster == 1u + n &&
                               set->tiles[n].light == (float)n && set->tiles[n].caster == (float)(1u + n),
                           "a preview reads the tile that holds itself and no other");
            for (size_t i = 2; i < packet.list.pass_count; ++i)
                Test_Check(pass[i].own_shadow == 0 && !pass[i].pickup && !pass[i].self_lit, "and nothing else is marked");
        } else {
            Test_Check(packet.list.pass_count == 5 && set && set->light_count == 1 && set->preview_count == 2 && set->soft &&
                           set->atlas_side == 1024 && set->tile_count == 4,
                       "each body has a tile and each preview a row");
            for (uint32_t n = 0; n < 2; ++n)
                Test_Check(pass[n].lit && !pass[n].rig && pass[n].own_shadow == 2u + n && pass[n].shadow_caster == 1u + n &&
                               set->tiles[2u + n].light == (float)(1u + n) && set->tiles[2u + n].caster == (float)(1u + n),
                           "a preview reads the tile that holds itself and no other");
            Test_Check(set->tiles[0].caster == 4.0f && set->tiles[1].caster == 3.0f, "the fighter comes before the pickup");
            Test_Check(pass[2].rig && pass[2].pickup && !pass[2].self_lit && pass[2].body, "the level lights the pickup");
            Test_Check(pass[4].rig && pass[4].self_lit && !pass[4].pickup && pass[4].shadow_caster == 0,
                       "its glass glows and casts nothing");
        }
        R_FramePacketFree(&packet);
    }
    /* With the shadows off nothing shades itself. */
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a preview with the shadows off");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.passes[0].own_shadow == 0, "a preview with the shadows off has no row");
    R_FramePacketFree(&packet);
    R_RigClear();
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * The light behind a preview reaches the shader with the eye of the bay, also under Authentic with the shadows off, and no vertex
 * colour holds it. A draw of the world, a surface that is its own light and a flat view have none.
 */
static void test_light_behind(void) {
    static const struct {
        bool preview, eye;
        R_ColorMix mix;
        float rim, want;
        const char *what;
    } rows[] = {{true, true, R_MIX_MODULATE, 0.75f, 0.75f, "a preview keeps the light behind it"},
                {true, true, R_MIX_MODULATE, 0.0f, 0.0f, "a preview with none has none"},
                {false, true, R_MIX_MODULATE, 0.75f, 0.0f, "a draw of the world has none"},
                {true, true, R_MIX_TEXEL, 0.75f, 0.0f, "a surface that is its own light has none"},
                {true, false, R_MIX_MODULATE, 0.75f, 0.0f, "a view without an eye has none"}};
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    float bones[2][16], flat[16], modelview[16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_MatrixIdentity(flat);
    const float deep[16] = {[0] = 1.0f, [5] = 1.0f, [10] = -1.0f, [11] = -1.0f, [14] = -2.0f};
    translation(modelview, -3.0f, -4.0f, -500.0f);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    float plain = 0.0f;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        Test_Check(R_ViewSet(0, rows[i].eye ? deep : flat, modelview) == MOTECH_OK, "a view is set");
        R_ModelState bay = plain_state(0);
        bay.preview = rows[i].preview;
        bay.mix = rows[i].mix;
        bay.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                    .diffuse_direction = {0.0f, 0.6f, 0.8f}, .rim = rows[i].rim, .rim_direction = {0.0f, 0.6f, -0.8f}};
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a draw");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *pass = packet.list.passes;
        Test_Check(near(pass->lighting.rim, rows[i].want), rows[i].what);
        const bool outlined = pass->outline == 1u && pass->lights && pass->lights->outline_count == 1;
        Test_Check(rows[i].want > 0.0f ? outlined : pass->outline == 0, "and the light behind has an outline to show on");
        if (rows[i].want > 0.0f) {
            Test_Check(pass->lit && pass->ui && pass->mesh.normals && pass->own_shadow == 0, "it is lit with no light and no shadow in the frame");
            Test_Check(fabsf(pass->eye[0] - 3.0f) < 0.01f && fabsf(pass->eye[1] - 4.0f) < 0.01f && fabsf(pass->eye[2] - 500.0f) < 0.01f,
                       "and seen from where its bay is");
            plain = pass->mesh.vertices[0].color[0];
        } else if (i == 1) {
            Test_Check(!pass->lit && near(pass->mesh.vertices[0].color[0], plain), "the vertex colours are those of no light behind");
        }
        R_FramePacketFree(&packet);
    }
    /* The shader reads the light behind from the pass, so draws with other ones do not join. */
    Test_Check(R_ViewSet(0, deep, modelview) == MOTECH_OK, "a view is set");
    R_ModelState bay = plain_state(0);
    bay.preview = true;
    bay.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .rim_direction = {0.0f, 0.6f, -0.8f}};
    frame_open();
    for (int i = 0; i < 3; ++i) {
        bay.lights.rim = i == 2 ? 0.25f : 0.75f;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a draw");
    }
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 2 && near(packet.list.passes[1].lighting.rim, 0.25f), "only draws of one light behind join");
    R_FramePacketFree(&packet);
    view_with(0, 0.0f, 0.0f);
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * Each preview with a light behind it has one outline, which all of its draws share. The outline is the same bit for bit with the
 * shadows on and off and under both kinds of light, so no setting changes where the light behind shows. It takes no shadow tile.
 */
static void test_outline_settings(void) {
    static const struct {
        int mode, shadows;
    } settings[] = {{R_LIGHT_MODE_AUTHENTIC, R_SHADOW_OFF}, {R_LIGHT_MODE_AUTHENTIC, R_SHADOW_HIGH},
                    {R_LIGHT_MODE_DYNAMIC, R_SHADOW_OFF}, {R_LIGHT_MODE_DYNAMIC, R_SHADOW_LOW},
                    {R_LIGHT_MODE_DYNAMIC, R_SHADOW_HIGH}};
    static constexpr uint32_t BAYS = 3;
    static MoTechLightRow first[BAYS * R_OUTLINE_ROWS];
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    float bones[2][16], modelview[16];
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const float deep[16] = {[0] = 1.0f, [5] = 1.0f, [10] = -1.0f, [11] = -1.0f, [14] = -2.0f};
    translation(modelview, 0.0f, 0.0f, -5.0f);
    R_ModelState bay = plain_state(0);
    bay.preview = true;
    bay.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                .diffuse_direction = {0.0f, 0.6f, 0.8f}, .rim = 0.75f, .rim_direction = {0.0f, 0.6f, -0.8f}};
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; ++i) {
        R_LightsReset();
        R_LightsSetMode(settings[i].mode);
        R_LightsSetShadowQuality(settings[i].shadows);
        Test_Check(R_ViewSet(0, deep, modelview) == MOTECH_OK, "a view is set");
        frame_open();
        for (uint32_t n = 0; n < 2 * BAYS; ++n) {
            const uint32_t place = n / 2;
            bay.caster = 700 + place;
            translation(bones[0], (float)place, 0.0f, 0.0f);
            Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a preview in two draws");
        }
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_LightSet *set = packet.list.passes[0].lights;
        Test_Check(set && set->outline_count == BAYS && packet.list.pass_count == BAYS,
                   "each preview has one outline and joins its draws");
        for (uint32_t n = 0; n < BAYS; ++n)
            Test_Check(packet.list.passes[n].outline == 1u + n, "and names it");
        const bool casts = settings[i].shadows != R_SHADOW_OFF;
        Test_Check(set->preview_count == (casts ? BAYS : 0u) && set->tile_count == (casts ? BAYS : 0u),
                   "it has the tile of its own light and no second one");
        const MoTechLightRow *outlines = set->lights + set->light_count + set->preview_count;
        if (i == 0)
            memcpy(first, outlines, sizeof first);
        Test_Check(memcmp((const uint8_t *)first, (const uint8_t *)outlines, sizeof first) == 0,
                   "the outlines are the same at every setting");
        R_FramePacketFree(&packet);
    }
    float cells[R_OUTLINE_CELLS * R_OUTLINE_CELLS], most = 0.0f;
    memcpy(cells, first + 1, sizeof cells);
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; ++i)
        most = fmaxf(most, cells[i]);
    Test_Check(most > 0.0f, "and the body covers a part of the picture");
    view_with(0, 0.0f, 0.0f);
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * A solid preview takes no alpha blend from its state or its material, so it writes depth and casts on itself. Its texels
 * with no alpha stay open, and a part that adds its light keeps doing so.
 */
static void test_solid_preview(void) {
    Fixture f;
    fixture_init(&f);
    f.materials[0].blend_mode = R_BLEND_ALPHA;
    f.materials[1].blend_mode = R_BLEND_ADDITIVE;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState bay = plain_state(0);
    bay.preview = true;
    bay.zbuffer = true;
    bay.caster = 500;
    bay.prim[3] = 100;
    bay.lights = (R_LightState){.enabled = true, .ambient = {0.2f, 0.2f, 0.2f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                .diffuse_direction = {0.0f, 0.6f, 0.8f}};
    R_LightsReset();
    R_LightsSetShadowQuality(R_SHADOW_LOW);
    for (int solid = 0; solid < 2; ++solid) {
        bay.solid = solid != 0;
        R_FramePacket body_frame = {0}, glow_frame = {0};
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &bay) == MOTECH_OK, "a blended part of a preview");
        frame_close(&body_frame);
        frame_open();
        Test_Check(R_ModelDraw(model, 1, bones, 2, &bay) == MOTECH_OK, "a glowing part of a preview");
        frame_close(&glow_frame);
        const R_Pass *pass = body_frame.list.passes;
        const R_DrawState *body = pass->draw_states;
        Test_Check(glow_frame.list.passes->draw_states->blend_mode == R_BLEND_ADDITIVE,
                   "a part that adds its light keeps doing so");
        if (solid) {
            Test_Check(body->blend_mode == R_BLEND_NONE && body->depth_write && body->prim_color[3] == 1.0f,
                       "a solid part hides what is behind it");
            Test_Check(body->alpha_compare == R_ALPHA_COMPARE_THRESHOLD && near(body->alpha_cutoff, 1.0f / 255.0f),
                       "its texels with no alpha stay open");
            Test_Check(pass->shadow_caster == 1u && pass->own_shadow == 1u, "and it shades itself");
        } else {
            Test_Check(body->blend_mode == R_BLEND_ALPHA && pass->shadow_caster == 0, "a clear part casts nothing");
        }
        R_FramePacketFree(&body_frame);
        R_FramePacketFree(&glow_frame);
    }
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * A cutout part keeps its cut while it is drawn as it is. A draw that blends, as a fade does, drops no more than the clear
 * texels, so the part fades instead of vanishing halfway.
 */
static void test_cutout_fades(void) {
    Fixture f;
    fixture_init(&f);
    f.materials[0].alpha_mode = R_ALPHA_MASK;
    f.materials[0].alpha_cutoff = 0.5f;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    static const struct {
        R_BlendMode blend;
        float cutoff;
        const char *what;
    } rows[] = {{R_BLEND_NONE, 0.5f, "a cutout part cuts at its own cutoff"},
                {R_BLEND_ALPHA, 1.0f / 255.0f, "a fading cutout part cuts its clear texels alone"}};
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        R_ModelState state = plain_state(0);
        state.blend = rows[i].blend;
        R_FramePacket packet = {0};
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &state) == MOTECH_OK, "a cutout part draws");
        frame_close(&packet);
        const R_DrawState *drawn = packet.list.passes->draw_states;
        Test_Check(drawn->alpha_compare == R_ALPHA_COMPARE_THRESHOLD && near(drawn->alpha_cutoff, rows[i].cutoff),
                   rows[i].what);
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
}

/**
 * The body of a shooter names the lights it fired, no other body does, and a light on the weapon alone lifts its limit.
 */
static void test_own_shots(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_ModelState s = plain_state(0);
    const float white[3] = {1.0f, 1.0f, 1.0f};
    const R_Shot flash = {.strength = 3.0f, .size = 0.4f, .range = 7.0f, .flags = R_LIGHT_MUZZLE, .life = 0.05f, .held = true};
    R_Shot hand = flash;
    hand.held = false;
    hand.flags |= R_LIGHT_VIEWMODEL;

    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddShot(1u, 0u, (const float[3]){0.0f, 0.0f, 9.0f}, &hand, white, 1.0f);
    R_LightsAddShot(2u, 5u, (const float[3]){0.0f, 0.0f, 3.0f}, &flash, white, 1.0f);
    R_LightsAddShot(3u, 6u, (const float[3]){200.0f, 0.0f, 3.0f}, &flash, white, 1.0f);
    R_LightsCommitFrame();
    frame_open();
    R_ModelShooter(6u);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the body of a shooter");
    R_ModelShooter(0);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a body that fired nothing");
    R_ModelWeaponSet(true);
    R_ModelShooter(6u);
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "the weapon in the hand");
    R_ModelShooter(0);
    R_ModelWeaponSet(false);
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 3, "a body that fired joins no other");
    const R_Pass *pass = packet.list.passes;
    const R_LightSet *set = pass[0].lights;
    Test_Check(set && set->world_light_count == set->rig_count + set->room_count + 2u &&
                   set->light_count == set->world_light_count + 1u,
               "the light of the weapon comes last");
    Test_Check(pass[0].own_shots == 2u && pass[1].own_shots == 0 && pass[2].own_shots == 0,
               "only the shooter names its shot, and the weapon in the hand takes all of it");
    Test_Check(set && set->weapon_lift > 0.1f && set->weapon_lift < 0.2f, "the weapon shows more light");
    R_FramePacketFree(&packet);
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * The light of a flag gives a body beside it a shadow tile.
 */
static void test_flag_light_casts(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState casting = plain_state(0);
    casting.caster = 77;
    const float eye[3] = {0.0f, 0.0f, 10.0f};
    const R_PropPlace flag = {.kind = R_PROP_FLAG, .base = {50.0f, 0.0f, 0.0f}, .source = 1u};

    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    R_LightsBeginFrame();
    R_LightsSetCamera(eye, (const float[3]){0.0f, 0.0f, -1.0f});
    Test_Check(R_PropLightsEmit(eye, &flag, 1) == 1, "the flag shines");
    R_LightsCommitFrame();

    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &casting) == MOTECH_OK, "a body beside the flag");
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_LightSet *set = packet.list.passes[0].lights;
    Test_Check(set && set->world_light_count == set->rig_count + set->room_count + 1u, "one dynamic light");
    Test_Check(set && set->tile_count == 1 && set->tiles[0].light == (float)(set->world_light_count - 1u) &&
                   set->tiles[0].caster == 1.0f,
               "the body casts from the flag's light");
    R_FramePacketFree(&packet);
    R_LightsReset();
    R_ModelRelease(model);
}

/**
 * The lights of the frame and the shadow of a body reach lit passes, and the weapon pass sees every light.
 */
static void test_lights(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_ModelState s = plain_state(0);
    R_ModelState casting = s;
    casting.caster = 77;

    R_LightsReset();
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0, 0, 10}, (const float[3]){0, 0, -1});
    /* A light nearer to a body than its own size casts nothing, so this one stands away from it. */
    R_LightsAdd(1.0f, 1.0f, 100.0f, 200.0f, 1.0f, 0.5f, 0.2f, 1.0f, R_LIGHT_ROCKET | R_LIGHT_SHADOW);
    R_LightsAdd(0.0f, 0.0f, 3.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE);
    R_LightsCommitFrame();

    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &casting) == MOTECH_OK, "a world pass");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 1, bones, 2, &casting) == MOTECH_OK, "a weapon pass");
    R_ModelWeaponSet(false);
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 2, "two passes");
    const R_Pass *world = &packet.list.passes[0], *weapon = &packet.list.passes[1];
    Test_Check(world->lit && world->lights && world->mesh.normals && !world->weapon_pass, "the world pass is lit");
    const R_LightSet *lit = world->lights;
    Test_Check(lit->light_count == 2 && lit->world_light_count == 1 && lit->rig_count == 0,
               "the world light comes first and then the viewmodel light, with no sun of ours");
    Test_Check(((uint32_t)lit->lights[0].flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) == 0, "a shadow light casts");
    Test_Check(((uint32_t)lit->lights[1].flags & (uint32_t)MOTECH_LIGHT_NO_SHADOW) != 0, "a viewmodel light casts nothing");
    Test_Check(world->shadow_caster == 1 && weapon->shadow_caster == 0, "the body casts and the viewer's own weapon does not");
    Test_Check(lit->tile_count >= 1 && lit->atlas_side == 2048 && lit->tiles[0].caster == 1.0f,
               "the shadow of the body travels with the pass");
    Test_Check(near(world->lights->camera[2], 10.0f), "the camera of the highlight travels with the pass");
    Test_Check(weapon->lit && weapon->weapon_pass, "the weapon pass is lit by every light");
    Test_Check(world->body && !weapon->body, "a boned model rolls its light off and the weapon has its own highlight");
    for (uint32_t i = 0; i < world->mesh.vertex_count; ++i) {
        const float *n = world->mesh.normals[i];
        Test_Check(near(sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1.0f) && near(n[2], 1.0f),
                   "normals are unit and face the triangle");
    }
    R_FramePacketFree(&packet);

    /* A model with no bones is scenery or an item and keeps the whole light. */
    f.model.bone_count = 0;
    f.parts[1].bone = 0;
    const R_ModelHandle item = R_ModelRegister(&f.model);
    float world_matrix[16];
    translation(world_matrix, 0.0f, 0.0f, 0.0f);
    frame_open();
    Test_Check(R_ModelDrawStatic(item, world_matrix, &s) == MOTECH_OK, "an item pass");
    frame_close(&packet);
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        Test_Check(packet.list.passes[i].lit && !packet.list.passes[i].body, "an item pass is lit and is no body");
    R_FramePacketFree(&packet);
    R_ModelRelease(item);

    /* Each shadow tier reaches the passes with a real map, and Off has none. */
    for (int tier = R_SHADOW_OFF; tier <= R_SHADOW_HIGH; ++tier) {
        R_LightsSetShadowQuality(tier);
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &casting) == MOTECH_OK, "a draw at a shadow tier");
        frame_close(&packet);
        const R_LightSet *set = packet.list.passes[0].lights;
        Test_Check(set && set->shadow_quality == (uint32_t)tier &&
                       (set->tile_count > 0) == (tier != R_SHADOW_OFF) &&
                       (set->atlas_side >= 512) == (tier != R_SHADOW_OFF),
                   "the tier travels with the pass");
        R_FramePacketFree(&packet);
    }

    /* With the weapon and prop lights and the shadows off a pass is not lit, the weapon pass among them. */
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a draw with lights off");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "a weapon draw with lights off");
    R_ModelWeaponSet(false);
    R_ModelHeldSet(true);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a flash at the muzzle");
    R_ModelHeldSet(false);
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw after it");
    frame_close(&packet);
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        Test_Check(!packet.list.passes[i].lit, "no lights, no lit pass");
    size_t held = 0;
    for (size_t i = 0; i < packet.list.pass_count; ++i)
        held += packet.list.passes[i].held;
    Test_Check(held > 0 && !packet.list.passes[0].held && !packet.list.passes[packet.list.pass_count - 1].held,
               "the weapon and its flash are held to the camera with no light on them, and the world is not");
    R_FramePacketFree(&packet);

    /* The weapon switch alone lights the weapon pass with no light in the frame, for its key light. */
    /* A reset drops the afterglow of the earlier lights, so the frame holds none. */
    R_LightsReset();
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw with no light");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "a weapon draw with no light");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 2 && !packet.list.passes[0].lit && packet.list.passes[1].lit &&
                   packet.list.passes[1].weapon_pass && packet.list.passes[1].mesh.normals,
               "only the weapon pass keeps its key light");
    R_FramePacketFree(&packet);

    /* With the level rig on and the weapon switch off, the world takes the rig and the weapon keeps its baked shade. */
    const R_Rig rig = {.ambient = {0.5f, 0.5f, 0.5f}};
    R_RigSet(&rig);
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetWeaponLighting(0);
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw under the rig");
    R_ModelWeaponSet(true);
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "a weapon draw beside the rig");
    R_ModelWeaponSet(false);
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 2 && packet.list.passes[0].rig && !packet.list.passes[1].lit &&
                   !packet.list.passes[1].rig,
               "the level switch does not light the weapon");
    R_FramePacketFree(&packet);

    /* A wall is kept between frames. A switch of the light shades it anew at once: the light of the original, then the paint
     * alone, then the light of the original again. */
    R_ModelState wall = plain_state(0);
    wall.level = true;
    wall.lights = (R_LightState){.enabled = true, .ambient = {0.25f, 0.25f, 0.25f}};
    for (int turn = 0; turn < 3; ++turn) {
        R_LightsSetMode(turn == 1 ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC);
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &wall) == MOTECH_OK, "a wall");
        frame_close(&packet);
        const float shows = packet.list.passes[0].mesh.vertices[0].color[0];
        Test_Check(packet.list.pass_count == 1 && near(shows, turn == 1 ? 1.0f : 0.25f), "the wall shows the light of its frame");
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_LightsReset();
}

/**
 * Vertex lighting: a draw with a light state shades the lit vertices by ambient plus diffuse, a zero authored normal
 * takes the ambient term alone, and a draw with no light state leaves every colour as stored.
 */
static void test_vertex_lighting(void) {
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 0}, {0, 0, 2}, {0, 0, 1}};
    f.model.normals = authored;
    f.vertices[0].color[0] = 0.5f;
    f.vertices[1].color[0] = 0.5f;
    f.vertices[1].color[1] = 0.25f;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "a model with authored normals registers");
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);

    R_ModelState s = plain_state(0);
    s.lights = (R_LightState){.enabled = true,
                              .ambient = {0.25f, 0.25f, 0.25f},
                              .diffuse_color = {0.5f, 0.5f, 1.0f},
                              .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a draw with a light state");
    s.lights.diffuse_direction[2] = -1.0f;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a draw lit from behind");
    s.lights.enabled = false;
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a draw with no light state");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count == 1 &&
                   packet.list.passes[0].mesh.index_count == 9,
               "three draws of one look are one batch");
    const R_Vertex *facing = packet.list.passes[0].mesh.vertices;
    Test_Check(near(facing[0].color[0], 0.5f * 0.75f) && near(facing[0].color[1], 1.0f * 0.75f) &&
                   near(facing[0].color[2], 1.0f),
               "a lit vertex facing the light takes ambient plus diffuse per channel, clamped at one");
    Test_Check(near(facing[1].color[0], 0.5f * 0.25f) && near(facing[1].color[1], 0.25f * 0.25f) &&
                   near(facing[1].color[2], 0.25f),
               "a zero normal in a part its draw lights takes the ambient term");
    Test_Check(near(facing[2].color[0], 1.0f * 0.75f) && near(facing[2].color[3], 1.0f),
               "an authored normal is normalised and alpha is untouched");
    const R_Vertex *behind = facing + 3;
    Test_Check(near(behind[0].color[0], 0.5f * 0.25f) && near(behind[0].color[2], 0.25f),
               "a vertex facing away keeps only the ambient term");
    const R_Vertex *unlit = facing + 6;
    Test_Check(near(unlit[0].color[0], 0.5f) && near(unlit[0].color[1], 1.0f) && near(unlit[1].color[1], 0.25f),
               "with no light state the stored vertex colours reach the pass untouched");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);

    static const uint32_t stored[2] = {PACK_PART_CPU_LIT, PACK_PART_UNSHADED};
    s.lights.enabled = true;
    for (int i = 0; i < 2; ++i) {
        f.parts[0].flags = stored[i];
        const R_ModelHandle kept = R_ModelRegister(&f.model);
        Test_Check(kept != R_MODEL_INVALID, "a model with a stored colour registers");
        frame_open();
        Test_Check(R_ModelDraw(kept, 0, bones, 2, &s) == MOTECH_OK, "a draw over a stored colour");
        packet = (R_FramePacket){0};
        frame_close(&packet);
        const R_Vertex *held = packet.list.passes[0].mesh.vertices;
        Test_Check(near(held[1].color[0], 0.5f) && near(held[1].color[1], 0.25f) && near(held[1].color[2], 1.0f),
                   "a stored colour stays under the light");
        R_FramePacketFree(&packet);
        R_ModelRelease(kept);
    }
}

/**
 * Owner poses for 1 to 32 players, each with its own view: a built frame draws the newest one, and a paused frame holds.
 */
static void test_owner_poses(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    R_InterpGlobalReset();
    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        for (int p = 1; p <= PLAYERS; ++p)
            for (uint32_t bone = 0; bone < 2; ++bone) {
                float pose[16];
                translation(pose, (float)p * 10.0f + (float)tick * 10.0f, (float)bone, 0.0f);
                R_InterpGlobalRecord(1000u + (uint64_t)p, R_INTERP_ACTOR_BONE, bone, 1, 0, pose, R_INTERP_FLAG_NONE);
            }
    }
    float given[2][16];
    translation(given[0], -999.0f, 0.0f, 0.0f);
    translation(given[1], -999.0f, 0.0f, 0.0f);

    for (int players = 1; players <= PLAYERS; players = players < 4 ? players + 1 : players * 2) {
        R_FramePacket packet = {0};
        frame_open();
        for (int p = 1; p <= players; ++p) {
            view_with(p - 1, 0.0f, -(float)p);
            const R_ModelState s = plain_state(1000u + (uint64_t)p);
            Test_Check(R_ModelDraw(model, 0, given, 2, &s) == MOTECH_OK, "a tracked part draws");
        }
        frame_close(&packet);
        Test_Check(packet.list.pass_count == (size_t)players, "one pass per player");
        for (int p = 1; p <= players; ++p) {
            const float *m = packet.list.passes[p - 1].projection.matrix;
            Test_Check(near(packet.list.passes[p - 1].mesh.vertices[0].position[0], (float)p * 10.0f + 10.0f),
                       "the pose is the newest one, never a blend with the one before");
            Test_Check(near(m[13], -(float)p), "the pass uses the view of its own player");
        }
        R_FramePacketFree(&packet);
    }

    /* A draw with no published pose is refused. */
    const R_ModelState s1 = plain_state(1001);
    R_FramePacket packet = {0};
    view_with(0, 0.0f, 0.0f);
    frame_open();
    const R_ModelState nobody = plain_state(777);
    Test_Check(R_ModelDraw(model, 0, given, 2, &nobody) == MOTECH_ERR_NOT_FOUND, "an owner with no pose is refused");
    const R_ModelState untracked = plain_state(0);
    Test_Check(R_ModelDraw(model, 0, given, 2, &untracked) == MOTECH_OK, "owner zero draws the matrices given");
    frame_close(&packet);
    Test_Check(near(packet.list.passes[0].mesh.vertices[0].position[0], -999.0f), "an untracked draw is not interpolated");
    R_FramePacketFree(&packet);

    /* A paused game runs no tick. Every frame draws the same bytes, and a held tick that publishes the pose again
     * changes nothing. */
    unsigned char first[3 * sizeof(R_Vertex)];
    for (int picture = 0; picture < 64; ++picture) {
        if (picture == 32) {
            for (uint32_t bone = 0; bone < 2; ++bone) {
                float again[16];
                translation(again, 20.0f, (float)bone, 0.0f);
                R_InterpGlobalRecord(1001, R_INTERP_ACTOR_BONE, bone, 1, 0, again, R_INTERP_FLAG_NONE);
            }
        }
        frame_open();
        Test_Check(R_ModelDraw(model, 0, given, 2, &s1) == MOTECH_OK, "a frozen picture draws");
        frame_close(&packet);
        if (picture == 0)
            memcpy(first, packet.list.passes[0].mesh.vertices, sizeof first);
        Test_Check(memcmp(first, (const unsigned char *)packet.list.passes[0].mesh.vertices, sizeof first) == 0,
                   "a frozen frame replays the same bytes");
        R_FramePacketFree(&packet);
    }

    /* A cut owner snaps: no smear between the old place and the new one. */
    R_InterpGlobalCutOwner(1002);
    R_InterpGlobalBeginTick();
    float far_pose[16];
    translation(far_pose, 5000.0f, 0.0f, 0.0f);
    R_InterpGlobalRecord(1002, R_INTERP_ACTOR_BONE, 0, 1, 0, far_pose, R_INTERP_FLAG_NONE);
    frame_open();
    const R_ModelState cut = plain_state(1002);
    Test_Check(R_ModelDraw(model, 0, given, 2, &cut) == MOTECH_OK, "a cut owner draws");
    frame_close(&packet);
    Test_Check(near(packet.list.passes[0].mesh.vertices[0].position[0], 5000.0f), "a cut owner shows no smear");
    R_FramePacketFree(&packet);
}

/**
 * A ribbon fades through the textures of its play with the setting on and shows its own with it off.
 *
 * @param fan Four vertices.
 * @param first A registered texture.
 */
static void ribbon_plays(const R_Vertex fan[4], R_TextureHandle first) {
    const uint8_t other[4] = {9, 9, 9, 255};
    const R_TextureHandle second = R_RegisterTexture(1, 1, other);
    const R_MaterialSpec spec = R_MaterialDefault(second);
    const R_MaterialHandle material = R_RegisterMaterial(&spec);
    R_ModelState s = plain_state(0);
    s.play = (R_ImagePlay){.images = {first, second, second}, .place = 0.25f, .rate = 0.5f};
    for (int on = 0; on < 2; ++on) {
        R_ModelTextureInterpSet(on != 0);
        Test_Check(R_ModelTextureInterp() == (on != 0), "the setting is read back");
        frame_open();
        Test_Check(R_RibbonDraw(fan, 4, material, &s) == MOTECH_OK, "a ribbon that plays draws");
        R_FramePacket played = {0};
        frame_close(&played);
        const R_MaterialImages shown = R_MaterialShown(&played.list.passes[0].mesh.materials[0], 1.0f);
        Test_Check(on ? shown.texture == first && shown.next_texture == second && near(shown.share, 0.75f)
                      : shown.texture == second && shown.share == 0.0f,
                   "a ribbon fades with the setting alone");
        R_FramePacketFree(&played);
    }
    R_ModelTextureInterpSet(false);
    frame_open();
    s.play.images[2] = R_TEXTURE_NONE;
    Test_Check(R_RibbonDraw(fan, 4, material, &s) == MOTECH_ERR_NOT_FOUND, "a play through no texture is refused");
    s.play.rate = R_PLAY_RATE_MAX + 1.0f;
    Test_Check(R_RibbonDraw(fan, 4, material, &s) == MOTECH_ERR_INVALID, "a play too fast to fade is refused");
    R_FramePacket none = {0};
    frame_close(&none);
    R_FramePacketFree(&none);
}

/**
 * The sky and the ribbon.
 */
static void test_sky_and_ribbon(void) {
    view_with(0, 0.0f, -7.0f);
    const R_ModelState s = plain_state(0);
    R_Vertex fan[4];
    memset(fan, 0, sizeof fan);
    for (int i = 0; i < 4; ++i)
        fan[i].color[0] = fan[i].color[1] = fan[i].color[2] = fan[i].color[3] = 1.0f;
    fan[1].position[0] = 1.0f;
    fan[2].position[1] = 1.0f;
    fan[3].position[0] = -1.0f;
    const uint8_t texel[16] = {1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255};
    R_RegistryClear();
    const R_TextureHandle sky = R_RegisterTexture(2, 2, texel);
    R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    spec.state.blend_mode = R_BLEND_ALPHA;
    const R_MaterialHandle ribbon = R_RegisterMaterial(&spec);

    frame_open();
    Test_Check(R_SkyDraw(fan, 2, sky, &s) == MOTECH_ERR_INVALID, "a sky of two vertices is refused");
    Test_Check(R_SkyDraw(fan, 4, sky, &s) == MOTECH_OK, "a sky fan draws");
    Test_Check(R_RibbonDraw(fan, 4, ribbon, &s) == MOTECH_OK, "a ribbon draws");
    Test_Check(R_RibbonDraw(fan, 4, R_MATERIAL_INVALID, &s) == MOTECH_ERR_NOT_FOUND, "a ribbon with no material is refused");
    Test_Check(R_RibbonDraw(fan, 2, ribbon, &s) == MOTECH_ERR_INVALID, "a ribbon of two vertices is refused");
    /* More triangles than 32 bit indices can name, refused before a vertex past the array is read. */
    Test_Check(R_RibbonDraw(fan, UINT32_MAX, ribbon, &s) == MOTECH_ERR_INVALID &&
                   R_SkyDraw(fan, UINT32_MAX / 3u + 3u, sky, &s) == MOTECH_ERR_INVALID,
               "a strip past the index range is refused");
    R_ModelState soft = s;
    soft.soft = 30.0f;
    Test_Check(R_RibbonDraw(fan, 4, ribbon, &soft) == MOTECH_ERR_INVALID, "a soft draw that covers all behind it is refused");
    soft.blend = R_BLEND_MULTIPLY;
    Test_Check(R_RibbonDraw(fan, 4, ribbon, &soft) == MOTECH_ERR_INVALID, "a soft draw whose alpha hides nothing is refused");
    soft.blend = R_BLEND_ALPHA;
    soft.zbuffer = false;
    Test_Check(R_RibbonDraw(fan, 4, ribbon, &soft) == MOTECH_ERR_INVALID, "a soft draw over everything is refused");
    soft.zbuffer = true;
    soft.soft = -1.0f;
    Test_Check(R_RibbonDraw(fan, 4, ribbon, &soft) == MOTECH_ERR_INVALID, "a fade that is no length is refused");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 2, "a sky and a ribbon are two passes");
    Test_Check(packet.list.passes[1].draw_states[0].soft == 0.0f, "a ribbon ends hard unless it asks");
    ribbon_plays(fan, sky);
    const R_Pass *dome = &packet.list.passes[0], *strip = &packet.list.passes[1];
    Test_Check(dome->mesh.index_count == 6 && !dome->draw_states[0].depth_write && !dome->draw_states[0].depth_test,
               "the sky is a fan that writes no depth");
    Test_Check(near(dome->projection.matrix[13], 0.0f), "the sky follows the camera, so the view's translation is gone");
    Test_Check(near(strip->projection.matrix[13], -7.0f), "a ribbon is placed by the whole view");
    Test_Check(strip->mesh.index_count == 6 && strip->draw_states[0].blend_mode == R_BLEND_ALPHA,
               "a ribbon strip is two triangles with its material's blend");
    R_FramePacketFree(&packet);
}

/**
 * Verifies per-vertex skinning on a part spanning multiple bones.
 */
static void test_multibone_part(void) {
    Fixture f;
    fixture_init(&f);
    uint16_t vbones[4] = {0, 1, 0, 1};
    f.model.vertex_bones = vbones;
    f.parts[0].bone = 0;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "multi-bone model registers");

    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 10.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 20.0f, 0.0f);
    const R_ModelState s = plain_state(0);

    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 1, &s) == MOTECH_ERR_INVALID, "multi-bone draw refuses missing bone");
    float bad[2][16];
    memcpy(bad, bones, sizeof bad);
    bad[1][12] = NAN;
    Test_Check(R_ModelDraw(model, 0, bad, 2, &s) == MOTECH_ERR_INVALID, "multi-bone draw refuses non-finite bone");
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "multi-bone part draws");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1, "multi-bone part is one pass");
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->vertex_count == 3, "multi-bone part keeps three vertices");
    Test_Check(near(mesh->vertices[0].position[0], 10.0f) && near(mesh->vertices[0].position[1], 0.0f),
               "vertex 0 follows bone 0");
    Test_Check(near(mesh->vertices[1].position[0], 1.0f) && near(mesh->vertices[1].position[1], 20.0f),
               "vertex 1 follows bone 1");
    Test_Check(near(mesh->vertices[2].position[0], 10.0f) && near(mesh->vertices[2].position[1], 1.0f),
               "vertex 2 follows bone 0");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/** Storage of a model of two square shells of 100 units, each on a bone and in a part of its own. */
typedef struct Shells {
    R_Vertex vertices[8];
    uint16_t indices[12];
    Pack_ModelPart parts[2];
    R_MaterialDef material;
    Pack_Model model;
} Shells;

/**
 * Fills the two shells.
 *
 * @param s Shells to fill.
 */
static void shells_init(Shells *s) {
    *s = (Shells){0};
    const float corner[4][2] = {{0, 0}, {100, 0}, {0, 100}, {100, 100}};
    const uint16_t index[6] = {0, 1, 2, 1, 3, 2};
    for (int i = 0; i < 8; ++i) {
        s->vertices[i] = (R_Vertex){.color = {1.0f, 1.0f, 1.0f, 1.0f}};
        memcpy(s->vertices[i].position, corner[i % 4], sizeof corner[0]);
    }
    for (int i = 0; i < 12; ++i)
        s->indices[i] = (uint16_t)(index[i % 6] + i / 6 * 4);
    s->parts[0] = (Pack_ModelPart){.first_index = 0, .index_count = 6, .bone = 0};
    s->parts[1] = (Pack_ModelPart){.first_index = 6, .index_count = 6, .bone = 1};
    s->model = (Pack_Model){.vertices = s->vertices, .vertex_count = 8, .indices = s->indices, .index_count = 12,
                            .parts = s->parts, .part_count = 2, .materials = &s->material, .material_count = 1,
                            .bone_count = 2};
}

/** What one part of a model drew: its indices and how far its corners reach up and down. */
typedef struct Reach {
    size_t indices;
    float low, high;
} Reach;

/**
 * Draws one part in a frame of its own and measures it.
 *
 * @param model Model to draw.
 * @param part Its part.
 * @param bones The two bones.
 * @param level True to draw it as a level prop.
 * @return What it drew.
 */
static Reach part_reach(R_ModelHandle model, uint32_t part, const float (*bones)[16], bool level) {
    R_ModelState state = plain_state(0);
    state.level = level;
    frame_open();
    Test_Check(R_ModelDraw(model, part, bones, 2, &state) == MOTECH_OK, "the part draws");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1, "in one pass");
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Reach out = {.indices = mesh->index_count, .low = INFINITY, .high = -INFINITY};
    for (size_t i = 0; i < mesh->index_count; ++i) {
        const float *at = mesh->vertices[mesh->indices[i]].position;
        out.low = fminf(out.low, at[1]);
        out.high = fmaxf(out.high, at[1]);
    }
    R_FramePacketFree(&packet);
    return out;
}

/**
 * Moves the second shell: its lower rim runs from x 25 to 75 in the plane of the first shell.
 *
 * @param s Shells.
 * @param y Where its lower rim lies. The upper rim of the first shell lies at 100.
 */
static void shells_part(Shells *s, float y) {
    for (int i = 4; i < 8; ++i) {
        s->vertices[i].position[0] = 25.0f + s->vertices[i].position[0] * 0.5f;
        s->vertices[i].position[1] += y;
    }
}

/**
 * The short rim of one shell lies along the middle of the long rim of another, 0.3 units off, as the housing of a gun lies on
 * its barrel. The two rims get a lip of two faces on their own bone, so the shells overlap in every pose. The other rims are
 * outline and keep their place. The same model as a level piece draws the faces of the pack alone.
 */
static void test_part_lips(void) {
    Shells s;
    shells_init(&s);
    shells_part(&s, 100.3f);
    const R_ModelHandle model = R_ModelRegister(&s.model);
    Test_Check(model != R_MODEL_INVALID, "a model of two shells registers");
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    for (int pose = 0; pose < 2; ++pose) {
        const float lift = (float)pose * 40.0f;
        translation(bones[0], 0.0f, lift, 0.0f);
        translation(bones[1], 0.0f, lift, 0.0f);
        const Reach under = part_reach(model, 0, bones, false), over = part_reach(model, 1, bones, false);
        Test_Check(under.indices == 12 && over.indices == 12, "each of the two rims gets two faces");
        Test_Check(under.high > over.low, "the lips overlap where the shells leave a gap");
        Test_Check(under.high < lift + 100.6f && over.low > lift + 99.7f, "a lip reaches a small share of the size");
        Test_Check(near(under.low, lift) && near(over.high, lift + 200.3f), "a rim that ends in the open keeps its place");
    }
    const Reach level = part_reach(model, 0, bones, true);
    Test_Check(level.indices == 6, "a level piece draws no lip, so it keeps the corners of its bake");
    R_ModelRelease(model);

    s.material.blend_mode = R_BLEND_ALPHA;
    const R_ModelHandle glass = R_ModelRegister(&s.model);
    Test_Check(glass != R_MODEL_INVALID && part_reach(glass, 0, bones, false).indices == 6, "a see through part gets no lip");
    R_ModelRelease(glass);
}

/**
 * Rims that do not run along each other are outline: one out of reach, one that stands on the other with an end, and one that
 * begins where the other ends.
 */
static void test_part_lips_outline(void) {
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    view_with(0, 0.0f, 0.0f);
    static const char *const what[3] = {"a rim out of reach gets no lip", "a rim that stands on another gets no lip",
                                        "a rim that begins where another ends gets no lip"};
    for (int i = 0; i < 3; ++i) {
        Shells s;
        shells_init(&s);
        shells_part(&s, i == 0 ? 105.0f : 100.0f);
        if (i == 1) /* only the corner at x 25 stays on the first shell */
            s.vertices[5].position[1] += 30.0f;
        for (int v = 4; i == 2 && v < 8; ++v)
            s.vertices[v].position[0] += 75.0f;
        const R_ModelHandle model = R_ModelRegister(&s.model);
        Test_Check(model != R_MODEL_INVALID && part_reach(model, 0, bones, false).indices == 6 &&
                       part_reach(model, 1, bones, false).indices == 6,
                   what[i]);
        R_ModelRelease(model);
    }
}

/**
 * A lip closes the join of two shells. A model of one shell has no join, and a closed shell has no rim.
 */
static void test_part_lips_none(void) {
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    view_with(0, 0.0f, 0.0f);

    Shells s;
    shells_init(&s);
    s.model.part_count = 1;
    s.model.index_count = 6;
    const R_ModelHandle lone = R_ModelRegister(&s.model);
    Test_Check(lone != R_MODEL_INVALID && part_reach(lone, 0, bones, false).indices == 6, "a model of one shell gets no lip");
    R_ModelRelease(lone);

    shells_init(&s);
    R_Vertex corners[8];
    uint16_t faces[24];
    const uint16_t closed[12] = {0, 1, 2, 0, 3, 1, 1, 3, 2, 2, 3, 0};
    memcpy(corners, s.vertices, sizeof corners);
    corners[3].position[2] = corners[7].position[2] = 50.0f;
    for (int i = 0; i < 24; ++i)
        faces[i] = (uint16_t)(closed[i % 12] + i / 12 * 4);
    s.parts[0].index_count = s.parts[1].index_count = s.parts[1].first_index = 12;
    s.model.vertices = corners;
    s.model.indices = faces;
    s.model.index_count = 24;
    const R_ModelHandle solid = R_ModelRegister(&s.model);
    Test_Check(solid != R_MODEL_INVALID && part_reach(solid, 0, bones, false).indices == 12, "a closed shell gets no lip");
    R_ModelRelease(solid);
}

/**
 * Two cartridge wall pieces, placed a cell apart, miss each other by 0.2 units: a half width of 146 at scale 0.35 is 51.1
 * against the lattice's 51.2. As level props their shared edge is one position, bit for bit, and a corner far from the
 * lattice stays where the placement put it.
 */
static void test_level_weld(void) {
    Fixture f;
    fixture_init(&f);
    const float corner[3][3] = {{-146.0f, 0.0f, 0.0f}, {146.0f, 0.0f, 0.0f}, {-146.0f, 77.0f, 0.0f}};
    for (int i = 0; i < 3; ++i)
        memcpy(f.vertices[i].position, corner[i], sizeof corner[i]);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the wall piece registers");
    view_with(0, 0.0f, 0.0f);
    float west[1][16], east[1][16];
    translation(west[0], 0.0f, 0.0f, 0.0f);
    translation(east[0], 102.4f, 0.0f, 0.0f);
    west[0][0] = west[0][5] = west[0][10] = 0.35f;
    east[0][0] = east[0][5] = east[0][10] = 0.35f;

    for (int level = 0; level <= 1; ++level) {
        R_ModelState s = plain_state(0);
        s.level = level != 0;
        frame_open();
        Test_Check(R_ModelDraw(model, 0, west, 1, &s) == MOTECH_OK && R_ModelDraw(model, 0, east, 1, &s) == MOTECH_OK,
                   "two wall pieces draw");
        R_FramePacket packet = {0};
        frame_close(&packet);
        Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.vertex_count == 6, "as one pass");
        const R_Vertex *v = packet.list.passes[0].mesh.vertices;
        const float west_edge = fmaxf(v[0].position[0], fmaxf(v[1].position[0], v[2].position[0]));
        const float east_edge = fminf(v[3].position[0], fminf(v[4].position[0], v[5].position[0]));
        const float top = fmaxf(v[0].position[1], fmaxf(v[1].position[1], v[2].position[1]));
        if (level)
            Test_Check(west_edge == east_edge, "level pieces share their edge exactly, so no pixel falls between");
        else
            Test_Check(east_edge - west_edge > 0.19f, "a model that is no level prop is drawn where it is placed");
        Test_Check(near(top, 77.0f * 0.35f), "a corner far from the lattice stays");
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
}

/**
 * Two turned pieces of one nominal size, as a cartridge octagon has: a floor of half width 256 at scale 0.299992 (76.8)
 * and walls of half width 293 at scale 0.262487 (76.91), both turned about 45 degrees off the level axes. Their corners
 * lie off the level lattice, so only the weld in each piece's own frame brings them together.
 */
static void test_level_weld_turned(void) {
    Fixture f;
    fixture_init(&f);
    const float corner[3][3] = {{256.0f, 256.0f, 0.0f}, {293.0f, 293.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    for (int i = 0; i < 3; ++i)
        memcpy(f.vertices[i].position, corner[i], sizeof corner[i]);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the turned piece registers");
    view_with(0, 0.0f, 0.0f);
    const float turn = 45.45f * 3.14159265f / 180.0f, scales[2] = {0.299992f, 0.262487f};
    float placed[2][1][16];
    for (int piece = 0; piece < 2; ++piece) {
        float *m = placed[piece][0];
        R_MatrixIdentity(m);
        m[0] = m[5] = cosf(turn) * scales[piece];
        m[1] = sinf(turn) * scales[piece];
        m[4] = -m[1];
        m[10] = scales[piece];
        m[12] = -563.2f;
        m[13] = 153.6f;
    }
    R_ModelState s = plain_state(0);
    s.level = true;
    frame_open();
    Test_Check(R_ModelDraw(model, 0, placed[0], 1, &s) == MOTECH_OK &&
                   R_ModelDraw(model, 0, placed[1], 1, &s) == MOTECH_OK,
               "two turned pieces draw");
    R_FramePacket packet = {0};
    frame_close(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.vertex_count == 6, "as one pass");
    const R_Vertex *v = packet.list.passes[0].mesh.vertices;
    /* the floor's corner is vertex 0 of the first draw, the walls' corner vertex 1 of the second */
    Test_Check(hypotf(v[0].position[0] - v[4].position[0], v[0].position[1] - v[4].position[1]) < 0.001f,
               "the turned corners meet");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/** A piece of the kept level test: where it stands and the light it asks for. */
typedef struct LevelPiece {
    float bones[1][16];
    uint8_t light[4][3];
} LevelPiece;

/** Tells whether two vertices hold the same bits, compared as words since floats have no unique representation. */
static bool same_vertex_bits(const R_Vertex *a, const R_Vertex *b) {
    uint32_t first[sizeof(R_Vertex) / sizeof(uint32_t)], second[sizeof(R_Vertex) / sizeof(uint32_t)];
    static_assert(sizeof first == sizeof(R_Vertex), "a vertex is whole words");
    memcpy(first, a, sizeof first);
    memcpy(second, b, sizeof second);
    return memcmp(first, second, sizeof first) == 0;
}

/**
 * Checks one drawn level piece against the arithmetic of a piece placed and shaded for this draw alone, bit for bit.
 *
 * @param f Fixture the model came from.
 * @param piece The piece.
 * @param v The three drawn vertices of part 0.
 */
static void level_piece_check(const Fixture *f, const LevelPiece *piece, const R_Vertex *v) {
    for (int i = 0; i < 3; ++i) {
        R_Vertex want = f->vertices[i];
        R_WeldPlace(piece->bones[0], f->vertices[i].position, want.position);
        for (int k = 0; k < 3; ++k)
            want.color[k] *= (float)piece->light[i][k] / 255.0f;
        Test_Check(same_vertex_bits(&want, &v[i]), "a kept level piece is the piece placed for the draw, bit for bit");
    }
}

/**
 * Level pieces over many frames and four views: pieces that stand, pieces that move, light that flickers, one piece in two
 * lights in one frame and frames that show no level. Every draw shows what placing it afresh would show.
 */
static void test_level_kept(void) {
    /* More pieces than the renderer has buckets at first, and an absence past the frames it keeps a piece for. */
    enum { PIECES = 300, FRAMES = 145, VIEWS = 4, LEAVE = 8, RETURN = 137 };
    Fixture f;
    fixture_init(&f);
    uint32_t slots[4] = {0, 1, 2, 3};
    f.model.lit_slots = slots;
    f.model.lit_count = 4;
    f.parts[0].flags = PACK_PART_CPU_LIT;
    f.vertices[1].position[0] = 146.0f;
    f.vertices[2].position[1] = 77.0f;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the level piece registers");
    static LevelPiece pieces[PIECES];
    for (int i = 0; i < PIECES; ++i) {
        translation(pieces[i].bones[0], (float)i * 25.6f, (float)(i % 7) * 5.12f, 0.1f);
        pieces[i].bones[0][0] = pieces[i].bones[0][5] = 0.35f;
        memset(pieces[i].light, 10 + i % 200, sizeof pieces[i].light);
    }
    for (int frame = 0; frame < FRAMES; ++frame) {
        const bool away = frame >= LEAVE && frame < RETURN;
        pieces[3].bones[0][12] = (float)frame;
        pieces[4].light[1][2] = (uint8_t)frame;
        frame_open();
        for (int view = 0; view < VIEWS; ++view) {
            view_with(view, (float)view, 0.0f);
            for (int i = 0; i < (away ? 1 : PIECES); ++i) {
                R_ModelState s = plain_state(0);
                s.level = true;
                s.vertex_light = (const uint8_t(*)[3])pieces[i].light;
                s.vertex_light_count = 4;
                Test_Check(R_ModelDraw(model, 0, pieces[i].bones, 1, &s) == MOTECH_OK, "a level piece draws");
            }
        }
        LevelPiece other = pieces[5];
        memset(other.light, 200, sizeof other.light);
        R_ModelState s = plain_state(0);
        s.level = true;
        s.vertex_light = (const uint8_t(*)[3])other.light;
        s.vertex_light_count = 4;
        Test_Check(R_ModelDraw(model, 0, other.bones, 1, &s) == MOTECH_OK, "a piece draws in a second light");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const int each = away ? 1 : PIECES;
        Test_Check(packet.list.pass_count == VIEWS, "each view is one pass");
        for (int view = 0; view < VIEWS; ++view) {
            const R_Mesh *mesh = &packet.list.passes[view].mesh;
            Test_Check(mesh->vertex_count == (size_t)(each + (view == VIEWS - 1)) * 3u, "every piece is in its view");
            for (int i = 0; i < each; ++i)
                level_piece_check(&f, &pieces[i], &mesh->vertices[(size_t)i * 3u]);
        }
        level_piece_check(&f, &other, &packet.list.passes[VIEWS - 1].mesh.vertices[(size_t)each * 3u]);
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
}

/**
 * A released level model takes its kept pieces along: a new model in its slot, at the same place, shows its own vertices.
 * A dynamic light that comes on gives a piece kept without normals its normals.
 */
static void test_level_kept_model(void) {
    LevelPiece piece = {0};
    translation(piece.bones[0], 51.0f, 0.0f, 0.0f);
    memset(piece.light, 255, sizeof piece.light);
    view_with(0, 0.0f, 0.0f);
    for (int round = 0; round < 3; ++round) {
        Fixture f;
        fixture_init(&f);
        f.vertices[1].position[0] = (float)(round + 2);
        const R_ModelHandle model = R_ModelRegister(&f.model);
        Test_Check(model != R_MODEL_INVALID, "a level model registers");
        R_ModelState s = plain_state(0);
        s.level = true;
        for (int lit = 0; lit < 2; ++lit) {
            R_LightsReset();
            R_LightsBeginFrame();
            if (lit)
                R_LightsAdd(51.0f, 0.0f, 5.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_ROCKET);
            R_LightsCommitFrame();
            frame_open();
            Test_Check(R_ModelDraw(model, 0, piece.bones, 1, &s) == MOTECH_OK, "the piece draws");
            R_FramePacket packet = {0};
            frame_close(&packet);
            const R_Pass *pass = &packet.list.passes[0];
            level_piece_check(&f, &piece, pass->mesh.vertices);
            Test_Check(pass->lit == (lit == 1), "the light decides whether the pass is lit");
            if (lit)
                Test_Check(near(fabsf(pass->mesh.normals[0][2]), 1.0f), "and a lit piece has its normals");
            R_FramePacketFree(&packet);
        }
        R_ModelRelease(model);
    }
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsCommitFrame();
}

/**
 * A pass that names no texture of the table or holds a value that is not finite is refused also after a pass of the same
 * frame validated the table.
 */
static void test_checked_table(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    R_MatrixIdentity(bones[0]);
    R_MatrixIdentity(bones[1]);
    const R_ModelState s = plain_state(0);
    frame_open();
    Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "a textured pass validates the table");
    const R_Texture *table = nullptr;
    size_t count = 0;
    Test_Check(R_FrameTextures(&table, &count) == MOTECH_OK && count > 0, "the frame has a texture table");
    R_Vertex corners[3] = {{.color = {1, 1, 1, 1}}, {.position = {1, 0, 0}}, {.position = {0, 1, 0}}};
    const uint32_t indices[3] = {0, 1, 2};
    R_Material material = {.texture_index = 0};
    const R_Batch batch = {.index_count = 3};
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = corners, .vertex_count = 3, .indices = indices, .index_count = 3, .textures = table,
                         .texture_count = count, .materials = &material, .material_count = 1, .batches = &batch,
                         .batch_count = 1};
    Test_Check(R_FramePass(&pass) == MOTECH_OK, "a sound pass of the same table is taken");
    material.texture_index = (uint32_t)count;
    Test_Check(R_FramePass(&pass) != MOTECH_OK, "a texture past the table is refused");
    material.texture_index = 0;
    corners[2].uv[1] = NAN;
    Test_Check(R_FramePass(&pass) != MOTECH_OK, "a vertex that is not finite is refused");
    corners[2].uv[1] = 0.0f;
    Test_Check(R_FramePass(nullptr) != MOTECH_OK, "no pass is refused");
    R_FramePacket packet = {0};
    frame_close(&packet);
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/**
 * Fills a column major bone: a quarter turn about z, then a translation.
 *
 * @param m Receives the matrix.
 * @param x Translation along x.
 * @param y Translation along y.
 * @param z Translation along z.
 */
static void quarter_turn_z(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[0] = 0.0f;
    m[1] = 1.0f;
    m[4] = -1.0f;
    m[5] = 0.0f;
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

/**
 * Verifies the skinning convention with three bones that rotate, scale and translate: each vertex is placed by the column
 * major matrix of its own bone, the image of the x axis is the first column and the translation is the last column.
 */
static void test_multibone_rotation(void) {
    Fixture f;
    fixture_init(&f);
    uint16_t vbones[4] = {0, 1, 2, 1};
    f.model.vertex_bones = vbones;
    f.model.bone_count = 3;
    f.parts[0].bone = 0;
    f.parts[1].bone = 1;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "three-bone model registers");

    view_with(0, 0.0f, 0.0f);
    float bones[3][16];
    quarter_turn_z(bones[0], 5.0f, 0.0f, 0.0f);
    R_MatrixIdentity(bones[1]);
    bones[1][0] = bones[1][5] = bones[1][10] = 0.5f;
    bones[1][13] = 7.0f;
    quarter_turn_z(bones[2], 0.0f, 0.0f, 3.0f);
    const R_ModelState s = plain_state(0);

    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 3, &s) == MOTECH_OK, "the three-bone part draws");
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    Test_Check(mesh->vertex_count == 3, "the three-bone part keeps three vertices");
    Test_Check(near(mesh->vertices[0].position[0], 5.0f) && near(mesh->vertices[0].position[1], 0.0f) &&
                   near(mesh->vertices[0].position[2], 0.0f),
               "the origin vertex lands on the translation of bone 0");
    Test_Check(near(mesh->vertices[1].position[0], 0.5f) && near(mesh->vertices[1].position[1], 7.0f) &&
                   near(mesh->vertices[1].position[2], 0.0f),
               "the x vertex is halved and moved by bone 1");
    Test_Check(near(mesh->vertices[2].position[0], -1.0f) && near(mesh->vertices[2].position[1], 0.0f) &&
                   near(mesh->vertices[2].position[2], 3.0f),
               "the y vertex turns onto minus x by bone 2");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/**
 * The dynamic lights meet a wall and a floor that share an edge. A part the game lights keeps the flat normal of each
 * face, so the light stops at the corner. A part its draw lights keeps the shared vertices and the authored normals.
 */
static void test_sharp_corner(void) {
    Fixture f;
    fixture_init(&f);
    /* a wall in the plane z = 0, then a floor that leaves its lower edge toward +z */
    const float corner[4][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    float authored[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}};
    const uint16_t index[6] = {0, 1, 2, 0, 3, 1};
    for (int i = 0; i < 4; ++i)
        memcpy(f.vertices[i].position, corner[i], sizeof corner[i]);
    memcpy(f.indices, index, sizeof index);
    f.model.normals = authored;
    f.model.part_count = 1;
    f.parts[0].index_count = 6;
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_ModelState s = plain_state(0);
    static const uint32_t flags[3] = {PACK_PART_CPU_LIT, PACK_PART_UNSHADED, 0};
    for (int i = 0; i < 3; ++i) {
        f.parts[0].flags = flags[i];
        const R_ModelHandle model = R_ModelRegister(&f.model);
        Test_Check(model != R_MODEL_INVALID, "the corner registers");
        R_LightsReset();
        R_LightsBeginFrame();
        R_LightsAdd(0.0f, 1.0f, 1.0f, 100.0f, 1.0f, 0.2f, 0.1f, 1.0f, R_LIGHT_ROCKET);
        R_LightsCommitFrame();
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the corner draws");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Mesh *mesh = &packet.list.passes[0].mesh;
        Test_Check(mesh->normals != nullptr, "the light of the frame reaches the corner");
        if (flags[i] == 0) {
            Test_Check(mesh->vertex_count == 4 && near(mesh->normals[mesh->indices[3]][2], 1.0f),
                       "a part its draw lights shares the edge and keeps the authored normals");
        } else {
            Test_Check(mesh->vertex_count == 6, "the edge of a wall and a floor is split");
            for (int k = 0; k < 3; ++k)
                Test_Check(near(mesh->normals[mesh->indices[k]][2], 1.0f) &&
                               near(mesh->normals[mesh->indices[3 + k]][1], 1.0f),
                           "each face keeps its own flat normal, no light bleeds round the corner");
        }
        R_FramePacketFree(&packet);
        R_ModelRelease(model);
    }
    R_LightsReset();
}

/**
 * A lava light under a placement that mirrors the model. The flat normal of a face the game lights follows the winding
 * of the face as placed, so it turns round. The authored normal of a part its draw lights does not.
 */
static void test_mirrored_faces(void) {
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    uint16_t vertex_bones[4] = {0, 1, 0, 1};
    f.model.normals = authored;
    view_with(0, 0.0f, 0.0f);
    const R_ModelState s = plain_state(0);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsBeginFrame();
    R_LightsAdd(0.0f, 0.0f, 10.0f, 100.0f, 1.0f, 0.2f, 0.1f, 1.0f, R_LIGHT_LAVA);
    R_LightsCommitFrame();
    for (int skinned = 0; skinned < 2; ++skinned) {
        f.model.vertex_bones = skinned ? vertex_bones : nullptr;
        for (int lit = 0; lit < 2; ++lit) {
            f.parts[0].flags = lit ? PACK_PART_CPU_LIT : 0u;
            const R_ModelHandle model = R_ModelRegister(&f.model);
            Test_Check(model != R_MODEL_INVALID, "the face registers");
            for (int mirror = 0; mirror < 2; ++mirror) {
                float bones[2][16];
                translation(bones[0], 0.0f, 0.0f, 0.0f);
                bones[0][0] = mirror ? -1.0f : 1.0f;
                memcpy(bones[1], bones[0], sizeof bones[1]);
                frame_open();
                Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the face draws");
                R_FramePacket packet = {0};
                frame_close(&packet);
                const R_Pass *pass = &packet.list.passes[0];
                Test_Check(pass->lit, "the light reaches the face");
                for (uint32_t i = 0; i < pass->mesh.vertex_count; ++i) {
                    const float *n = pass->mesh.normals[i];
                    const float z = pass->model[2] * n[0] + pass->model[6] * n[1] + pass->model[10] * n[2];
                    Test_Check(near(z, lit && mirror ? -1.0f : 1.0f),
                               "only the face normal of a mirrored placement turns round");
                }
                R_FramePacketFree(&packet);
            }
            R_ModelRelease(model);
        }
    }
    R_LightsReset();
}

/**
 * Two faces that meet at 45 degrees light as one smooth surface, while the game's own shade of a part it lights keeps the
 * flat faces.
 */
static void test_crease_smoothing(void) {
    Fixture f;
    fixture_init(&f);
    const float bent[4][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -0.70710678f, 0.70710678f}};
    const uint16_t index[6] = {0, 1, 2, 0, 3, 1};
    for (int i = 0; i < 4; ++i)
        memcpy(f.vertices[i].position, bent[i], sizeof bent[i]);
    memcpy(f.indices, index, sizeof index);
    f.model.part_count = 1;
    f.parts[0].index_count = 6;
    f.parts[0].flags = PACK_PART_CPU_LIT;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "the bend registers");
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_ModelState s = plain_state(0);
    s.lights = (R_LightState){.enabled = true, .diffuse_color = {1.0f, 1.0f, 1.0f},
                              .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAdd(0.0f, 1.0f, 1.0f, 100.0f, 1.0f, 0.2f, 0.1f, 1.0f, R_LIGHT_ROCKET);
    R_LightsCommitFrame();
    frame_open();
    Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the bend draws");
    R_FramePacket packet = {0};
    frame_close(&packet);
    const R_Mesh *mesh = &packet.list.passes[0].mesh;
    const float *seam = mesh->normals[mesh->indices[0]];
    Test_Check(near(seam[1], 0.38268343f) && near(seam[2], 0.92387953f), "the seam takes the mean of its faces");
    Test_Check(near(mesh->vertices[mesh->indices[0]].color[0], 1.0f), "the game's shade keeps the flat face");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
    R_LightsReset();
}

/**
 * With Level Lighting Dynamic the level's rig lights the world passes, and no menu preview. Authentic draws no rig.
 */
static void test_level_rig(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_Rig rig = {.ambient = {0.4f, 0.25f, 0.125f}, .light_count = 2, .fog_near = 10.0f, .fog_far = 90.0f};
    rig.lights[0] = (R_RigLight){.type = R_RIG_DIRECTIONAL, .direction = {0.0f, -1.0f, 0.0f},
                                 .color = {1.0f, 0.5f, 0.25f}, .intensity = 2.0f, .shadow = true};
    rig.lights[1] = (R_RigLight){.type = R_RIG_POINT, .position = {1.0f, 2.0f, 3.0f}, .color = {1.0f, 1.0f, 1.0f},
                                 .intensity = 1.0f, .range = 200.0f};
    R_RigSet(&rig);
    for (int mode = R_LIGHT_MODE_AUTHENTIC; mode <= R_LIGHT_MODE_DYNAMIC; ++mode) {
        R_LightsReset();
        R_LightsSetMode(mode);
        R_LightsBeginFrame();
        R_LightsAdd(0.0f, 0.0f, 3.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_ROCKET);
        R_LightsCommitFrame();
        R_ModelState s = plain_state(0);
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw");
        s.overlay = true;
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a preview draw");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *world = &packet.list.passes[0], *preview = &packet.list.passes[packet.list.pass_count - 1];
        const bool dynamic = mode == R_LIGHT_MODE_DYNAMIC;
        Test_Check(world->rig == dynamic && !preview->rig, "only a Dynamic world pass takes the rig");
        Test_Check(world->lights->rig_on == dynamic && world->lights->rig_count == (dynamic ? 2u : 0u) &&
                       world->lights->light_count == (dynamic ? 3u : 1u),
                   "the rig lights head the light list");
        if (dynamic) {
            const MoTechLightRow *sun = &world->lights->lights[0], *lamp = &world->lights->lights[1];
            Test_Check(near(sun->inverse_range, 0.0f) && near(sun->radiance[0], 6.2831853f) && near(sun->direction[1], -1.0f),
                       "a directional light has no range, its colour carries its strength");
            Test_Check(near(lamp->inverse_range, 0.005f) && near(lamp->position[2], 3.0f) &&
                           near(lamp->outer_cosine, -2.0f),
                       "a point light is placed and is no spot");
            Test_Check(near(world->lights->rig_sky[1], 0.25f), "the ambient travels with the pass");
        }
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_ModelRelease(model);
    R_LightsReset();
}

/** Under a black or clear sky a lamp keeps its range, and a range past the pool of a lamp makes it reach farther and not brighter. */
static void test_rig_lamp_strength(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const float ranges[] = {0.5f * R_RIG_LAMP_POOL, R_RIG_LAMP_POOL, 2.0f * R_RIG_LAMP_POOL, 2.5f * R_RIG_LAMP_POOL};
    enum { LAMPS = sizeof ranges / sizeof ranges[0] };
    static const float skies[][3] = {{0.0f, 0.0f, 0.0f}, {0.9f, 0.95f, 1.0f}};
    for (size_t sky = 0; sky < sizeof skies / sizeof skies[0]; ++sky)
        for (int spot = 0; spot < 2; ++spot) {
            R_Rig rig = {.ambient = {0.2f, 0.2f, 0.2f}, .light_count = LAMPS, .fog_near = 10.0f, .fog_far = 90.0f};
            memcpy(rig.sky_top, skies[sky], sizeof rig.sky_top);
            memcpy(rig.sky_horizon, skies[sky], sizeof rig.sky_horizon);
            for (size_t i = 0; i < LAMPS; ++i)
                rig.lights[i] = (R_RigLight){.type = spot ? R_RIG_SPOT : R_RIG_POINT, .direction = {0.0f, -1.0f, 0.0f},
                                             .color = {1.0f, 1.0f, 1.0f}, .intensity = 1.0f, .range = ranges[i],
                                             .cone = spot ? 0.5f : 0.0f};
            R_RigSet(&rig);
            R_LightsReset();
            R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
            R_LightsBeginFrame();
            R_LightsCommitFrame();
            R_ModelState s = plain_state(0);
            frame_open();
            Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw under the lamps");
            R_FramePacket packet = {0};
            frame_close(&packet);
            const MoTechLightRow *row = packet.list.passes[0].lights->lights;
            const float full = row[1].radiance[0];
            Test_Check(full > 0.0f && fabsf(row[0].radiance[0] / full - 0.25f) < 1e-3f, "a short lamp is a weak one");
            for (size_t i = 0; i < LAMPS; ++i)
                Test_Check(fabsf(row[i].inverse_range * ranges[i] - 1.0f) < 1e-3f, "a lamp reaches as far as it states");
            for (size_t i = 2; i < LAMPS; ++i)
                Test_Check(fabsf(row[i].radiance[0] / full - 1.0f) < 1e-3f, "a long range makes no lamp brighter");
            R_FramePacketFree(&packet);
        }
    R_RigClear();
    R_ModelRelease(model);
    R_LightsReset();
}

/**
 * Under a mirrored placement the flat normals stay turned round for the dynamic lights, and the pass tells the rig to
 * read them outward.
 */
static void test_rig_reads_mirrored_faces_outward(void) {
    Fixture f;
    fixture_init(&f);
    f.parts[0].flags = PACK_PART_CPU_LIT;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    R_Rig rig = {.ambient = {1.0f, 1.0f, 1.0f}};
    R_RigSet(&rig);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    const R_ModelState s = plain_state(0);
    for (int mirror = 0; mirror < 2; ++mirror) {
        float bones[2][16];
        translation(bones[0], 0.0f, 0.0f, 0.0f);
        bones[0][0] = mirror ? -1.0f : 1.0f;
        memcpy(bones[1], bones[0], sizeof bones[1]);
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "the face draws under the rig");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *pass = &packet.list.passes[0];
        Test_Check(pass->rig && pass->rig_inward == (mirror != 0), "only a mirrored face is read the other way");
        Test_Check(near(pass->mesh.normals[0][2], mirror ? -1.0f : 1.0f), "the dynamic lights' normal is unchanged");
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_ModelRelease(model);
    R_LightsReset();
}

/** Under a rig a textured surface keeps the light of the original in its colours, where the shader reads its hue. */
static void test_rig_keeps_the_original_hue(void) {
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_Rig rig = {.ambient = {0.2f, 0.2f, 0.2f}};
    R_RigSet(&rig);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_ModelState s = plain_state(0);
    s.lights = (R_LightState){.enabled = true, .ambient = {0.25f, 0.5f, 0.125f}, .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    /* Part 1 has a texture and part 0 has none. */
    static const struct {
        uint32_t part;
        uint8_t prim;
        bool kept;
    } rows[] = {{1, 255, true}, {1, 128, false}, {0, 255, false}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        s.prim[0] = rows[i].prim;
        frame_open();
        Test_Check(R_ModelDraw(model, rows[i].part, bones, 2, &s) == MOTECH_OK, "a surface under the rig");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const float *color = packet.list.passes[0].mesh.vertices[0].color;
        Test_Check(near(color[0], rows[i].kept ? 0.25f : 1.0f) && near(color[1], rows[i].kept ? 0.5f : 1.0f),
                   "the shade stays where the shader takes the hue alone, and never dims a mixed colour twice");
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_ModelRelease(model);
    R_LightsReset();
}

/** Under the rig a mix with no shade term is self lit, and every shaded mix is lit by the rig. */
static void test_rig_leaves_self_lit_surfaces(void) {
    static const bool self_lit[R_MIX_COUNT] = {
        [R_MIX_FLAT] = true, [R_MIX_TEXEL] = true, [R_MIX_DUOTONE] = true, [R_MIX_DUOTONE_FADED] = true};
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_Rig rig = {.ambient = {0.5f, 0.5f, 0.5f}};
    R_RigSet(&rig);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    for (int mix = 0; mix < R_MIX_COUNT; ++mix) {
        R_ModelState s = plain_state(0);
        s.mix = (R_ColorMix)mix;
        frame_open();
        Test_Check(R_ModelDraw(model, 0, bones, 2, &s) == MOTECH_OK, "a world draw of the mix");
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *pass = &packet.list.passes[0];
        Test_Check(pass->rig && pass->self_lit == self_lit[mix], "only a mix with no shade term is self lit");
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_ModelRelease(model);
    R_LightsReset();
}

static int normal_loads;

/**
 * Image source: a map for images/world/mapped.png, a broken one for images/world/broken.png and none for the rest.
 *
 * @param user Unused.
 * @param path Pack path of the image.
 * @param out Receives the map.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT for the broken one or MOTECH_ERR_NOT_FOUND.
 */
static int normal_load(void *user, const char *path, Pack_Image *out) {
    if (strcmp(path, "images/world/broken.png") == 0)
        return MOTECH_ERR_FORMAT;
    if (strcmp(path, "images/world/mapped.png") != 0)
        return MOTECH_ERR_NOT_FOUND;
    ++normal_loads;
    return image_load(user, path, out);
}

/**
 * A normal map shows under Dynamic level lighting with bump maps on and nowhere else. A preview and a pickup scale their
 * own light by it, and a surface the level lights hands it to that light. A vertex with no normal then takes that of its faces.
 */
static void test_normal_maps(void) {
    const R_ModelImageSource mapped = {.load = image_load, .release = image_release, .normal = normal_load};
    const R_ModelImageSource plain = {.load = image_load, .release = image_release};
    normal_loads = 0;
    Test_Check(R_ModelBindImages(&mapped) == MOTECH_OK, "a source with maps binds");
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 0}, {0, 0, 1}, {0, 0, 1}};
    f.model.normals = authored;
    wall_name(&f, "images/world/broken.png");
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "a map that does not load is refused");
    wall_name(&f, "images/world/wall.png");
    const R_ModelHandle bare = R_ModelRegister(&f.model);
    wall_name(&f, "images/world/mapped.png");
    const R_ModelHandle model = R_ModelRegister(&f.model), twin = R_ModelRegister(&f.model);
    Test_Check(bare != R_MODEL_INVALID && model != R_MODEL_INVALID && twin != R_MODEL_INVALID && normal_loads == 1,
               "an image with a map loads it once, and one without needs none");
    const int length =
        snprintf(f.materials[1].normal_image, sizeof f.materials[1].normal_image, "images/world/named.png");
    Test_Check(length > 0 && (size_t)length < sizeof f.materials[1].normal_image, "the path of the map fits");
    wall_name(&f, "images/world/wall.png");
    const R_ModelHandle named = R_ModelRegister(&f.model);
    Test_Check(named != R_MODEL_INVALID && normal_loads == 1, "a material names its own map");

    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    const R_Rig rig = {.ambient = {0.5f, 0.5f, 0.5f}};
    static const struct {
        bool dynamic, bump, rig, preview, pickup, weapon;
        int which; /* 0 the mapped model, 1 the one with no map, 2 the one that names its map */
        bool map, relief;
        const char *what;
    } rows[] = {{true, true, false, true, false, false, 0, true, true, "a preview with no level takes relief"},
                {true, true, true, true, false, false, 0, true, true, "a preview over a level takes relief"},
                {true, true, true, true, false, false, 2, true, true, "so does one whose material names the map"},
                {true, true, true, false, true, false, 0, true, false, "so does a pickup"},
                {true, true, true, false, false, false, 0, true, false, "a surface the level lights takes the map in that light"},
                {true, true, true, true, false, false, 1, false, false, "an image with no map draws as before"},
                {true, false, true, true, false, false, 0, false, false, "bump maps off show none"},
                {false, true, false, true, false, false, 0, false, false, "without Dynamic none shows"},
                {true, true, true, false, false, true, 0, false, false, "the weapon in the hand shows none"}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        R_LightsReset();
        R_LightsSetMode(rows[i].dynamic ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC);
        R_LightsSetBumpMaps(rows[i].bump);
        R_LightsSetShadowQuality(R_SHADOW_OFF);
        if (rows[i].rig)
            R_RigSet(&rig);
        else
            R_RigClear();
        R_ModelState s = plain_state(0);
        s.preview = rows[i].preview;
        s.pickup = rows[i].pickup;
        s.lights = (R_LightState){.enabled = true, .ambient = {0.25f, 0.25f, 0.25f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                  .diffuse_direction = {0.0f, 0.0f, 1.0f}};
        frame_open();
        R_ModelWeaponSet(rows[i].weapon);
        const R_ModelHandle handle = rows[i].which == 0 ? model : rows[i].which == 1 ? bare : named;
        Test_Check(R_ModelDraw(handle, 1, bones, 2, &s) == MOTECH_OK, "a draw");
        R_ModelWeaponSet(false);
        R_FramePacket packet = {0};
        frame_close(&packet);
        const R_Pass *pass = &packet.list.passes[0];
        Test_Check((pass->mesh.materials[0].normal_map != 0) == rows[i].map && pass->relief == rows[i].relief &&
                       (!pass->relief || (pass->lit && pass->mesh.normals && pass->lighting.enabled)),
                   rows[i].what);
        if (rows[i].preview) {
            /* The part draws the pack vertices 1, 3 and 2, and the first of them has no normal. */
            const float want = rows[i].dynamic && rows[i].bump ? 0.75f : 0.25f;
            Test_Check(near(pass->mesh.vertices[0].color[0], want) && near(pass->mesh.vertices[1].color[0], 0.75f),
                       "a vertex with no normal takes that of its faces only where maps show");
        }
        R_FramePacketFree(&packet);
    }
    R_RigClear();
    R_LightsReset();
    R_ModelRelease(bare);
    R_ModelRelease(model);
    R_ModelRelease(twin);
    R_ModelRelease(named);
    Test_Check(R_ModelBindImages(&plain) == MOTECH_OK, "a source without maps binds");
}

/**
 * A picture between two built frames shows an owned draw between its last two poses, lit as it stands there, in the first
 * picture and in every replay. An untracked draw of the same frame stays where it was built, and so does a cut owner.
 */
static void test_picture_phase(void) {
    enum { OWNER = 4001, STEPS = 11 };
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    f.model.normals = authored;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    const MoTechRendererApi *api = R_RendererApi();
    float bones[2][16], given[2][16];
    view_with(0, 0.0f, 0.0f);
    translation(given[0], 7.0f, 0.0f, 0.0f);
    translation(given[1], 7.0f, 0.0f, 0.0f);
    R_ModelState owned = plain_state(OWNER), still = plain_state(0);
    owned.lights = (R_LightState){.enabled = true, .diffuse_color = {1.0f, 1.0f, 1.0f}, .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    R_InterpGlobalReset();
    for (int cut = 0; cut < 2; ++cut) {
        /* The model moves by ten and turns by 60 degrees about y in the tick. */
        for (int tick = 0; tick < 2; ++tick) {
            const float angle = (float)tick * 3.14159265f / 3.0f;
            R_InterpGlobalBeginTick();
            for (uint32_t b = 0; b < 2; ++b) {
                translation(bones[b], (float)tick * 10.0f, 0.0f, 0.0f);
                bones[b][0] = bones[b][10] = cosf(angle);
                bones[b][8] = sinf(angle);
                bones[b][2] = -sinf(angle);
                R_InterpGlobalRecord(OWNER, R_INTERP_ACTOR_BONE, b, 1, 0, bones[b],
                                     cut != 0 && tick == 1 ? R_INTERP_FLAG_SNAP : R_INTERP_FLAG_NONE);
            }
        }
        for (int i = 0; i < STEPS; ++i) {
            const float phase = (float)i / (float)(STEPS - 1), shown = cut != 0 ? 1.0f : phase;
            R_FramePacket packet = {0};
            frame_open();
            Test_Check(R_ModelDraw(model, 0, given, 2, &owned) == MOTECH_OK && R_ModelDraw(model, 0, given, 2, &still) == MOTECH_OK,
                       "an owned and an untracked draw");
            Test_Check(R_FramePhaseSet(1.0 - (double)phase) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK, "a first picture");
            Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && R_FramePhaseSet((double)phase) == MOTECH_OK, "a replay at a phase");
            frame_close(&packet);
            const R_Vertex *at = packet.list.passes[0].mesh.vertices;
            const float turned = shown * 3.14159265f / 3.0f;
            /* The second corner of the part stands one unit along x. */
            Test_Check(near(at[1].position[0], shown * 10.0f + cosf(turned)) && near(at[1].position[2], -sinf(turned)),
                       "the vertex is on its way");
            Test_Check(near(at[1].color[0], cosf(turned)), "the light falls as the model stands");
            const R_CommandList *list = &packet.list;
            const R_Mesh *last = &list->passes[list->pass_count - 1].mesh;
            Test_Check(near(last->vertices[last->vertex_count - 3].position[0], 7.0f), "an untracked draw stands still");
            R_FramePacketFree(&packet);
        }
    }
    Test_Check(R_FramePhaseSet(0.5) == MOTECH_ERR_INVALID, "no phase outside a frame");
    frame_open();
    Test_Check(R_FramePhaseSet(-0.1) == MOTECH_ERR_INVALID && R_FramePhaseSet(1.1) == MOTECH_ERR_INVALID &&
                   R_FramePhaseSet(NAN) == MOTECH_ERR_INVALID,
               "a phase outside 0 to 1 is refused");
    R_FramePacket packet = {0};
    frame_close(&packet);
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
}

/**
 * The views of a split screen share the placed vertices of a body, for any number of views, and every picture between two ticks
 * moves them once for all. A view with another light, another owner or another pose of the same part has vertices of its own.
 */
static void test_views_share_a_body(void) {
    enum { OWNER = 4003, OTHER = 4004, VIEWS = 11 };
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    f.model.normals = authored;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    const MoTechRendererApi *api = R_RendererApi();
    float bones[2][16];
    R_InterpGlobalReset();
    for (int tick = 0; tick < 2; ++tick) {
        R_InterpGlobalBeginTick();
        for (uint32_t b = 0; b < 2; ++b) {
            translation(bones[b], (float)tick * 10.0f, 0.0f, 0.0f);
            R_InterpGlobalRecord(OWNER, R_INTERP_ACTOR_BONE, b, 1, 0, bones[b], R_INTERP_FLAG_NONE);
            translation(bones[b], (float)tick * 20.0f, 0.0f, 0.0f);
            R_InterpGlobalRecord(OTHER, R_INTERP_ACTOR_BONE, b, 1, 0, bones[b], R_INTERP_FLAG_NONE);
        }
    }
    R_ModelState owned = plain_state(OWNER), other = plain_state(OTHER);
    owned.lights = (R_LightState){.enabled = true, .diffuse_color = {1.0f, 1.0f, 1.0f}, .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    other.lights = owned.lights;
    R_ModelState dim = owned;
    dim.lights.diffuse_color[0] = 0.5f;
    frame_open();
    for (int view = 0; view < VIEWS; ++view) {
        view_with(view, 0.0f, 0.0f);
        Test_Check(R_ModelDraw(model, 0, bones, 2, &owned) == MOTECH_OK && R_ModelDraw(model, 0, bones, 2, &other) == MOTECH_OK,
                   "each view draws both bodies");
    }
    Test_Check(R_ModelDraw(model, 0, bones, 2, &dim) == MOTECH_OK, "and one draws a body in another light");
    Test_Check(R_FramePhaseSet(1.0) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK, "a picture at the tick");
    Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK && R_FramePhaseSet(0.25) == MOTECH_OK, "a replay on the way");
    R_FramePacket packet = {0};
    frame_close(&packet);
    /* The packet keeps one copy of each array, so what is shared in the frame is shared here. */
    const R_CommandList *list = &packet.list;
    Test_Check(list->pass_count == VIEWS * 2 + 1, "a pass for each draw");
    const R_Vertex *first = list->passes[0].mesh.vertices, *second = list->passes[1].mesh.vertices;
    Test_Check(first != second, "two bodies have vertices of their own");
    for (int view = 0; view < VIEWS; ++view)
        Test_Check(list->passes[view * 2].mesh.vertices == first && list->passes[view * 2 + 1].mesh.vertices == second,
                   "every view shares them");
    Test_Check(near(first[0].position[0], 2.5f) && near(second[0].position[0], 5.0f), "and a picture moves them once");
    const R_Vertex *dimmed = list->passes[VIEWS * 2].mesh.vertices;
    Test_Check(dimmed != first && near(dimmed[0].position[0], 2.5f) && near(dimmed[0].color[0], first[0].color[0] * 0.5f),
               "another light places its own");
    R_FramePacketFree(&packet);
    R_ModelRelease(model);
    view_with(0, 0.0f, 0.0f);
}

/**
 * A picture after a tick that no picture showed stands on the way from that tick's pose to the newest one: the unseen tick
 * records its poses as every tick does, and only its draws are left out.
 */
static void test_pose_after_unseen(void) {
    enum { OWNER = 4002 };
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    const R_ModelState owned = plain_state(OWNER);
    float bones[2][16];
    view_with(0, 0.0f, 0.0f);
    R_InterpGlobalReset();
    for (int unseen = 0; unseen <= 3; ++unseen) {
        for (int tick = 0; tick < unseen + 2; ++tick) {
            const bool hidden = tick > 0 && tick <= unseen;
            R_InterpGlobalBeginTick();
            for (uint32_t b = 0; b < 2; ++b) {
                translation(bones[b], (float)tick * 10.0f, 0.0f, 0.0f);
                R_InterpGlobalRecord(OWNER, R_INTERP_ACTOR_BONE, b, 1, 0, bones[b], tick == 0 ? R_INTERP_FLAG_SNAP : R_INTERP_FLAG_NONE);
            }
            frame_open();
            Test_Check(!hidden || R_FrameUnseen() == MOTECH_OK, "a tick that no picture shows");
            Test_Check(R_ModelDraw(model, 0, bones, 2, &owned) == MOTECH_OK, "a moving model in every tick");
            if (hidden) {
                Test_Check(R_FrameDrop() == MOTECH_OK, "the unseen tick goes");
                continue;
            }
            R_FramePacket packet = {0};
            Test_Check(R_FramePhaseSet(0.25) == MOTECH_OK, "a picture a quarter of the way");
            frame_close(&packet);
            const float place = tick == 0 ? 0.0f : ((float)tick - 0.75f) * 10.0f;
            Test_Check(near(packet.list.passes[0].mesh.vertices[0].position[0], place), "the model is on its way from the tick before");
            R_FramePacketFree(&packet);
        }
    }
    R_ModelRelease(model);
}

enum { CATCHUP_OWNER = 4003, CATCHUP_VIEWS = 8, CATCHUP_SLOT = 0xC000 };

/**
 * Runs one tick of a split screen as the game does: every pose is published, then every view draws the skinned and the static
 * model. A tick with another one behind it is built unseen and dropped.
 *
 * @param model The model.
 * @param tick Number of the tick. Both models move by ten in each.
 * @param seen True for the tick that the picture shows, whose frame stays open.
 */
static void catchup_tick(R_ModelHandle model, int tick, bool seen) {
    const R_ModelState skinned = plain_state(CATCHUP_OWNER), whole = plain_state(CATCHUP_OWNER + 1);
    float bones[2][16];
    R_InterpGlobalBeginTick();
    frame_open();
    Test_Check(seen || R_FrameUnseen() == MOTECH_OK, "a tick with another one behind it");
    for (uint32_t b = 0; b < 2; ++b) {
        translation(bones[b], (float)tick * 10.0f, 0.0f, 0.0f);
        R_InterpGlobalRecord(CATCHUP_OWNER, R_INTERP_ACTOR_BONE, b, 1, CATCHUP_SLOT + b * 64u, bones[b], R_INTERP_FLAG_NONE);
    }
    R_InterpGlobalRecord(CATCHUP_OWNER + 1, R_INTERP_SIMPLE, 0, 1, CATCHUP_SLOT + 128u, bones[0], R_INTERP_FLAG_NONE);
    for (int player = 0; player < CATCHUP_VIEWS; ++player) {
        view_with(player, (float)player, 0.0f);
        Test_Check(R_ModelDraw(model, 0, bones, 2, &skinned) == MOTECH_OK, "a skinned model in every view");
        Test_Check(R_ModelDrawStatic(model, bones[0], &whole) == MOTECH_OK, "a static model in every view");
    }
    Test_Check(seen || R_FrameDrop() == MOTECH_OK, "the unseen tick goes");
}

/**
 * Eight views stay in motion when pictures come late: after any number of unseen ticks, up to the most that the engine runs for
 * one picture, the picture glides from the pose of the tick before to the newest one in every view.
 */
static void test_catchup_motion(void) {
    static const int bursts[] = {2, 1, 2, 3, 8, 1, 5, 1, 1, 8, 8};
    static const float phases[] = {0.0f, 0.25f, 1.0f};
    Fixture f;
    fixture_init(&f);
    const R_ModelHandle model = R_ModelRegister(&f.model);
    R_InterpGlobalReset();
    int tick = 0;
    for (size_t picture = 0; picture < sizeof bursts / sizeof bursts[0]; ++picture) {
        for (int left = bursts[picture]; left > 0; --left)
            catchup_tick(model, ++tick, left == 1);
        const uint64_t before = R_InterpTick(R_InterpGlobal()) - 1u;
        for (uint32_t slot = 0; slot < 3; ++slot) {
            R_InterpSample sample = {0};
            Test_Check(R_InterpGlobalLookupAddrAt(CATCHUP_SLOT + slot * 64u, before, &sample), "the tick before is whole");
            Test_Check(near(sample.curr[12], (float)(tick - 1) * 10.0f), "it holds the poses of that tick");
        }
        const float phase = phases[picture % 3u];
        const float place = ((float)(tick - 1) + phase) * 10.0f;
        Test_Check(R_FramePhaseSet((double)phase) == MOTECH_OK, "the phase of the picture");
        R_FramePacket packet = {0};
        frame_close(&packet);
        /* One pass for the skinned part and one for each of the two parts of the static model, in each view. */
        Test_Check(packet.list.pass_count == (size_t)CATCHUP_VIEWS * 3u, "every view draws every moving part");
        for (size_t p = 0; p < packet.list.pass_count; ++p) {
            /* The second part of the model begins at the corner that stands one unit along x. */
            const float corner = p % 3u == 2u ? 1.0f : 0.0f;
            Test_Check(near(packet.list.passes[p].mesh.vertices[0].position[0], place + corner), "no view snaps to the newest pose");
        }
        R_FramePacketFree(&packet);
    }
    R_ModelRelease(model);
}

/** What one picture of an animated draw shows. */
typedef struct Shown {
    uint32_t image, next; /* numbers of the images in the material */
    float share;
} Shown;

enum { ANIMATED_IMAGES = 3, ANIMATED_TICKS = 4 };

/**
 * Image source: image_load with pixels of its own for each path, since the registry gives equal pixels one texture.
 *
 * @param user Unused.
 * @param path Pack path asked for.
 * @param out Receives the image.
 * @return Status of image_load.
 */
static int animated_load(void *user, const char *path, Pack_Image *out) {
    const int status = image_load(user, path, out);
    for (size_t i = 0; status == MOTECH_OK && path[i]; ++i)
        out->rgba[i % 16u] = (uint8_t)(out->rgba[i % 16u] * 31u + (unsigned char)path[i]);
    return status;
}

/**
 * Finds the number of an image by its texture.
 *
 * @param textures Texture of each image.
 * @param texture Texture shown.
 * @return The number, ANIMATED_IMAGES for a texture of none.
 */
static uint32_t animated_number(const uint32_t textures[ANIMATED_IMAGES], uint32_t texture) {
    uint32_t i = 0;
    while (i < ANIMATED_IMAGES && textures[i] != texture)
        ++i;
    return i;
}

/**
 * Registers the fixture's textured part with three images, four game frames each.
 *
 * @param interp PACK_INTERP_* of the material.
 * @param textures Receives the texture of each image, as a draw that names it shows it.
 * @return The model.
 */
static R_ModelHandle animated_register(uint32_t interp, uint32_t textures[ANIMATED_IMAGES]) {
    static char images[ANIMATED_IMAGES][PACK_IMAGE_PATH_BYTES] = {"images/world/run0.png", "images/world/run1.png",
                                                                  "images/world/run2.png"};
    Fixture f;
    fixture_init(&f);
    f.materials[1].images = images;
    f.materials[1].image_count = ANIMATED_IMAGES;
    f.materials[1].frame_ticks = ANIMATED_TICKS;
    f.materials[1].interp = interp;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "an animated model registers");
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    for (uint32_t i = 0; i < ANIMATED_IMAGES; ++i) {
        R_FramePacket packet = {0};
        R_ModelState named = plain_state(0);
        named.variation = (int32_t)i;
        frame_open();
        Test_Check(R_ModelDraw(model, 1, bones, 2, &named) == MOTECH_OK, "an image draws by its number");
        frame_close(&packet);
        textures[i] = packet.list.passes[0].mesh.materials[0].texture_index;
        Test_Check(animated_number(textures, textures[i]) == i, "each image has a texture of its own");
        R_FramePacketFree(&packet);
    }
    return model;
}

/**
 * Draws the animated part and gives what the picture shows, after a replay of it at the same time.
 *
 * @param model Model of animated_register.
 * @param textures Texture of each of its images.
 * @param state Draw state.
 * @param passed Game frames from the clock of the state to the picture.
 * @return The images and the share.
 */
static Shown animated_show(R_ModelHandle model, const uint32_t textures[ANIMATED_IMAGES], const R_ModelState *state,
                           double passed) {
    const MoTechRendererApi *api = R_RendererApi();
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_FramePacket packet = {0};
    frame_open();
    Test_Check(R_ModelDraw(model, 1, bones, 2, state) == MOTECH_OK, "an animated draw");
    Test_Check(api->end_frame(api->self) == MOTECH_OK && R_FrameReplay(TARGET, TARGET) == MOTECH_OK &&
                   R_FrameClockSet(passed) == MOTECH_OK,
               "a replay at a time of its own");
    frame_close(&packet);
    const R_MaterialImages images = R_MaterialShown(&packet.list.passes[0].mesh.materials[0], packet.list.clock_passed);
    R_FramePacketFree(&packet);
    return (Shown){.image = animated_number(textures, images.texture),
                   .next = animated_number(textures, images.next_texture),
                   .share = images.share};
}

/**
 * An animated texture fades each image into the next by the time of the picture, wraps from the last to the first and never
 * jumps. With the setting off it steps as the original, and a material's own mode overrides the setting both ways.
 */
static void test_texture_interp(void) {
    static const struct {
        double passed;
        const char *what;
        Shown want;
        uint32_t clock;
    } rows[] = {{0.0, "the first image starts whole", {0, 1, 0.0f}, 0},
                {0.0, "a game frame is a quarter of an image", {0, 1, 0.25f}, 1},
                {0.5, "a picture between two game frames has a share of its own", {0, 1, 0.375f}, 1},
                {0.75, "the share grows up to the next image", {0, 1, 0.9375f}, 3},
                {1.0, "a held frame reaches the next image", {1, 2, 0.0f}, 3},
                {1.5, "and fades on from it", {1, 2, 0.125f}, 3},
                {0.0, "the last image fades into the first", {2, 0, 0.0f}, 8},
                {0.5, "up to its end", {2, 0, 0.875f}, 11},
                {1.5, "and past the wrap", {0, 1, 0.125f}, 11},
                {0.0, "the next round starts whole", {0, 1, 0.0f}, 12},
                {0.0, "the largest clock is in range", {0, 1, 0.75f}, UINT32_MAX}};
    const R_ModelImageSource source = {.load = animated_load, .release = image_release};
    Test_Check(R_ModelBindImages(&source) == MOTECH_OK, "a source binds");
    view_with(0, 0.0f, 0.0f);
    uint32_t textures[3][ANIMATED_IMAGES];
    const R_ModelHandle models[3] = {animated_register(PACK_INTERP_AUTO, textures[0]),
                                     animated_register(PACK_INTERP_BLEND, textures[1]),
                                     animated_register(PACK_INTERP_STEP, textures[2])};
    R_ModelState s = plain_state(0);
    for (int on = 0; on < 2; ++on) {
        R_ModelTextureInterpSet(on != 0);
        for (size_t m = 0; m < 3; ++m) {
            const bool fades = m == PACK_INTERP_BLEND || (m == PACK_INTERP_AUTO && on != 0);
            for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
                s.variation = R_VARIATION_CYCLE;
                s.clock = rows[i].clock;
                const Shown got = animated_show(models[m], textures[m], &s, rows[i].passed);
                const uint32_t step = rows[i].clock / ANIMATED_TICKS % ANIMATED_IMAGES;
                if (fades)
                    Test_Check(got.image == rows[i].want.image && got.next == rows[i].want.next &&
                                   near(got.share, rows[i].want.share),
                               rows[i].what);
                else
                    Test_Check(got.image == step && got.next == step && got.share == 0.0f,
                               "a stepped texture shows the one image of its clock, whatever the time of the picture");
            }
            s.variation = 2;
            const Shown named = animated_show(models[m], textures[m], &s, 1.5);
            Test_Check(named.image == 2 && named.share == 0.0f, "a draw that names its image shows it whole");
            s.play = (R_ImagePlay){.images = {1, 2, ANIMATED_IMAGES}, .place = -0.5f, .rate = 1.5f};
            const Shown early = animated_show(models[m], textures[m], &s, 0.0);
            const Shown played = animated_show(models[m], textures[m], &s, 1.0);
            if (fades)
                Test_Check(early.image == 1 && early.share == 0.0f && played.image == 2 && played.next == 0 &&
                               near(played.share, 0.0f),
                           "a named image that plays fades through the images of the caller, which wrap");
            else
                Test_Check(early.image == 2 && played.image == 2 && played.share == 0.0f,
                           "and shows the named one where nothing fades");
            s.play = (R_ImagePlay){0};
        }
    }

    /* Place on the round from one picture to the next, over frames built every fifth of a game frame. */
    float before = 0.0f;
    for (int i = 0; i <= 2 * ANIMATED_IMAGES * ANIMATED_TICKS * 10; ++i) {
        const double now = (double)i / 10.0;
        s.variation = R_VARIATION_CYCLE;
        s.clock = (uint32_t)floor(now);
        const Shown got = animated_show(models[0], textures[0], &s, now - floor(now));
        const float place = (float)got.image + got.share;
        const float moved = fmodf(place - before + 2.0f * (float)ANIMATED_IMAGES, (float)ANIMATED_IMAGES);
        Test_Check(near(moved, i == 0 ? 0.0f : 0.1f / (float)ANIMATED_TICKS),
                   "each picture moves the texture as far as the last");
        before = place;
    }

    /* Two draws at one clock share a batch, and two at different clocks do not. */
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    for (uint32_t apart = 0; apart < 2; ++apart) {
        R_FramePacket packet = {0};
        s.clock = 1;
        frame_open();
        Test_Check(R_ModelDraw(models[0], 1, bones, 2, &s) == MOTECH_OK, "a draw");
        s.clock += apart;
        Test_Check(R_ModelDraw(models[0], 1, bones, 2, &s) == MOTECH_OK, "a draw behind it");
        frame_close(&packet);
        Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count == 1 + apart,
                   "a batch holds one share");
        R_FramePacketFree(&packet);
    }

    Test_Check(R_FrameClockSet(0.5) == MOTECH_ERR_INVALID, "no clock outside a frame");
    frame_open();
    Test_Check(R_FrameClockSet(-0.1) == MOTECH_ERR_INVALID && R_FrameClockSet(2.1) == MOTECH_ERR_INVALID &&
                   R_FrameClockSet(NAN) == MOTECH_ERR_INVALID,
               "a clock outside 0 to 2 is refused");
    R_FramePacket packet = {0};
    frame_close(&packet);
    R_FramePacketFree(&packet);
    Fixture f;
    fixture_init(&f);
    f.materials[1].interp = PACK_INTERP_STEP + 1u;
    Test_Check(R_ModelRegister(&f.model) == R_MODEL_INVALID, "an unknown mode is refused");
    R_ModelTextureInterpSet(false);
    for (size_t m = 0; m < 3; ++m)
        R_ModelRelease(models[m]);
}

/** A fade whose images have a normal map only in part shows a map on each, so the relief never fades into none. */
static void test_texture_interp_maps(void) {
    static char images[2][PACK_IMAGE_PATH_BYTES] = {"images/world/wall.png", "images/world/mapped.png"};
    const R_ModelImageSource mapped = {.load = image_load, .release = image_release, .normal = normal_load};
    const R_ModelImageSource plain = {.load = image_load, .release = image_release};
    Test_Check(R_ModelBindImages(&mapped) == MOTECH_OK, "a source with maps binds");
    Fixture f;
    fixture_init(&f);
    float authored[4][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    f.model.normals = authored;
    f.materials[1].images = images;
    f.materials[1].image_count = 2;
    f.materials[1].frame_ticks = ANIMATED_TICKS;
    f.materials[1].interp = PACK_INTERP_BLEND;
    const R_ModelHandle model = R_ModelRegister(&f.model);
    Test_Check(model != R_MODEL_INVALID, "a model with one map on two images registers");
    view_with(0, 0.0f, 0.0f);
    float bones[2][16];
    translation(bones[0], 0.0f, 0.0f, 0.0f);
    translation(bones[1], 0.0f, 0.0f, 0.0f);
    R_LightsReset();
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetBumpMaps(true);
    R_LightsSetShadowQuality(R_SHADOW_OFF);
    for (int hand = 0; hand < 2; ++hand) {
        R_ModelState s = plain_state(0);
        s.preview = true;
        s.variation = R_VARIATION_CYCLE;
        s.lights = (R_LightState){.enabled = true, .ambient = {0.25f, 0.25f, 0.25f}, .diffuse_color = {0.5f, 0.5f, 0.5f},
                                  .diffuse_direction = {0.0f, 0.0f, 1.0f}};
        R_FramePacket packet = {0};
        frame_open();
        R_ModelWeaponSet(hand != 0);
        Test_Check(R_ModelDraw(model, 1, bones, 2, &s) == MOTECH_OK, "a draw");
        R_ModelWeaponSet(false);
        frame_close(&packet);
        const R_Material *m = &packet.list.passes[0].mesh.materials[0];
        Test_Check(m->later_texture[0] != 0 && (m->normal_map != 0) == (hand == 0) && m->later_normal[0] == m->normal_map &&
                       m->later_normal[1] == m->normal_map,
                   "every image has the one map, and none in the hand");
        R_FramePacketFree(&packet);
    }
    R_LightsReset();
    R_ModelRelease(model);
    Test_Check(R_ModelBindImages(&plain) == MOTECH_OK, "a source without maps binds");
}

/**
 * A picture between two built frames stands its eye on the way: the world by the step of the view, a thing that moves by the
 * step of the view less its own, and the weapon in the hand and the sky not at all. The next view starts with no step.
 */
static void test_picture_eye(void) {
    static const float walk[3] = {6.0f, 0.0f, -8.0f};
    static const float phases[] = {0.0f, 0.25f, 1.0f}, ahead[2] = {0.0f, 0.0f}, lost[2] = {0.0f, NAN};
    const R_Vertex corners[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                 {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle plain = R_RegisterMaterial(&spec);
    const R_ModelState still = plain_state(0);
    R_ModelState along = still, slower = still, broken = still;
    memcpy(along.step, walk, sizeof along.step);
    slower.step[0] = 2.0f;
    broken.step[1] = NAN;
    for (size_t i = 0; i < sizeof phases / sizeof *phases; ++i) {
        const float rest = 1.0f - phases[i];
        R_FramePacket packet = {0};
        frame_open();
        view_with(0, 0.25f, 0.0f);
        Test_Check(R_ViewStepSet(0, walk, ahead) == MOTECH_OK, "a view has a step");
        Test_Check(R_RibbonDraw(corners, 3, plain, &still) == MOTECH_OK && R_RibbonDraw(corners, 3, plain, &along) == MOTECH_OK &&
                       R_RibbonDraw(corners, 3, plain, &slower) == MOTECH_OK,
                   "the world and two things that move");
        R_ModelHeldSet(true);
        Test_Check(R_RibbonDraw(corners, 3, plain, &still) == MOTECH_OK, "a flash at the muzzle");
        R_ModelHeldSet(false);
        Test_Check(R_SkyDraw(corners, 3, R_TEXTURE_NONE, &still) == MOTECH_OK, "a sky");
        view_with(0, 0.25f, 0.0f);
        Test_Check(R_RibbonDraw(corners, 3, plain, &still) == MOTECH_OK, "a view set again");
        Test_Check(R_RibbonDraw(corners, 3, plain, &broken) == MOTECH_ERR_INVALID, "a step that is no number is refused");
        Test_Check(R_FramePhaseSet((double)phases[i]) == MOTECH_OK, "a picture on the way");
        frame_close(&packet);
        Test_Check(packet.list.pass_count == 6, "draws of different steps do not join");
        const float *const built = packet.list.passes[5].projection.matrix;
        const float moved[6][3] = {{6.0f, 0.0f, -8.0f}, {0}, {4.0f, 0.0f, -8.0f}, {0}, {0}, {0}};
        for (size_t p = 0; p < 6 && packet.list.pass_count == 6; ++p) {
            const float *const m = packet.list.passes[p].projection.matrix;
            for (int row = 0; row < 4 && p != 4; ++row)
                Test_Check(near(m[12 + row], built[12 + row] + rest * (moved[p][0] * built[row] + moved[p][2] * built[8 + row])),
                           "the eye of the pass is on its way");
        }
        R_FramePacketFree(&packet);
    }
    Test_Check(R_ViewStepSet(0, broken.step, ahead) == MOTECH_ERR_INVALID &&
                   R_ViewStepSet(0, nullptr, ahead) == MOTECH_ERR_INVALID && R_ViewStepSet(0, walk, lost) == MOTECH_ERR_INVALID &&
                   R_ViewStepSet(0, walk, nullptr) == MOTECH_ERR_INVALID &&
                   R_ViewStepSet(30000, walk, ahead) == MOTECH_ERR_NOT_FOUND,
               "a step needs three numbers, a turn of two and a view");
}

/**
 * A draw that stands in a menu door moves across with it, its scissor too, and any other draw stays. One recording takes another
 * slide in every replay, and a window that has left the target draws nothing.
 */
static void test_picture_slide(void) {
    static const float slides[] = {0.0f, -4.5f, -30.0f, -16.0f, 40.0f};
    static const struct {
        bool shown;
        int32_t x;
        uint32_t width;
    } windows[] = {{true, 8, 16}, {true, 3, 17}, {false, 0, 0}, {true, 0, 8}, {true, 48, 16}};
    const R_Vertex corners[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                 {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle plain = R_RegisterMaterial(&spec);
    const R_ModelState still = plain_state(0);
    R_ModelState window = still, badge = still;
    window.scissor = (R_Scissor){.x = 8, .y = 4, .width = 16, .height = 20, .enabled = true};
    window.preview = window.slides = true;
    badge.preview = badge.overlay = badge.slides = true;
    const MoTechRendererApi *api = R_RendererApi();
    for (size_t i = 0; i < sizeof slides / sizeof *slides; ++i) {
        R_FramePacket packet = {0};
        frame_open();
        view_with(0, 0.25f, 0.0f);
        Test_Check(R_RibbonDraw(corners, 3, plain, &still) == MOTECH_OK && R_RibbonDraw(corners, 3, plain, &window) == MOTECH_OK &&
                       R_RibbonDraw(corners, 3, plain, &badge) == MOTECH_OK,
                   "the page, a window in its door and a badge over it");
        Test_Check(R_FrameSlideSet(-7.0f) == MOTECH_OK && api->end_frame(api->self) == MOTECH_OK, "a first picture with a slide of its own");
        Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "the frame is shown again");
        Test_Check(i == 0 || R_FrameSlideSet(slides[i]) == MOTECH_OK, "a picture takes its slide, and none is at rest");
        frame_close(&packet);
        const size_t count = packet.list.pass_count, wanted = windows[i].shown ? 3 : 2;
        Test_Check(count == wanted, "a window past the edge is left out");
        for (size_t p = 0; p < count && count == wanted; ++p) {
            const R_Pass *pass = &packet.list.passes[p];
            const bool moves = p > 0, framed = moves && p + 1 < count;
            /* The view is flat, so the slide is the same for every corner: clip x runs over two in the width of the target. */
            Test_Check(near(pass->projection.matrix[12], 0.25f + (moves ? 2.0f * slides[i] / (float)TARGET : 0.0f)),
                       "a draw in the door moves with it and no other does");
            Test_Check(!framed || (pass->scissor.x == windows[i].x && pass->scissor.width == windows[i].width &&
                                   pass->scissor.y == 4 && pass->scissor.height == 20),
                       "the window is cut where the door has it");
            Test_Check((p + 1 == count) == ((pass->clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0 && pass->overlay),
                       "the badge clears the depth of the page");
        }
        R_FramePacketFree(&packet);
    }
    Test_Check(R_FrameSlideSet(1.0f) == MOTECH_ERR_INVALID, "no slide outside a frame");
    frame_open();
    Test_Check(R_FrameSlideSet(NAN) == MOTECH_ERR_INVALID && R_FrameSlideSet(INFINITY) == MOTECH_ERR_INVALID, "a slide is a number");
    R_FramePacket packet = {0};
    frame_close(&packet);
    R_FramePacketFree(&packet);
}

/**
 * Runs every check against one binding of the plugin.
 *
 * @param smp True to draw on the render thread.
 */
static void run(bool smp) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the fake platform binds");
    R_ModelShutdown();
    test_register_and_views();
    test_draw_and_refusals();
    test_cull_side();
    test_mixes();
    test_level_weld();
    test_level_weld_turned();
    test_part_lips();
    test_part_lips_outline();
    test_part_lips_none();
    test_level_kept();
    test_level_kept_model();
    test_checked_table();
    test_multibone_part();
    test_multibone_rotation();
    test_nearest_bodies_cast();
    test_gib_parts_cast();
    test_elevated_throws_far();
    test_still_platform();
    test_self_shadow();
    test_light_behind();
    test_outline_settings();
    test_solid_preview();
    test_cutout_fades();
    test_level_light();
    test_shadows_of_many_lamps();
    test_level_light_needs_its_bake();
    test_level_lights_have_a_budget();
    test_level_light_changes_under_a_frame();
    test_lights();
    test_own_shots();
    test_flag_light_casts();
    test_vertex_lighting();
    test_rig_balance();
    test_rig_keeps_the_original_hue();
    test_sharp_corner();
    test_mirrored_faces();
    test_crease_smoothing();
    test_level_rig();
    test_rig_lamp_strength();
    test_rig_reads_mirrored_faces_outward();
    test_rig_leaves_self_lit_surfaces();
    test_normal_maps();
    test_owner_poses();
    test_picture_phase();
    test_views_share_a_body();
    test_pose_after_unseen();
    test_catchup_motion();
    test_picture_eye();
    test_picture_slide();
    test_texture_interp();
    test_texture_interp_maps();
    test_sky_and_ribbon();
    test_unseen_frame();
    R_ModelShutdown();
    R_PluginShutdown();
}

/**
 * Runs the checks with r_smp 0 and then with r_smp 1.
 *
 * @return 0 when every check passed. A failed check exits with a failure status.
 */
int main(void) {
    run(false);
    run(true);
    return 0;
}
