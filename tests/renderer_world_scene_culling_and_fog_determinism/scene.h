/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RENDERER_WORLD_SCENE_H
#define RENDERER_WORLD_SCENE_H
/* The shared rig of these tests: a GPU platform that only answers, a small world of real models, a
 * sky, a ribbon and a HUD drawn through the real renderer, and a digest over every field of a
 * command list that a backend reads. Padding and the fields of a disabled state are never hashed.
 */
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

enum { SCENE_PLAYERS = 4 };

static uint32_t scene_target_w, scene_target_h;

static inline bool scene_set_render_size(uint32_t width, uint32_t height) {
    scene_target_w = width;
    scene_target_h = height;
    return true;
}
static inline bool scene_render_target_size(uint32_t *width, uint32_t *height) {
    *width = scene_target_w;
    *height = scene_target_h;
    return true;
}
static inline bool scene_update_resources(const R_Mesh *resources, size_t keep) {
    (void)keep;
    return resources != nullptr;
}
static inline bool scene_render(const R_CommandList *commands) {
    return R_Validate(commands);
}
static inline bool scene_present(void) {
    return true;
}
static inline bool scene_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    *rgb = nullptr;
    *width = *height = 0;
    return false;
}
static inline void scene_free_capture(unsigned char *rgb) {
    free(rgb);
}

static const R_HostSys scene_platform = {.render = scene_render,
                                         .present = scene_present,
                                         .update_resources = scene_update_resources,
                                         .capture_to_memory = scene_capture,
                                         .free_capture = scene_free_capture,
                                         .set_render_size = scene_set_render_size,
                                         .render_target_size = scene_render_target_size};

static inline int scene_image_load(void *user, const char *path, Pack_Image *out) {
    (void)user;
    (void)path;
    out->width = out->height = 2;
    out->rgba = malloc(16);
    if (!out->rgba)
        return MOTECH_ERR_NOMEM;
    for (int i = 0; i < 16; ++i)
        out->rgba[i] = (uint8_t)(40 + i);
    return MOTECH_OK;
}
static inline void scene_image_release(void *user, Pack_Image *image) {
    (void)user;
    free(image->rgba);
    *image = (Pack_Image){0};
}

/* The handles of the registered world. */
typedef struct Scene {
    R_ModelHandle solid, masked, glass;
    R_TextureHandle sky;
    R_MaterialHandle spark;
} Scene;

/* A quad of two parts, the first flat and the second textured with the given alpha mode. */
static inline R_ModelHandle scene_model(uint32_t alpha_mode) {
    static R_Vertex vertices[4];
    static uint16_t indices[6] = {0, 1, 2, 1, 3, 2};
    static Pack_ModelPart parts[2];
    static R_MaterialDef materials[2];
    static char wall[1][PACK_IMAGE_PATH_BYTES] = {"images/world/wall.png"};
    const float corner[4][3] = {{0, 0, 0}, {0.5f, 0, 0}, {0, 0.5f, 0}, {0.5f, 0.5f, 0}};
    memset(vertices, 0, sizeof vertices);
    for (int i = 0; i < 4; ++i) {
        memcpy(vertices[i].position, corner[i], sizeof corner[i]);
        for (int k = 0; k < 4; ++k)
            vertices[i].color[k] = 1.0f;
        vertices[i].uv[0] = corner[i][0];
        vertices[i].uv[1] = corner[i][1];
    }
    parts[0] = (Pack_ModelPart){.first_index = 0, .index_count = 3, .material = 0, .bone = 0};
    parts[1] = (Pack_ModelPart){.first_index = 3, .index_count = 3, .material = 1, .bone = 1};
    materials[0] = (R_MaterialDef){0};
    materials[1] = (R_MaterialDef){.images = wall,
                                   .image_count = 1,
                                   .alpha_mode = alpha_mode,
                                   .alpha_cutoff = alpha_mode == R_ALPHA_MASK ? 0.5f : 0.0f};
    const Pack_Model model = {.vertices = vertices,
                              .vertex_count = 4,
                              .indices = indices,
                              .index_count = 6,
                              .parts = parts,
                              .part_count = 2,
                              .materials = materials,
                              .material_count = 2,
                              .bone_count = 2};
    return R_ModelRegister(&model);
}

static inline void scene_shutdown(void) {
    R_PluginShutdown();
    R_ModelShutdown();
    R_RegistryClear();
    R_InterpGlobalReset();
    R_LightsReset();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "the fog level resets");
}

/* A renderer from nothing with the world registered in it. */
static inline Scene scene_open(int fog_level) {
    scene_shutdown();
    Test_Check(R_FogSetLevel(fog_level), "the fog level is set");
    Test_Check(R_PluginBind(&scene_platform, false) == MOTECH_OK, "the platform binds");
    const R_ModelImageSource source = {scene_image_load, scene_image_release, nullptr};
    Test_Check(R_ModelBindImages(&source) == MOTECH_OK, "the image source binds");
    Scene scene = {.solid = scene_model(R_ALPHA_OPAQUE),
                   .masked = scene_model(R_ALPHA_MASK),
                   .glass = scene_model(R_ALPHA_BLEND)};
    static const uint8_t blue[4] = {10, 20, 200, 255}, white[4] = {255, 255, 255, 128};
    scene.sky = R_RegisterTexture(1, 1, blue);
    R_MaterialSpec spec = R_MaterialDefault(R_RegisterTexture(1, 1, white));
    scene.spark = R_RegisterMaterial(&spec);
    Test_Check(scene.solid && scene.masked && scene.glass && scene.sky != R_TEXTURE_NONE &&
                   scene.spark != R_MATERIAL_NONE,
               "the world registers");
    return scene;
}

/* The inputs of one frame. */
typedef struct FrameInput {
    uint32_t width, height;
    uint32_t tick_rate;
    uint32_t players;
    bool lights;
} FrameInput;

/* The rectangle of a player: the whole target, two rows, or a two by two grid. The last row and
 * column take the odd pixel. */
static inline MoTechViewport scene_split(const FrameInput *in, uint32_t player) {
    const uint32_t columns = in->players > 2 ? 2u : 1u, rows = in->players > 1 ? 2u : 1u;
    const uint32_t column = player % columns, row = player / columns;
    const uint32_t w = in->width / columns, h = in->height / rows;
    return (MoTechViewport){(int32_t)(column * w), (int32_t)(row * h),
                            (int32_t)(column + 1 == columns ? in->width - column * w : w),
                            (int32_t)(row + 1 == rows ? in->height - row * h : h)};
}

static inline R_FogState scene_fog(float near_plane, float far_plane) {
    return (R_FogState){.enabled = true,
                        .mode = R_FOG_LINEAR_DEPTH,
                        .color = {0.25f, 0.5f, 0.75f, 1.0f},
                        .near_plane = near_plane,
                        .far_plane = far_plane};
}

static inline R_ModelState scene_state(MoTechViewport rect) {
    R_ModelState s;
    memset(&s, 0, sizeof s);
    s.view = (R_Viewport){(float)rect.x, (float)rect.y, (float)rect.width, (float)rect.height, 0.0f,
                          1.0f,          true};
    s.scissor = (R_Scissor){rect.x, rect.y, (uint32_t)rect.width, (uint32_t)rect.height, true};
    memset(s.prim, 255, sizeof s.prim);
    s.zbuffer = true;
    s.fog = scene_fog(0.25f, 0.875f);
    return s;
}

static inline void scene_translation(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

/* Publishes the two ticks around the picture at a fixed instant of 0.1234 seconds and sets the
 * alpha between them, so each tick rate places the actor elsewhere. */
static inline void scene_publish(uint32_t tick_rate) {
    const double ticks = 0.1234 * (double)tick_rate;
    const uint32_t tick = (uint32_t)ticks;
    Test_Check(R_ModelAlphaSet((float)(ticks - (double)tick)) == MOTECH_OK, "the alpha is set");
    R_InterpGlobalReset();
    for (uint32_t step = 0; step < 2; ++step) {
        float m[16];
        scene_translation(m, (float)(tick - 1u + step) / (float)tick_rate * 4.0f, -0.25f, 0.0f);
        R_InterpGlobalBeginTick();
        R_InterpGlobalRecord(7, R_INTERP_ACTOR_BONE, 0, 1, 0x1000, m, R_INTERP_FLAG_NONE);
    }
}

static inline void scene_lights(bool on) {
    R_LightsReset();
    if (!on)
        return;
    R_LightsSetEnabled(1);
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0, 0, 10}, (const float[3]){0, 0, -1});
    R_LightsAdd(1.0f, 1.0f, 2.0f, 200.0f, 1.0f, 0.5f, 0.2f, 1.0f, R_LIGHT_ROCKET | R_LIGHT_SHADOW);
    R_LightsAddCaster(0.5f, 0.5f, 0.0f, 32.0f);
    R_LightsCommitFrame();
}

/* Records the world of one player: sky, opaque, alpha tested, translucent, additive and an
 * interpolated actor, then an overlay model. */
static inline void scene_player(const Scene *scene, const FrameInput *in, uint32_t player) {
    const R_ModelState s = scene_state(scene_split(in, player));
    float projection[16], modelview[16], world[16];
    R_MatrixIdentity(projection);
    scene_translation(modelview, (float)player * 0.125f, 0.0f, 0.0f);
    Test_Check(R_ViewSet((int)player, projection, modelview) == MOTECH_OK, "a view is set");

    const R_Vertex fan[4] = {{{-1, -1, 0}, {1, 1, 1, 1}, {0, 0}},
                             {{1, -1, 0}, {1, 1, 1, 1}, {1, 0}},
                             {{1, 1, 0}, {1, 1, 1, 1}, {1, 1}},
                             {{-1, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    Test_Check(R_SkyDraw(fan, 4, scene->sky, &s) == MOTECH_OK, "the sky draws");
    scene_translation(world, -0.5f, 0.0f, 0.5f);
    Test_Check(R_ModelDrawStatic(scene->solid, world, &s) == MOTECH_OK, "the opaque model draws");
    scene_translation(world, 0.0f, 0.0f, 0.25f);
    Test_Check(R_ModelDrawStatic(scene->masked, world, &s) == MOTECH_OK,
               "the alpha tested model draws");
    scene_translation(world, 0.25f, 0.0f, -0.25f);
    Test_Check(R_ModelDrawStatic(scene->glass, world, &s) == MOTECH_OK,
               "the translucent model draws");
    R_ModelState add = s;
    add.blend = R_BLEND_ADDITIVE;
    Test_Check(R_RibbonDraw(fan, 4, scene->spark, &add) == MOTECH_OK, "the additive ribbon draws");
    R_ModelState actor = s;
    actor.owner = 7;
    float bones[2][16];
    scene_translation(bones[0], 0.0f, 0.0f, 0.0f);
    scene_translation(bones[1], 0.0f, 0.0f, 0.0f);
    Test_Check(R_ModelDraw(scene->solid, 0, bones, 2, &actor) == MOTECH_OK, "the actor draws");
    R_ModelState over = s;
    over.overlay = true;
    scene_translation(world, 0.0f, 0.5f, 0.0f);
    Test_Check(R_ModelDrawStatic(scene->solid, world, &over) == MOTECH_OK, "the overlay draws");
}

/* A flat quad and a textured quad of fixed pixel size in the corner of a player's rectangle. */
static inline void scene_hud(const FrameInput *in) {
    static const uint8_t pixels[16] = {255, 0, 0, 255, 0,   255, 0,   255,
                                       0,   0, 0, 255, 255, 255, 255, 255};
    const MoTechRendererApi *api = R_RendererApi();
    const MoTechImage image = {.rgba = pixels, .width = 2, .height = 2};
    for (uint32_t player = 0; player < in->players; ++player) {
        Test_Check(api->set_viewport(api->self, scene_split(in, player)) == MOTECH_OK,
                   "the HUD viewport is set");
        const MoTechQuad flat = {.dst = {4, 4, 40, 12}, .color = {255, 200, 0, 255}};
        const MoTechQuad icon = {
            .dst = {48, 4, 16, 16}, .color = {255, 255, 255, 255}, .image = &image};
        Test_Check(api->draw_quad(api->self, &flat) == MOTECH_OK &&
                       api->draw_quad(api->self, &icon) == MOTECH_OK,
                   "the HUD draws");
    }
}

static inline void scene_record(const Scene *scene, const FrameInput *in) {
    Test_Check(R_FrameBegin(in->width, in->height) == MOTECH_OK, "a frame opens");
    scene_publish(in->tick_rate);
    scene_lights(in->lights);
    for (uint32_t player = 0; player < in->players; ++player)
        scene_player(scene, in, player);
    scene_hud(in);
}

static inline void scene_end(R_FramePacket *packet) {
    Test_Check(R_FrameEnd(packet) == MOTECH_OK && R_Validate(&packet->list),
               "the frame ends into a valid packet");
}

/* True when two floats hold the same bits. */
static inline bool scene_same_bits(float a, float b) {
    uint32_t left, right;
    memcpy(&left, &a, sizeof left);
    memcpy(&right, &b, sizeof right);
    return left == right;
}

/* FNV-1a over the bytes of what a backend reads. */
static inline void digest_bytes(uint64_t *hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        *hash = (*hash ^ bytes[i]) * 0x100000001b3ULL;
}
#define DIGEST(hash, value) digest_bytes((hash), &(value), sizeof(value))

static inline void digest_state(uint64_t *h, const R_DrawState *s) {
    DIGEST(h, s->depth_test);
    DIGEST(h, s->depth_write);
    DIGEST(h, s->cull_mode);
    DIGEST(h, s->blend_mode);
    DIGEST(h, s->alpha_compare);
    DIGEST(h, s->alpha_cutoff);
    DIGEST(h, s->combiner_mode);
    DIGEST(h, s->glyph_shadow_strength);
    DIGEST(h, s->sampler.wrap_u);
    DIGEST(h, s->sampler.wrap_v);
    DIGEST(h, s->sampler.filter);
    DIGEST(h, s->tile_shift_s);
    DIGEST(h, s->tile_shift_t);
    DIGEST(h, s->prim_color);
    DIGEST(h, s->env_color);
    DIGEST(h, s->combine);
    DIGEST(h, s->two_cycle);
    DIGEST(h, s->tint_color);
    DIGEST(h, s->tint_amount);
}

static inline void digest_lights(uint64_t *h, const R_LightSet *set) {
    DIGEST(h, set->light_count);
    DIGEST(h, set->world_light_count);
    digest_bytes(h, set->lights, set->light_count * sizeof *set->lights);
    DIGEST(h, set->caster_count);
    digest_bytes(h, set->casters, set->caster_count * sizeof *set->casters);
    DIGEST(h, set->camera);
}

static inline void digest_pass(uint64_t *h, const R_Pass *p) {
    DIGEST(h, p->viewport.enabled);
    if (p->viewport.enabled) {
        DIGEST(h, p->viewport.x);
        DIGEST(h, p->viewport.y);
        DIGEST(h, p->viewport.width);
        DIGEST(h, p->viewport.height);
        DIGEST(h, p->viewport.min_depth);
        DIGEST(h, p->viewport.max_depth);
    }
    DIGEST(h, p->scissor.enabled);
    if (p->scissor.enabled) {
        DIGEST(h, p->scissor.x);
        DIGEST(h, p->scissor.y);
        DIGEST(h, p->scissor.width);
        DIGEST(h, p->scissor.height);
    }
    DIGEST(h, p->clear_flags);
    if (p->clear_flags & (uint32_t)R_CLEAR_COLOR)
        DIGEST(h, p->clear_color);
    if (p->clear_flags & (uint32_t)R_CLEAR_DEPTH)
        DIGEST(h, p->clear_depth);
    DIGEST(h, p->projection.matrix);
    DIGEST(h, p->fog.enabled);
    if (p->fog.enabled) {
        DIGEST(h, p->fog.mode);
        DIGEST(h, p->fog.mix);
        DIGEST(h, p->fog.color);
        DIGEST(h, p->fog.near_plane);
        DIGEST(h, p->fog.far_plane);
    }
    DIGEST(h, p->texture_filter);
    DIGEST(h, p->overlay);
    DIGEST(h, p->lit);
    DIGEST(h, p->weapon_pass);
    if (p->lit) {
        DIGEST(h, p->model);
        digest_lights(h, p->lights);
    }
    DIGEST(h, p->has_mesh);
    if (!p->has_mesh)
        return;
    const R_Mesh *m = &p->mesh;
    DIGEST(h, m->vertex_count);
    digest_bytes(h, m->vertices, m->vertex_count * sizeof *m->vertices);
    if (p->lit)
        digest_bytes(h, m->normals, m->vertex_count * sizeof *m->normals);
    DIGEST(h, m->index_count);
    digest_bytes(h, m->indices, m->index_count * sizeof *m->indices);
    DIGEST(h, m->batch_count);
    for (size_t i = 0; i < m->batch_count; ++i) {
        const R_Batch *b = &m->batches[i];
        const R_Material *material = &m->materials[b->material_index];
        DIGEST(h, b->first_index);
        DIGEST(h, b->index_count);
        DIGEST(h, material->texture_index);
        DIGEST(h, material->wrap_u);
        DIGEST(h, material->wrap_v);
        DIGEST(h, material->filter);
        DIGEST(h, material->alpha_mode);
        DIGEST(h, material->alpha_cutoff);
        if (material->texture_index != R_TEXTURE_NONE) {
            const R_Texture *t = &m->textures[material->texture_index];
            DIGEST(h, t->width);
            DIGEST(h, t->height);
            digest_bytes(h, t->rgba8, (size_t)t->width * t->height * 4u);
        }
        if (p->draw_state_count)
            digest_state(h, &p->draw_states[b->draw_state_index]);
    }
}

static inline uint64_t digest_list(const R_CommandList *list) {
    uint64_t h = 0xcbf29ce484222325ULL;
    DIGEST(&h, list->clear);
    DIGEST(&h, list->pass_count);
    for (size_t i = 0; i < list->pass_count; ++i)
        digest_pass(&h, &list->passes[i]);
    return h;
}

static inline const R_DrawState *scene_batch_state(const R_Pass *pass, size_t batch) {
    return &pass->draw_states[pass->mesh.batches[batch].draw_state_index];
}

#endif
