/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Fake GPU, image source, pack model builder, frame digest and heap control of the renderer
 * model suite.
 */
#include "harness.h"

#include <malloc.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* The linker's --wrap routes every malloc, calloc and realloc of the program through these. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_calloc(size_t count, size_t size) __asm__("__real_calloc");
void *real_realloc(void *memory, size_t size) __asm__("__real_realloc");
void *wrapped_malloc(size_t size) __asm__("__wrap_malloc");
void *wrapped_calloc(size_t count, size_t size) __asm__("__wrap_calloc");
void *wrapped_realloc(void *memory, size_t size) __asm__("__wrap_realloc");

static atomic_int fill_value = -1;
static atomic_long fault_countdown = -1;
static atomic_bool fault_hit;

static bool fault_now(void) {
    if (atomic_load(&fault_countdown) < 0 || atomic_fetch_sub(&fault_countdown, 1) != 0)
        return false;
    atomic_store(&fault_hit, true);
    return true;
}

static void paint(void *memory, size_t from) {
    const int value = atomic_load(&fill_value);
    const size_t size = memory ? malloc_usable_size(memory) : 0;
    if (value >= 0 && size > from)
        memset((unsigned char *)memory + from, value, size - from);
}

void *wrapped_malloc(size_t size) {
    if (fault_now())
        return nullptr;
    void *memory = real_malloc(size);
    paint(memory, 0);
    return memory;
}

void *wrapped_calloc(size_t count, size_t size) {
    return fault_now() ? nullptr : real_calloc(count, size);
}

void *wrapped_realloc(void *memory, size_t size) {
    if (fault_now())
        return nullptr;
    const size_t had = memory ? malloc_usable_size(memory) : 0;
    void *bigger = real_realloc(memory, size);
    paint(bigger, had);
    return bigger;
}

void heap_fill(uint8_t value) {
    atomic_store(&fill_value, value);
}

__attribute__((noinline)) void stack_fill(uint8_t value) {
    volatile unsigned char below[32768];
    for (size_t i = 0; i < sizeof below; ++i)
        below[i] = value;
}

void fault_arm(uint32_t skip) {
    atomic_store(&fault_hit, false);
    atomic_store(&fault_countdown, (long)skip);
}

bool fault_fired(void) {
    atomic_store(&fault_countdown, -1);
    return atomic_load(&fault_hit);
}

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

static bool fake_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

static bool fake_present(void) {
    return true;
}

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void fake_free_capture(unsigned char *rgb) {
    free(rgb);
}

uint8_t image_byte(const char *name) {
    uint32_t hash = 2166136261u;
    for (const char *c = name; *c; ++c)
        hash = (hash ^ (unsigned char)*c) * 16777619u;
    return (uint8_t)(hash >> 8u);
}

static int image_load(void *user, const char *path, Pack_Image *out) {
    (void)user;
    out->width = 2;
    out->height = 2;
    out->rgba = malloc(16);
    if (!out->rgba)
        return MOTECH_ERR_NOMEM;
    memset(out->rgba, image_byte(path), 16);
    return MOTECH_OK;
}

static void image_release(void *user, Pack_Image *image) {
    (void)user;
    free(image->rgba);
    *image = (Pack_Image){0};
}

void stage_open(bool smp) {
    static const R_HostSys sys = {.present = fake_present,
                                  .capture_to_memory = fake_capture,
                                  .free_capture = fake_free_capture,
                                  .render_target_size = fake_render_target_size,
                                  .update_resources = fake_update_resources,
                                  .render = fake_render,
                                  .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, smp) == MOTECH_OK, "the fake GPU binds");
    R_ModelShutdown();
    R_RegistryClear();
    R_LightsReset();
    R_InterpGlobalReset();
    const R_ModelImageSource source = {image_load, image_release, nullptr};
    Test_Check(R_ModelBindImages(&source) == MOTECH_OK, "the image source binds");
}

void stage_close(void) {
    R_ModelShutdown();
    R_PluginShutdown();
    R_RegistryClear();
    R_LightsReset();
    R_InterpGlobalReset();
}

void rig_init(Rig *rig, uint32_t parts) {
    Test_Check(parts > 0 && parts <= RIG_PARTS, "a rig has 1 to 8 parts");
    memset(rig, 0, sizeof *rig);
    static const float corner[3][2] = {{0, 0}, {1, 0}, {0, 1}};
    for (uint32_t i = 0; i < parts * 3u; ++i) {
        R_Vertex *v = &rig->vertices[i];
        v->position[0] = v->uv[0] = corner[i % 3u][0];
        v->position[1] = v->uv[1] = corner[i % 3u][1];
        for (int c = 0; c < 4; ++c)
            v->color[c] = 1.0f;
        rig->indices[i] = (uint16_t)i;
    }
    for (uint32_t p = 0; p < parts; ++p) {
        rig->parts[p] =
            (Pack_ModelPart){.first_index = p * 3u, .index_count = 3, .material = p, .bone = p};
        rig->materials[p].cull_mode = PACK_CULL_NONE;
    }
    rig->model = (Pack_Model){.vertices = rig->vertices,
                              .vertex_count = parts * 3u,
                              .indices = rig->indices,
                              .index_count = parts * 3u,
                              .parts = rig->parts,
                              .part_count = parts,
                              .materials = rig->materials,
                              .material_count = parts,
                              .bone_count = parts};
}

void rig_images(Rig *rig, uint32_t material, const char *const *names, uint32_t count,
                uint32_t frame_ticks) {
    Test_Check(count <= RIG_IMAGES, "a material holds up to four images here");
    for (uint32_t i = 0; i < count; ++i) {
        Test_Check(strlen(names[i]) < PACK_IMAGE_PATH_BYTES, "an image name fits");
        memcpy(rig->paths[material][i], names[i], strlen(names[i]) + 1u);
    }
    rig->materials[material].images = rig->paths[material];
    rig->materials[material].image_count = count;
    rig->materials[material].frame_ticks = frame_ticks;
}

R_ModelState state_of(uint32_t width, uint32_t height) {
    R_ModelState s = {0};
    s.view = (R_Viewport){0, 0, (float)width, (float)height, 0.0f, 1.0f, true};
    s.scissor = (R_Scissor){0, 0, width, height, true};
    memset(s.prim, 255, sizeof s.prim);
    s.zbuffer = true;
    return s;
}

void frame_open(uint32_t width, uint32_t height) {
    Test_Check(R_FrameBegin(width, height) == MOTECH_OK, "a frame opens");
}

R_FramePacket frame_close(void) {
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "a frame ends into a packet");
    return packet;
}

void translation(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

void view_at(int player, float x, float y) {
    float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    translation(modelview, x, y, 0.0f);
    Test_Check(R_ViewSet(player, projection, modelview) == MOTECH_OK, "a view is set");
}

bool close_to(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

/* FNV-1a over values, never over a struct, so padding holds no sway. */
static void mix_bytes(uint64_t *hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        *hash = (*hash ^ bytes[i]) * 1099511628211ull;
}

static void mix_word(uint64_t *hash, uint64_t word) {
    mix_bytes(hash, &word, sizeof word);
}

static void mix_floats(uint64_t *hash, const float *values, size_t count) {
    mix_bytes(hash, values, count * sizeof *values);
}

static void mix_state(uint64_t *h, const R_DrawState *s) {
    const uint32_t words[] = {s->depth_test,     s->depth_write,    s->cull_mode,
                              s->blend_mode,     s->alpha_compare,  s->combiner_mode,
                              s->sampler.wrap_u, s->sampler.wrap_v, s->sampler.filter,
                              s->tile_shift_s,   s->tile_shift_t,   s->two_cycle};
    mix_bytes(h, words, sizeof words);
    mix_floats(h, &s->alpha_cutoff, 1);
    mix_floats(h, &s->glyph_shadow_strength, 1);
    mix_floats(h, s->prim_color, 4);
    mix_floats(h, s->env_color, 4);
    mix_floats(h, s->tint_color, 3);
    mix_floats(h, &s->tint_amount, 1);
    mix_bytes(h, s->combine, sizeof s->combine);
}

static void mix_lights(uint64_t *h, const R_LightSet *set) {
    mix_word(h, set->light_count);
    mix_word(h, set->world_light_count);
    mix_word(h, set->caster_count);
    for (size_t i = 0; i < set->light_count; ++i) {
        const R_PointLight *l = &set->lights[i];
        mix_floats(h, l->position, 3);
        mix_floats(h, l->color, 3);
        const float rest[] = {l->inv_radius, l->intensity, l->falloff,
                              l->shadow,     l->wrap,      l->spec_scale};
        mix_floats(h, rest, 6);
    }
    for (size_t i = 0; i < set->caster_count; ++i) {
        mix_floats(h, set->casters[i].position, 3);
        mix_floats(h, &set->casters[i].radius, 1);
    }
    mix_floats(h, set->camera, 3);
}

static void mix_mesh(uint64_t *h, const R_Mesh *m, bool lit) {
    mix_word(h, m->vertex_count);
    mix_word(h, m->index_count);
    mix_word(h, m->batch_count);
    for (size_t i = 0; i < m->vertex_count; ++i) {
        mix_floats(h, m->vertices[i].position, 3);
        mix_floats(h, m->vertices[i].color, 4);
        mix_floats(h, m->vertices[i].uv, 2);
        if (lit)
            mix_floats(h, m->normals[i], 3);
    }
    mix_bytes(h, m->indices, m->index_count * sizeof *m->indices);
    for (size_t i = 0; i < m->batch_count; ++i) {
        const R_Batch *b = &m->batches[i];
        const R_Material *mat = &m->materials[b->material_index];
        const uint32_t words[] = {b->first_index,      b->index_count, b->material_index,
                                  b->draw_state_index, mat->wrap_u,    mat->wrap_v,
                                  mat->filter,         mat->alpha_mode};
        mix_bytes(h, words, sizeof words);
        mix_floats(h, &mat->alpha_cutoff, 1);
        if (mat->texture_index != R_TEXTURE_NONE) {
            const R_Texture *t = &m->textures[mat->texture_index];
            mix_word(h, t->width);
            mix_word(h, t->height);
            mix_bytes(h, t->rgba8, (size_t)t->width * t->height * 4u);
        }
    }
}

uint64_t packet_digest(const R_FramePacket *packet) {
    uint64_t h = 14695981039346656037ull;
    mix_word(&h, packet->list.pass_count);
    mix_floats(&h, packet->list.clear, 4);
    for (size_t i = 0; i < packet->list.pass_count; ++i) {
        const R_Pass *p = &packet->list.passes[i];
        const float view[] = {p->viewport.x,
                              p->viewport.y,
                              p->viewport.width,
                              p->viewport.height,
                              p->viewport.min_depth,
                              p->viewport.max_depth,
                              (float)p->viewport.enabled};
        mix_floats(&h, view, 7);
        const int64_t scissor[] = {p->scissor.x, p->scissor.y, p->scissor.width, p->scissor.height,
                                   p->scissor.enabled};
        mix_bytes(&h, scissor, sizeof scissor);
        mix_floats(&h, p->projection.matrix, 16);
        const uint32_t flags[] = {
            p->clear_flags, p->has_mesh, p->lit,     p->weapon_pass,    p->overlay,
            p->fog.enabled, p->fog.mode, p->fog.mix, p->texture_filter, p->lighting.enabled};
        mix_bytes(&h, flags, sizeof flags);
        mix_floats(&h, p->fog.color, 4);
        mix_floats(&h, &p->fog.near_plane, 1);
        mix_floats(&h, &p->fog.far_plane, 1);
        for (size_t s = 0; s < p->draw_state_count; ++s)
            mix_state(&h, &p->draw_states[s]);
        if (p->lit) {
            mix_floats(&h, p->model, 16);
            mix_lights(&h, p->lights);
        }
        if (p->has_mesh)
            mix_mesh(&h, &p->mesh, p->lit);
    }
    return h;
}
