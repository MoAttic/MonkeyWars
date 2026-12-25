/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The determinism harness of the suite: a digest that reads fields and never padding, poisoned heap
 * and stack, and fresh runs that must agree. The link wraps malloc and realloc (CMakeLists.txt), so
 * the memory the renderer takes holds the poison of the run. Include it in the one translation unit
 * of a test. */
#ifndef DETERMINISM_H
#define DETERMINISM_H
#include "renderer/r_public.h"
#include "test_check.h"
#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DET_COUNT(array) (sizeof(array) / sizeof((array)[0]))

enum { DET_POISON_A = 0xA5, DET_POISON_B = 0x5A };

static unsigned char det_poison = DET_POISON_A;

void *det_real_malloc(size_t size) __asm__("__real_malloc");
void *det_real_realloc(void *memory, size_t size) __asm__("__real_realloc");
void *det_wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *det_wrap_realloc(void *memory, size_t size) __asm__("__wrap_realloc");

void *det_wrap_malloc(size_t size) {
    void *memory = det_real_malloc(size);
    if (memory)
        memset(memory, det_poison, malloc_usable_size(memory));
    return memory;
}

void *det_wrap_realloc(void *memory, size_t size) {
    const size_t before = memory ? malloc_usable_size(memory) : 0;
    unsigned char *grown = det_real_realloc(memory, size);
    if (grown) {
        const size_t after = malloc_usable_size(grown);
        if (after > before)
            memset(grown + before, det_poison, after - before);
    }
    return grown;
}

__attribute__((noinline)) static void det_poison_stack(void) {
    volatile unsigned char stack[32768];
    for (size_t i = 0; i < sizeof stack; ++i)
        stack[i] = det_poison;
}

/* Fails when the wrap is not in force, so a run can never pass on clean memory without saying so.
 */
static void det_check_poison(void) {
    void *(*volatile allocate)(size_t) = malloc;
    det_poison = DET_POISON_B;
    unsigned char *probe = allocate(64);
    unsigned char expected[64];
    memset(expected, DET_POISON_B, sizeof expected);
    Test_Check(probe && !memcmp(probe, expected, sizeof expected), "the heap is poisoned");
    free(probe);
}

typedef struct {
    uint64_t hash;
} Det;

static Det det_start(void) {
    return (Det){1469598103934665603ull};
}

static void det_bytes(Det *d, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        d->hash = (d->hash ^ at[i]) * 1099511628211ull;
}

static void det_u64(Det *d, uint64_t value) {
    det_bytes(d, &value, sizeof value);
}

static void det_floats(Det *d, const float *values, size_t count) {
    det_bytes(d, values, count * sizeof *values);
}

static void det_viewport(Det *d, const R_Viewport *v) {
    det_u64(d, v->enabled);
    const float fields[6] = {v->x, v->y, v->width, v->height, v->min_depth, v->max_depth};
    det_floats(d, fields, 6);
}

static void det_scissor(Det *d, const R_Scissor *s) {
    det_u64(d, s->enabled);
    det_u64(d, (uint64_t)(int64_t)s->x);
    det_u64(d, (uint64_t)(int64_t)s->y);
    det_u64(d, s->width);
    det_u64(d, s->height);
}

static void det_state(Det *d, const R_DrawState *s) {
    const uint32_t words[] = {s->depth_test,     s->depth_write,    s->cull_mode,
                              s->blend_mode,     s->alpha_compare,  s->combiner_mode,
                              s->sampler.wrap_u, s->sampler.wrap_v, s->sampler.filter,
                              s->tile_shift_s,   s->tile_shift_t,   s->two_cycle};
    det_bytes(d, words, sizeof words);
    det_floats(d, &s->alpha_cutoff, 1);
    det_floats(d, &s->glyph_shadow_strength, 1);
    det_floats(d, s->prim_color, 4);
    det_floats(d, s->env_color, 4);
    det_bytes(d, s->combine, sizeof s->combine);
    det_floats(d, s->tint_color, 3);
    det_floats(d, &s->tint_amount, 1);
}

static void det_lights(Det *d, const R_LightSet *set) {
    det_u64(d, set->light_count);
    det_u64(d, set->world_light_count);
    for (size_t i = 0; i < set->light_count; ++i) {
        const R_PointLight *l = &set->lights[i];
        det_floats(d, l->position, 3);
        det_floats(d, l->color, 3);
        const float fields[6] = {l->inv_radius, l->intensity, l->falloff,
                                 l->shadow,     l->wrap,      l->spec_scale};
        det_floats(d, fields, 6);
    }
    det_u64(d, set->caster_count);
    for (size_t i = 0; i < set->caster_count; ++i) {
        det_floats(d, set->casters[i].position, 3);
        det_floats(d, &set->casters[i].radius, 1);
    }
    det_floats(d, set->camera, 3);
}

/* Everything a backend reads of one pass, by value: two lists that draw alike digest alike wherever
 * they live. */
static void det_pass(Det *d, const R_Pass *p) {
    det_viewport(d, &p->viewport);
    det_scissor(d, &p->scissor);
    det_u64(d, p->clear_flags);
    det_floats(d, p->clear_color, 4);
    det_floats(d, &p->clear_depth, 1);
    det_floats(d, p->projection.matrix, 16);
    det_u64(d, p->fog.enabled);
    det_u64(d, p->fog.mode);
    det_u64(d, p->fog.mix);
    det_floats(d, p->fog.color, 4);
    det_floats(d, &p->fog.near_plane, 1);
    det_floats(d, &p->fog.far_plane, 1);
    det_u64(d, p->texture_filter);
    det_u64(d, p->lit);
    det_u64(d, p->weapon_pass);
    det_u64(d, p->overlay);
    det_u64(d, p->draw_state_count);
    for (size_t i = 0; i < p->draw_state_count; ++i)
        det_state(d, &p->draw_states[i]);
    det_u64(d, p->has_mesh);
    if (p->lit) {
        det_floats(d, p->model, 16);
        det_lights(d, p->lights);
    }
    if (!p->has_mesh)
        return;
    const R_Mesh *m = &p->mesh;
    det_u64(d, m->vertex_count);
    det_bytes(d, m->vertices, m->vertex_count * sizeof *m->vertices);
    if (p->lit)
        det_bytes(d, m->normals, m->vertex_count * sizeof *m->normals);
    det_u64(d, m->index_count);
    det_bytes(d, m->indices, m->index_count * sizeof *m->indices);
    det_u64(d, m->batch_count);
    det_bytes(d, m->batches, m->batch_count * sizeof *m->batches);
    det_u64(d, m->material_count);
    for (size_t i = 0; i < m->material_count; ++i) {
        const R_Material *material = &m->materials[i];
        const uint32_t words[] = {material->texture_index, material->wrap_u, material->wrap_v,
                                  material->filter, material->alpha_mode};
        det_bytes(d, words, sizeof words);
        det_floats(d, &material->alpha_cutoff, 1);
    }
    det_u64(d, m->texture_count);
    for (size_t i = 0; i < m->texture_count; ++i) {
        det_u64(d, m->textures[i].width);
        det_u64(d, m->textures[i].height);
        det_bytes(d, m->textures[i].rgba8,
                  (size_t)m->textures[i].width * m->textures[i].height * 4u);
    }
}

static void det_list(Det *d, const R_CommandList *list) {
    det_floats(d, list->clear, 4);
    det_u64(d, list->pass_count);
    for (size_t i = 0; i < list->pass_count; ++i)
        det_pass(d, &list->passes[i]);
}

/* One input of the matrix: a target size and a simulation rate. */
typedef struct {
    uint32_t width, height, hz;
} Det_Case;

static const uint32_t det_sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const uint32_t det_rates[] = {37, 60, 144, 984};

enum { DET_SIZES = DET_COUNT(det_sizes), DET_RATES = DET_COUNT(det_rates) };

static Det_Case det_case(size_t size, size_t rate) {
    return (Det_Case){det_sizes[size][0], det_sizes[size][1], det_rates[rate]};
}

/* Runs a scenario twice from a clean state, each time over memory filled with its own poison, and
 * returns the digest both runs agree on. reset returns every global the scenario touched to its
 * start. */
static uint64_t det_agree(uint64_t (*scenario)(const void *input), void (*reset)(void),
                          const void *input) {
    const unsigned char poisons[2] = {DET_POISON_A, DET_POISON_B};
    uint64_t digest[2];
    for (size_t i = 0; i < 2; ++i) {
        det_poison = poisons[i];
        reset();
        det_poison_stack();
        digest[i] = scenario(input);
        reset();
    }
    Test_Check(digest[0] == digest[1], "fresh runs over different poison agree bit for bit");
    return digest[0];
}

static void det_distinct(const uint64_t *digests, size_t count, const char *description) {
    for (size_t i = 0; i < count; ++i)
        for (size_t j = i + 1; j < count; ++j)
            Test_Check(digests[i] != digests[j], description);
}
#endif
