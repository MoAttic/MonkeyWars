/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Determinism matrix. Each run starts from an empty registry, fills every new heap byte and every
 * caller buffer with a poison byte, builds one scene at one target size and digests what a backend
 * would read, field by field. Two poisons must give the same digest. Another size or another input
 * must give another one. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <malloc.h>
#include <string.h>

static unsigned char poison;

/* The linker sends every malloc and realloc of the program here (--wrap). */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *old, size_t size) __asm__("__real_realloc");
void *wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *wrap_realloc(void *old, size_t size) __asm__("__wrap_realloc");

void *wrap_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block)
        memset(block, poison, size);
    return block;
}

void *wrap_realloc(void *old, size_t size) {
    const size_t had = old ? malloc_usable_size(old) : 0;
    unsigned char *block = real_realloc(old, size);
    if (block && size > had)
        memset(block + had, poison, size - had);
    return block;
}

typedef struct {
    uint32_t width, height;
} Size;

typedef struct {
    uint8_t texel;
    float prim;
    float quad_x;
    int fog_level;
} Inputs;

static const Inputs BASE = {.texel = 40, .prim = 0.25f, .quad_x = 8.0f, .fog_level = 2};

static uint64_t mix(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ at[i]) * UINT64_C(1099511628211);
    return hash;
}

#define MIX(value) hash = mix(hash, &(value), sizeof(value))

static uint64_t digest_state(uint64_t hash, const R_DrawState *s) {
    MIX(s->depth_test);
    MIX(s->depth_write);
    MIX(s->cull_mode);
    MIX(s->blend_mode);
    MIX(s->alpha_compare);
    MIX(s->alpha_cutoff);
    MIX(s->combiner_mode);
    MIX(s->glyph_shadow_strength);
    MIX(s->sampler.wrap_u);
    MIX(s->sampler.wrap_v);
    MIX(s->sampler.filter);
    MIX(s->tile_shift_s);
    MIX(s->tile_shift_t);
    MIX(s->prim_color);
    MIX(s->env_color);
    MIX(s->combine);
    MIX(s->two_cycle);
    MIX(s->tint_color);
    MIX(s->tint_amount);
    return hash;
}

static uint64_t digest_pass(uint64_t hash, const R_Pass *pass) {
    MIX(pass->viewport.enabled);
    if (pass->viewport.enabled) {
        MIX(pass->viewport.x);
        MIX(pass->viewport.y);
        MIX(pass->viewport.width);
        MIX(pass->viewport.height);
        MIX(pass->viewport.min_depth);
        MIX(pass->viewport.max_depth);
    }
    MIX(pass->scissor.enabled);
    if (pass->scissor.enabled) {
        MIX(pass->scissor.x);
        MIX(pass->scissor.y);
        MIX(pass->scissor.width);
        MIX(pass->scissor.height);
    }
    MIX(pass->clear_flags);
    MIX(pass->clear_color);
    MIX(pass->clear_depth);
    MIX(pass->projection.matrix);
    MIX(pass->fog.enabled);
    MIX(pass->fog.mode);
    MIX(pass->fog.mix);
    MIX(pass->fog.color);
    MIX(pass->fog.near_plane);
    MIX(pass->fog.far_plane);
    MIX(pass->texture_filter);
    MIX(pass->lit);
    MIX(pass->weapon_pass);
    MIX(pass->held);
    MIX(pass->model);
    const R_Mesh *mesh = &pass->mesh;
    MIX(mesh->vertex_count);
    MIX(mesh->index_count);
    MIX(mesh->batch_count);
    for (size_t i = 0; i < mesh->vertex_count; ++i) {
        MIX(mesh->vertices[i].position);
        MIX(mesh->vertices[i].color);
        MIX(mesh->vertices[i].uv);
        if (pass->lit)
            MIX(mesh->normals[i]);
    }
    hash = mix(hash, mesh->indices, mesh->index_count * sizeof(*mesh->indices));
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        const R_Batch *batch = &mesh->batches[i];
        const R_Material *material = &mesh->materials[batch->material_index];
        MIX(batch->first_index);
        MIX(batch->index_count);
        MIX(material->texture_index);
        MIX(material->wrap_u);
        MIX(material->wrap_v);
        MIX(material->filter);
        MIX(material->alpha_mode);
        MIX(material->alpha_cutoff);
        hash = digest_state(hash, &pass->draw_states[batch->draw_state_index]);
    }
    return hash;
}

/* Enough textures and materials that every registry table grows. */
static R_MaterialHandle register_scene(const Inputs *in, R_MaterialHandle out[3]) {
    for (uint32_t i = 0; i < 70; ++i) {
        const uint8_t texels[8] = {(uint8_t)i, in->texel, 0, 255, 1, 2, 3, (uint8_t)i};
        Test_Check(R_RegisterTexture(2, 1, texels) == i, "texture");
        R_MaterialSpec def = R_MaterialDefault(i);
        const R_MaterialHandle handle = R_RegisterMaterial(&def);
        Test_Check(handle == i, "material");
    }
    R_MaterialSpec def = R_MaterialDefault(69);
    def.state.depth_test = def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    out[0] = R_RegisterMaterial(&def);
    def = R_MaterialDefault(3);
    def.state.combiner_mode = R_COMBINER_GUEST;
    def.state.two_cycle = true;
    def.state.prim_color[0] = in->prim;
    def.state.combine[R_COMBINE_SLOT(1, 1, 3)] = R_CI_PRIM_ALPHA;
    def.state.alpha_compare = R_ALPHA_COMPARE_THRESHOLD;
    def.state.alpha_cutoff = 0.5f;
    out[1] = R_RegisterMaterial(&def);
    def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.tint_amount = 0.5f;
    def.state.tint_color[1] = 1.0f;
    out[2] = R_RegisterMaterial(&def);
    Test_Check(out[0] == 70 && out[1] == 71 && out[2] == 72, "scene materials");
    return out[0];
}

static uint64_t run(Size size, const Inputs *in, unsigned char fill) {
    poison = fill;
    R_RegistryClear();
    Test_Check(R_FogSetLevel(in->fog_level), "fog level");
    R_MaterialHandle materials[3];
    register_scene(in, materials);

    const R_DrawQuad quads[2] = {{.x = in->quad_x,
                                  .y = 8,
                                  .width = 32,
                                  .height = 16,
                                  .src_width = 2,
                                  .src_height = 1,
                                  .color = {1, 1, 1, 1}},
                                 {.x = 100,
                                  .y = 90,
                                  .width = 7,
                                  .height = 3,
                                  .src_width = 1,
                                  .src_height = 1,
                                  .color = {0.5f, 0.5f, 0.5f, 1}}};
    const R_Scissor scissor = {10, 20, 30, 40, true};
    static _Alignas(16) unsigned char flat_memory[4096], clone_memory[4096];
    memset(flat_memory, fill, sizeof flat_memory);
    memset(clone_memory, fill, sizeof clone_memory);
    Test_Check(R_DrawQuadsBytes(2) <= sizeof flat_memory, "the quad buffer is large enough");
    R_Draw *flat =
        R_DrawFromQuadsInto(flat_memory, quads, 2, materials[0], 320.0f, 240.0f, &scissor);
    Test_Check(flat != NULL, "2D draw");

    static const R_Vertex world[3] = {{{-1, -1, -4}, {1, 0, 0, 1}, {0, 0}},
                                      {{1, -1, -4}, {0, 1, 0, 1}, {1, 0}},
                                      {{0, 1, -4}, {0, 0, 1, 1}, {0, 1}}};
    static const uint32_t corners[3] = {0, 1, 2};
    R_Draw scene;
    R_DrawInit(&scene);
    scene.vertices = world;
    scene.vertex_count = 3;
    scene.indices = corners;
    scene.index_count = 3;
    scene.material = materials[1];
    /* A perspective projection of 90 degrees at 4:3. */
    memset(scene.projection, 0, sizeof scene.projection);
    scene.projection[0] = 0.75f;
    scene.projection[5] = 1.0f;
    scene.projection[10] = -1.0f;
    scene.projection[11] = -1.0f;
    scene.projection[14] = -2.0f;
    scene.ref_width = 1280.0f;
    scene.ref_height = 960.0f;
    scene.viewport = (R_Viewport){4, 4, 1272, 952, 0.0f, 1.0f, true};
    scene.scissor = (R_Scissor){4, 4, 1272, 952, true};
    scene.world_lit = true;
    scene.fog = (R_FogState){.enabled = true,
                             .color = {0.5f, 0.25f, 0.125f, 1},
                             .near_plane = 0.25f,
                             .far_plane = 0.75f};
    Test_Check(R_DrawCloneBytes(&scene) <= sizeof clone_memory, "the clone buffer is large enough");
    R_Draw *cloned = R_DrawCloneInto(clone_memory, &scene);
    Test_Check(cloned != NULL, "world draw");

    R_Draw *clear_depth = R_DrawDepthClear();
    R_Draw *weapon = R_DrawClone(&scene);
    R_Draw *preview = R_DrawClone(&scene);
    Test_Check(clear_depth && weapon && preview, "owned draws");
    weapon->weapon = true;
    weapon->material = materials[2];
    preview->world_lit = false;
    preview->fit_frame = true;
    preview->has_frame_box = true;
    preview->frame_box[0] = -10.0f;
    preview->frame_box[1] = 5.0f;
    preview->frame_box[2] = 200.0f;
    preview->frame_box[3] = 150.0f;
    preview->viewport.enabled = false;
    preview->scissor.enabled = false;
    preview->has_scissor_limit = true;
    preview->scissor_limit[0] = 1.5f;
    preview->scissor_limit[1] = 6.5f;
    preview->scissor_limit[2] = 100.5f;
    preview->scissor_limit[3] = 90.5f;

    static const MoTechLightRow light = {.position = {0, 0, -3},
                                         .inverse_range = 0.25f,
                                         .radiance = {1, 1, 1},
                                         .source_radius = 0.1f,
                                         .outer_cosine = -2};
    static const R_LightSet lights = {.lights = &light, .light_count = 1, .world_light_count = 1};
    const R_Draw *draws[] = {cloned, cloned, clear_depth, weapon, preview, flat, flat};
    R_CommandList list = {0};
    R_Build build = {0};
    R_BuildSetLights(&build, &lights);
    const float clear[4] = {0, 0, 0, 1};
    Test_Check(R_BuildPasses(&list, &build, draws, sizeof draws / sizeof draws[0], size.width,
                             size.height, clear, R_TEXFILTER_THREE_POINT) &&
                   R_Validate(&list),
               "the scene builds at every size");
    Test_Check(list.pass_count >= 4 && build.table_count == 70, "the scene keeps its passes");

    const R_Pass *last = &list.passes[list.pass_count - 1];
    if (size.width == 640 && size.height == 480)
        Test_Check(last->scissor.x == 20 && last->scissor.y == 40 && last->scissor.width == 60 &&
                       last->scissor.height == 80,
                   "the design scissor doubles at 640x480");
    if (size.width == 1337 && size.height == 777)
        Test_Check(last->scissor.x == 41 && last->scissor.y == 64 && last->scissor.width == 127 &&
                       last->scissor.height == 131,
                   "an odd size rounds the scissor outward");

    uint64_t hash = UINT64_C(14695981039346656037);
    MIX(list.clear);
    MIX(list.pass_count);
    for (size_t i = 0; i < list.pass_count; ++i)
        hash = digest_pass(hash, &list.passes[i]);
    for (size_t i = 0; i < build.table_count; ++i) {
        const R_Texture *texture = &build.table[i];
        MIX(texture->width);
        MIX(texture->height);
        hash = mix(hash, texture->rgba8, (size_t)texture->width * texture->height * 4u);
    }
    R_RenderStats stats;
    R_ComputeStats(&list, &stats);
    MIX(stats.pass_count);
    MIX(stats.batch_count);
    MIX(stats.triangle_count);
    MIX(stats.texture_bytes);

    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(clear_depth);
    R_DrawFree(weapon);
    R_DrawFree(preview);
    R_RegistryClear();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "restore the fog level");
    return hash;
}

/* Called through global pointers, so the compiler and the analyzer assume nothing about the bytes.
 * The linker wraps these references like any call. */
void *(*volatile allocate)(size_t) = malloc;
void *(*volatile grow)(void *, size_t) = realloc;

static void check_poison_reaches_the_heap(unsigned char fill) {
    poison = fill;
    unsigned char *block = allocate(32);
    Test_Check(block != NULL && block[31] == fill, "malloc is poisoned");
    unsigned char *grown = grow(block, 4096);
    Test_Check(grown != NULL && grown[4095] == fill, "realloc poisons the new tail");
    free(grown);
}

int main(void) {
    check_poison_reaches_the_heap(0xA5);
    check_poison_reaches_the_heap(0x5A);
    static const Size sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    enum { SIZES = sizeof sizes / sizeof sizes[0] };
    uint64_t digests[SIZES];
    for (size_t i = 0; i < SIZES; ++i) {
        digests[i] = run(sizes[i], &BASE, 0xA5);
        Test_Check(run(sizes[i], &BASE, 0x5A) == digests[i], "poisoned runs are bit identical");
        for (size_t j = 0; j < i; ++j)
            Test_Check(digests[j] != digests[i], "each target size has its own picture");
    }
    Inputs changed[4] = {BASE, BASE, BASE, BASE};
    changed[0].texel++;
    changed[1].prim = 0.2500001f;
    changed[2].quad_x = 8.001f;
    changed[3].fog_level = R_FOG_LEVEL_LINEAR;
    for (size_t i = 0; i < 4; ++i) {
        const uint64_t digest = run(sizes[3], &changed[i], 0xA5);
        Test_Check(digest != digests[3], "a changed input changes the digest");
        Test_Check(run(sizes[3], &changed[i], 0x5A) == digest, "and stays repeatable");
    }
    return 0;
}
