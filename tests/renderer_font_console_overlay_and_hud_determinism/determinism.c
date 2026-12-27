/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The determinism matrix: each scenario runs in fresh processes poisoned with 0xA5 and with 0x5A.
 * The two digests of one input must be bit identical, and the digests of two inputs must differ. */
#include "../test_fresh.h"
#include "../test_text.h"
#include "det.h"
#include "renderer/r_font.h"
#include "renderer/r_plugin.h"
#include "test_check.h"

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

static unsigned char g_poison = 0xA5;

unsigned char Det_Poison(void) {
    return g_poison;
}

/* The names the linker's --wrap gives the real and the wrapping functions. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *memory, size_t size) __asm__("__real_realloc");
void *wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *wrap_realloc(void *memory, size_t size) __asm__("__wrap_realloc");

void *wrap_malloc(size_t size) {
    void *memory = real_malloc(size);
    if (memory)
        memset(memory, g_poison, malloc_usable_size(memory));
    return memory;
}

void *wrap_realloc(void *memory, size_t size) {
    const size_t before = memory ? malloc_usable_size(memory) : 0;
    unsigned char *grown = real_realloc(memory, size);
    if (grown) {
        const size_t after = malloc_usable_size(grown);
        if (after > before)
            memset(grown + before, g_poison, after - before);
    }
    return grown;
}

__attribute__((noinline)) static void poison_stack(void) {
    volatile unsigned char stack[64 * 1024];
    for (size_t i = 0; i < sizeof stack; ++i)
        stack[i] = g_poison;
}

void Det_Bytes(Det_Digest *digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        digest->hash = (digest->hash ^ bytes[i]) * UINT64_C(0x100000001b3);
}

void Det_U64(Det_Digest *digest, uint64_t value) {
    Det_Bytes(digest, &value, sizeof value);
}

void Det_F32(Det_Digest *digest, float value) {
    Det_Bytes(digest, &value, sizeof value);
}

void Det_Floats(Det_Digest *digest, const float *values, size_t count) {
    for (size_t i = 0; i < count; ++i)
        Det_F32(digest, values[i]);
}

static void digest_state(Det_Digest *d, const R_DrawState *s) {
    Det_U64(d, s->depth_test);
    Det_U64(d, s->depth_write);
    Det_U64(d, s->cull_mode);
    Det_U64(d, s->blend_mode);
    Det_U64(d, s->alpha_compare);
    Det_F32(d, s->alpha_cutoff);
    Det_U64(d, s->combiner_mode);
    Det_F32(d, s->glyph_shadow_strength);
    Det_U64(d, s->sampler.wrap_u);
    Det_U64(d, s->sampler.wrap_v);
    Det_U64(d, s->sampler.filter);
    Det_U64(d, s->tile_shift_s);
    Det_U64(d, s->tile_shift_t);
    Det_Floats(d, s->prim_color, 4);
    Det_Floats(d, s->env_color, 4);
    for (size_t i = 0; i < R_COMBINE_SLOTS; ++i)
        Det_U64(d, s->combine[i]);
    Det_U64(d, s->two_cycle);
    Det_Floats(d, s->tint_color, 3);
    Det_F32(d, s->tint_amount);
}

static void digest_mesh(Det_Digest *d, const R_Mesh *m) {
    Det_U64(d, m->vertex_count);
    for (size_t i = 0; i < m->vertex_count; ++i) {
        Det_Floats(d, m->vertices[i].position, 3);
        Det_Floats(d, m->vertices[i].color, 4);
        Det_Floats(d, m->vertices[i].uv, 2);
    }
    Det_U64(d, m->index_count);
    for (size_t i = 0; i < m->index_count; ++i)
        Det_U64(d, m->indices[i]);
    Det_U64(d, m->material_count);
    for (size_t i = 0; i < m->material_count; ++i) {
        const R_Material *material = &m->materials[i];
        Det_U64(d, material->texture_index);
        Det_U64(d, material->wrap_u);
        Det_U64(d, material->wrap_v);
        Det_U64(d, material->filter);
        Det_U64(d, material->alpha_mode);
        Det_F32(d, material->alpha_cutoff);
    }
    Det_U64(d, m->batch_count);
    for (size_t i = 0; i < m->batch_count; ++i) {
        Det_U64(d, m->batches[i].first_index);
        Det_U64(d, m->batches[i].index_count);
        Det_U64(d, m->batches[i].material_index);
        Det_U64(d, m->batches[i].draw_state_index);
    }
    Det_U64(d, m->texture_count);
    for (size_t i = 0; i < m->texture_count; ++i) {
        const R_Texture *texture = &m->textures[i];
        Det_U64(d, texture->width);
        Det_U64(d, texture->height);
        Det_Bytes(d, texture->rgba8, (size_t)texture->width * texture->height * 4u);
    }
}

void Det_Packet(Det_Digest *d, const R_FramePacket *packet) {
    const R_CommandList *list = &packet->list;
    Det_Floats(d, list->clear, 4);
    Det_U64(d, list->pass_count);
    for (size_t i = 0; i < list->pass_count; ++i) {
        const R_Pass *pass = &list->passes[i];
        const R_Viewport *v = &pass->viewport;
        const float viewport[6] = {v->x, v->y, v->width, v->height, v->min_depth, v->max_depth};
        Det_Floats(d, viewport, 6);
        Det_U64(d, v->enabled);
        Det_U64(d, (uint64_t)pass->scissor.x);
        Det_U64(d, (uint64_t)pass->scissor.y);
        Det_U64(d, pass->scissor.width);
        Det_U64(d, pass->scissor.height);
        Det_U64(d, pass->scissor.enabled);
        Det_U64(d, pass->clear_flags);
        Det_Floats(d, pass->clear_color, 4);
        Det_F32(d, pass->clear_depth);
        Det_Floats(d, pass->projection.matrix, 16);
        Det_U64(d, pass->fog.enabled);
        Det_U64(d, pass->lighting.enabled);
        Det_U64(d, pass->texture_filter);
        Det_U64(d, pass->lit);
        Det_U64(d, pass->weapon_pass);
        Det_U64(d, pass->overlay);
        Det_U64(d, pass->draw_state_count);
        for (size_t s = 0; s < pass->draw_state_count; ++s)
            digest_state(d, &pass->draw_states[s]);
        Det_U64(d, pass->has_mesh);
        if (pass->has_mesh)
            digest_mesh(d, &pass->mesh);
    }
}

static uint32_t g_target_width, g_target_height;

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
    (void)rgb;
}

static bool fake_target_size(uint32_t *width, uint32_t *height) {
    *width = g_target_width;
    *height = g_target_height;
    return true;
}

static bool fake_set_size(uint32_t width, uint32_t height) {
    g_target_width = width;
    g_target_height = height;
    return true;
}

static bool fake_update(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

void Det_PlatformBind(void) {
    /* The plugin keeps the pointer, so the table outlives the call. */
    static const R_HostSys sys = {.present = fake_present,
                                  .capture_to_memory = fake_capture,
                                  .free_capture = fake_free_capture,
                                  .render_target_size = fake_target_size,
                                  .update_resources = fake_update,
                                  .render = fake_render,
                                  .set_render_size = fake_set_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
}

void Det_RememberRomGlyphs(int language, int width, int height) {
    uint8_t texels[128];
    const size_t bytes = ((size_t)width * (size_t)height + 1u) / 2u;
    Test_Check(bytes <= sizeof texels, "the test glyph fits");
    for (unsigned code = '0'; code <= 'Z'; ++code) {
        if (code > '9' && code < 'A')
            continue;
        for (size_t i = 0; i < bytes; ++i)
            texels[i] = (uint8_t)(code * 7u + (unsigned)i * 13u);
        R_FontRemember(language, code, texels, width, height);
    }
}

/* The file of one run of the matrix. */
static void run_path(char *path, size_t size, const char *folder, const char *key, int variant,
                     unsigned char poison) {
    Test_Text(path, size, "%s/%s.%d.%u", folder, key, variant, (unsigned)poison);
}

/* One run of a scenario. It is a CTest entry, so no static of the renderer carries over from
 * another run. */
static void one_run(Det_Scenario scenario, int variant, unsigned char poison, const char *path) {
    g_poison = poison;
    poison_stack();
    Det_Digest digest = {UINT64_C(0xcbf29ce484222325)};
    scenario(&digest, variant);
    Test_FreshWrite(path, &digest.hash, sizeof digest.hash);
}

static uint64_t run_digest(const char *folder, const char *key, int variant, unsigned char poison) {
    char path[1024];
    run_path(path, sizeof path, folder, key, variant, poison);
    uint64_t hash = 0;
    Test_FreshRead(path, &hash, sizeof hash);
    return hash;
}

static void matrix(const char *folder, const char *key) {
    uint64_t hash[2];
    for (int variant = 0; variant < 2; ++variant) {
        hash[variant] = run_digest(folder, key, variant, 0xA5);
        Test_Check(run_digest(folder, key, variant, 0x5A) == hash[variant],
                   "poisoned runs agree bit for bit");
        printf("%s variant %d: %016llx\n", key, variant, (unsigned long long)hash[variant]);
    }
    Test_Check(hash[0] != hash[1], "distinct inputs give distinct digests");
}

/* Volatile globals, so neither compiler nor analyser assumes what a new block holds. */
void *(*volatile g_allocate)(size_t) = malloc;
void *(*volatile g_resize)(void *, size_t) = realloc;

/* The fill must really reach fresh and grown blocks, or the matrix would prove nothing. */
static void poison_checks(void) {
    static const unsigned char fills[] = {0xA5, 0x5A};
    for (size_t i = 0; i < sizeof fills; ++i) {
        g_poison = fills[i];
        unsigned char *block = g_allocate(64);
        Test_Check(block && block[0] == fills[i] && block[63] == fills[i],
                   "a fresh block is poisoned");
        unsigned char *grown = g_resize(block, 4096);
        Test_Check(grown && grown[4095] == fills[i], "a grown block is poisoned");
        free(grown);
    }
}

int main(int argc, char **argv) {
    static const struct {
        const char *key;
        Det_Scenario run;
    } scenarios[] = {
        {"font", Det_FontScenario},
        {"console", Det_ConsoleScenario},
        {"hud", Det_HudScenario},
        {"interp_eval", Det_InterpEvalScenario},
        {"interp_history", Det_InterpHistoryScenario},
    };
    Test_Check(argc > 3, "usage: run <key> <variant> <fill> <folder>, or check <folder> <key>...");
    poison_checks();
    if (strcmp(argv[1], "check") == 0) {
        for (int i = 3; i < argc; ++i)
            matrix(argv[2], argv[i]);
        return 0;
    }
    Test_Check(argc == 6 && strcmp(argv[1], "run") == 0, "a run names its input and its folder");
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; ++i) {
        if (strcmp(argv[2], scenarios[i].key) == 0) {
            const int variant = (int)strtol(argv[3], NULL, 10);
            const unsigned char poison = (unsigned char)strtoul(argv[4], NULL, 0);
            char path[1024];
            run_path(path, sizeof path, argv[5], argv[2], variant, poison);
            one_run(scenarios[i].run, variant, poison, path);
            return 0;
        }
    }
    Test_Check(false, "the scenario is known");
    return EXIT_FAILURE;
}
