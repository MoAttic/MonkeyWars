/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void fill(uint8_t *texels, uint32_t width, uint32_t height, uint8_t seed) {
    for (size_t i = 0; i < (size_t)width * height * 4u; ++i)
        texels[i] = (uint8_t)(seed + i * 7u);
}

/* A clone is a byte for byte copy, so its arrays are compared as bytes. */
static bool same_bytes(const void *a, const void *b, size_t size) { return memcmp(a, b, size) == 0; }

/* Brings a table up to the registry, as a frame does. */
static void table_up(R_Build *build) {
    R_CommandList none = {0};
    Test_Check(R_BuildPasses(&none, build, NULL, 0, 64, 64, NULL, R_TEXFILTER_HARDWARE), "the table is built");
}

/* A released texture gives its place to the next new one, and a table names the first place that changed. */
static void released_textures(void) {
    enum { MANY = 300 };
    uint8_t texels[4 * 4 * 4];
    R_TextureHandle handles[MANY];
    R_Build build = {0};
    R_RegistryClear();
    for (uint32_t i = 0; i < MANY; ++i) {
        fill(texels, 4, 4, 0);
        memcpy(texels, &i, sizeof i);
        handles[i] = R_RegisterTexture(4, 4, texels);
        Test_Check(handles[i] == i, "each picture has a place of its own");
    }
    table_up(&build);
    Test_Check(build.table_changed && build.first_new == 0 && build.table_count == MANY, "a whole table");
    const uint64_t second = build.table[1].serial;

    /* Two owners of equal pixels: the texture stays until both gave it back. */
    fill(texels, 4, 4, 0);
    const uint32_t shared = 40;
    memcpy(texels, &shared, sizeof shared);
    Test_Check(R_RegisterTexture(4, 4, texels) == shared, "a second owner takes the same texture");
    const uint64_t generation = R_RegistryGeneration();
    R_ReleaseTexture(shared);
    Test_Check(R_RegistryGeneration() == generation && R_TextureFromHandle(shared)->width == 4, "one owner is left");
    R_ReleaseTexture(shared);
    Test_Check(R_RegistryGeneration() != generation && R_TextureFromHandle(shared)->width == 1, "the last one frees the pixels");
    R_ReleaseTexture(shared);
    R_ReleaseTexture(R_TEXTURE_NONE);
    table_up(&build);
    Test_Check(build.table_changed && build.first_new == shared && build.table_count == MANY, "the table changed at that place");
    Test_Check(build.table[1].serial == second, "the others are the textures they were");

    /* Every other place is given back: each picture left is still found, and new ones fill the places before any is added. */
    for (uint32_t i = 0; i < MANY; i += 2)
        R_ReleaseTexture(handles[i]);
    for (uint32_t i = 1; i < MANY; i += 2) {
        fill(texels, 4, 4, 0);
        memcpy(texels, &i, sizeof i);
        Test_Check(R_RegisterTexture(4, 4, texels) == i, "a picture that stayed is found again");
    }
    for (uint32_t i = 0; i < MANY / 2; ++i) {
        const uint32_t fresh = 10000u + i;
        fill(texels, 4, 4, 0);
        memcpy(texels, &fresh, sizeof fresh);
        const R_TextureHandle taken = R_RegisterTexture(4, 4, texels);
        Test_Check(taken < MANY && taken % 2 == 0, "a new picture takes an empty place");
    }
    Test_Check(R_RegistryTextureCount() == MANY, "so the table does not grow");
    fill(texels, 4, 4, 77);
    Test_Check(R_RegisterTexture(4, 4, texels) == MANY, "only then it does");
    table_up(&build);
    Test_Check(build.first_new == 0 && build.table[1].serial == second, "a kept texture keeps its serial");
    R_BuildRelease(&build);
    R_RegistryClear();
}

/* A table reads the pixels it was built with, whatever the registry releases, registers or clears before the next one. */
static void table_holds_its_pixels(void) {
    uint8_t first[4 * 4 * 4], stays[4 * 4 * 4], later[4 * 4 * 4];
    static const uint8_t clear[4];
    fill(first, 4, 4, 1);
    fill(stays, 4, 4, 2);
    fill(later, 4, 4, 3);
    R_Build build = {0};
    R_RegistryClear();
    Test_Check(R_RegisterTexture(4, 4, first) == 0 && R_RegisterTexture(4, 4, stays) == 1, "two pictures");
    table_up(&build);
    R_ReleaseTexture(0);
    Test_Check(same_bytes(build.table[0].rgba8, first, sizeof first), "a released picture stays readable in the table");
    Test_Check(R_RegisterTexture(4, 4, later) == 0, "another picture takes its place");
    Test_Check(build.table[0].width == 4 && same_bytes(build.table[0].rgba8, first, sizeof first), "the table still has the first");

    table_up(&build);
    Test_Check(build.first_new == 0 && same_bytes(build.table[0].rgba8, later, sizeof later), "the next table has the other");
    Test_Check(same_bytes(build.table[1].rgba8, stays, sizeof stays), "and the one that stayed");

    /* The place of a released picture is a texture of the table too. */
    R_ReleaseTexture(0);
    table_up(&build);
    Test_Check(R_RegisterTexture(4, 4, first) == 0, "a picture takes the empty place");
    Test_Check(build.table[0].width == 1 && build.table[0].height == 1 && same_bytes(build.table[0].rgba8, clear, sizeof clear),
               "the table reads the clear pixel of the place that was empty");

    R_RegistryClear();
    Test_Check(same_bytes(build.table[1].rgba8, stays, sizeof stays), "a cleared registry leaves the table its pixels");
    table_up(&build);
    Test_Check(build.table_count == 0 && !build.table, "the next table is empty");
    R_BuildRelease(&build);
}

int main(void) {
    released_textures();
    table_holds_its_pixels();
    R_RegistryClear();
    uint8_t a[4 * 4 * 4];
    uint8_t b[4 * 4 * 4];
    fill(a, 4, 4, 1);
    fill(b, 4, 4, 2);
    const R_TextureHandle ta = R_RegisterTexture(4, 4, a);
    const R_TextureHandle tb = R_RegisterTexture(4, 4, b);
    Test_Check(ta != R_TEXTURE_NONE && tb != R_TEXTURE_NONE && ta != tb, "distinct content, distinct handles");
    uint8_t copy[sizeof(a)];
    memcpy(copy, a, sizeof(a));
    Test_Check(R_RegisterTexture(4, 4, copy) == ta, "equal content registers once");
    Test_Check(R_RegisterTexture(2, 8, copy) != ta, "same bytes with another size is another texture");
    Test_Check(R_RegisterTexture(0, 4, a) == R_TEXTURE_NONE && R_RegisterTexture(4, 4, NULL) == R_TEXTURE_NONE,
               "empty textures refused");
    {
        /* No fixed edge cap: a strip wider than the old 16384 size class registers. A byte size that
         * overflows size_t is refused before any texel is read. */
        const uint32_t wide = 20000;
        uint8_t *strip = calloc((size_t)wide * 4u, 1);
        Test_Check(strip && R_RegisterTexture(wide, 1, strip) != R_TEXTURE_NONE, "a texture wider than 16384 registers");
        free(strip);
        Test_Check(R_RegisterTexture(UINT32_MAX, UINT32_MAX, a) == R_TEXTURE_NONE, "a size that overflows is refused");
        const R_Scissor wide_scissor = {.enabled = true, .x = 0, .y = 0, .width = 20000, .height = 20000};
        const R_Scissor huge_scissor = {.enabled = true, .x = 8, .y = 0, .width = (uint32_t)INT32_MAX, .height = 4};
        Test_Check(R_ValidateScissor(&wide_scissor), "a scissor larger than 16384 is valid");
        Test_Check(!R_ValidateScissor(&huge_scissor), "a scissor the signed pixel type cannot hold is refused");
    }
    const R_Texture *held = R_TextureFromHandle(ta);
    Test_Check(held && held->width == 4 && held->height == 4 && held->rgba8 != a &&
                   !memcmp(held->rgba8, a, sizeof(a)),
               "registry keeps its own copy of the texels");

    /* No count bound: thousands of textures, each found again by content. */
    enum { MANY = 6000 };
    R_TextureHandle *handles = malloc(MANY * sizeof(*handles));
    Test_Check(handles != NULL, "allocate handle list");
    for (uint32_t i = 0; i < MANY; ++i) {
        uint8_t texels[2 * 2 * 4];
        memset(texels, 0, sizeof(texels));
        memcpy(texels, &i, sizeof(i));
        handles[i] = R_RegisterTexture(2, 2, texels);
        Test_Check(handles[i] != R_TEXTURE_NONE, "register one of many");
    }
    for (uint32_t i = 0; i < MANY; ++i) {
        uint8_t texels[2 * 2 * 4];
        memset(texels, 0, sizeof(texels));
        memcpy(texels, &i, sizeof(i));
        Test_Check(R_RegisterTexture(2, 2, texels) == handles[i], "many textures found again");
    }
    Test_Check(R_RegistryTextureCount() == MANY + 4, "only distinct content is stored");
    free(handles);

    R_MaterialSpec def = R_MaterialDefault(ta);
    const R_MaterialHandle m0 = R_RegisterMaterial(&def);
    Test_Check(m0 != R_MATERIAL_NONE && R_RegisterMaterial(&def) == m0, "equal materials register once");
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.depth_write = false;
    const R_MaterialHandle m1 = R_RegisterMaterial(&def);
    Test_Check(m1 != m0 && m1 != R_MATERIAL_NONE, "another blend is another material");
    R_MaterialSpec back;
    Test_Check(R_MaterialFromHandle(m1, &back) && back.texture == ta && back.state.blend_mode == R_BLEND_ALPHA &&
                   !back.state.depth_write,
               "material reads back");
    def.state.cull_mode = 9;
    Test_Check(R_RegisterMaterial(&def) == R_MATERIAL_NONE, "bad draw state refused");
    def = R_MaterialDefault(9999999);
    Test_Check(R_RegisterMaterial(&def) == R_MATERIAL_NONE, "unknown texture refused");
    for (uint32_t i = 0; i < 5000; ++i) {
        def = R_MaterialDefault(R_TEXTURE_NONE);
        def.state.alpha_compare = R_ALPHA_COMPARE_THRESHOLD;
        def.state.alpha_cutoff = (float)i / 5000.0f;
        Test_Check(R_RegisterMaterial(&def) != R_MATERIAL_NONE, "register one of many materials");
    }
    Test_Check(R_RegistryMaterialCount() == 5002, "many materials stored");

    /* A draw is validated, deep copied and freed. */
    const R_Vertex vertices[3] = {{{0, 0, 0}, {1, 0, 0, 1}, {0, 0}},
                                  {{1, 0, 0}, {0, 1, 0, 1}, {1, 0}},
                                  {{0, 1, 0}, {0, 0, 1, 1}, {0, 1}}};
    const uint32_t indices[3] = {0, 1, 2};
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = 3;
    draw.indices = indices;
    draw.index_count = 3;
    Test_Check(!R_ValidateDraw(&draw), "a draw without a material is refused");
    draw.material = m0;
    Test_Check(R_ValidateDraw(&draw), "valid draw accepted");
    draw.lit = true;
    Test_Check(!R_ValidateDraw(&draw), "a lit draw needs normals");
    draw.lit = false;
    uint32_t bad_indices[3] = {0, 1, 3};
    draw.indices = bad_indices;
    Test_Check(!R_ValidateDraw(&draw), "index past the vertices refused");
    draw.indices = indices;
    R_Draw *owned = R_DrawClone(&draw);
    Test_Check(owned && owned->vertices != vertices && owned->indices != indices &&
                   same_bytes(owned->vertices, vertices, sizeof(vertices)),
               "clone owns its arrays");
    R_DrawFree(owned);
    {
        /* Into caller memory: the same bytes as the owned clone, in a block the caller sizes and never frees. */
        const size_t clone_bytes = R_DrawCloneBytes(&draw);
        unsigned char *memory = malloc(clone_bytes ? clone_bytes : 1);
        R_Draw *into = clone_bytes && memory ? R_DrawCloneInto(memory, &draw) : NULL;
        Test_Check(clone_bytes && clone_bytes % 16u == 0 && into == (R_Draw *)memory &&
                       same_bytes(into->vertices, vertices, sizeof(vertices)) &&
                       same_bytes(into->indices, indices, sizeof(indices)) &&
                       (const unsigned char *)into->indices + sizeof(indices) <= memory + clone_bytes,
                   "a clone into caller memory fits the bytes it asked for");
        draw.lit = true;
        Test_Check(R_DrawCloneBytes(&draw) > 0 && !R_DrawCloneInto(memory, &draw),
                   "a clone into caller memory refuses an invalid draw");
        draw.lit = false;
        free(memory);
    }

    /* Quads: one draw, two triangles each, pixel to clip mapping, top left origin. */
    const R_DrawQuad quads[2] = {{.x = 0, .y = 0, .width = 160, .height = 120, .src_x = 0, .src_y = 0, .src_width = 4,
                              .src_height = 4, .color = {1, 1, 1, 1}},
                             {.x = 160, .y = 120, .width = 160, .height = 120, .src_x = 2, .src_y = 2,
                              .src_width = 2, .src_height = 2, .color = {1, 0, 0, 1}}};
    R_Draw *q = R_DrawFromQuads(quads, 2, m0, 320.0f, 240.0f, &(R_Scissor){0, 0, 100, 100, true});
    Test_Check(q && q->vertex_count == 8 && q->index_count == 12 && q->scissor.enabled && q->ref_width == 320.0f,
               "quads build one draw");
    Test_Check(fabsf(q->vertices[0].position[0] + 1.0f) < 1e-6f && fabsf(q->vertices[0].position[1] - 1.0f) < 1e-6f &&
                   fabsf(q->vertices[2].position[0]) < 1e-6f && fabsf(q->vertices[2].position[1]) < 1e-6f,
               "quad corners map to clip space");
    Test_Check(fabsf(q->vertices[4].uv[0] - 0.5f) < 1e-6f && fabsf(q->vertices[6].uv[1] - 1.0f) < 1e-6f,
               "quad source texels map to uv");
    Test_Check(R_ValidateDraw(q), "quad draw is valid");
    {
        /* The same quads into caller memory are the same draw as the owned one. */
        const size_t quad_bytes = R_DrawQuadsBytes(2);
        unsigned char *memory = malloc(quad_bytes ? quad_bytes : 1);
        R_Draw *into = quad_bytes && memory
                                 ? R_DrawFromQuadsInto(memory, quads, 2, m0, 320.0f, 240.0f,
                                                             &(R_Scissor){0, 0, 100, 100, true})
                                 : NULL;
        Test_Check(quad_bytes && quad_bytes % 16u == 0 && into == (R_Draw *)memory && q &&
                       into->vertex_count == q->vertex_count && into->index_count == q->index_count &&
                       !memcmp(into->vertices, q->vertices, q->vertex_count * sizeof(R_Vertex)) &&
                       !memcmp(into->indices, q->indices, q->index_count * sizeof(uint32_t)) &&
                       R_ValidateDraw(into),
                   "quads into caller memory build the draw the owned form builds");
        Test_Check(!R_DrawFromQuadsInto(memory, quads, 0, m0, 320.0f, 240.0f, NULL) && R_DrawQuadsBytes(0) == 0 &&
                       !R_DrawFromQuadsInto(NULL, quads, 2, m0, 320.0f, 240.0f, NULL) &&
                       !R_DrawFromQuadsInto(memory, quads, 2, m0, 0.0f, 240.0f, NULL),
                   "quads into caller memory refuse no quads, no memory and no design size");
        free(memory);
    }
    R_DrawFree(q);
    Test_Check(R_DrawFromQuads(quads, 0, m0, 320.0f, 240.0f, NULL) == NULL, "no quads is refused");

    float x[16], y[16], out[16];
    R_MatrixIdentity(x);
    R_MatrixIdentity(y);
    x[12] = 3.0f;
    y[0] = 2.0f;
    R_MatrixMultiply(out, x, y);
    Test_Check(out[0] == 2.0f && out[12] == 3.0f, "matrices multiply column major");

    /* Passes for the GPU backend: one pass per draw, matrices folded with depth moved to GPU clip, viewport and scissor
     * scaled to the target, a texture table in handle order that only changes when a texture is added. */
    {
        R_Vertex pv[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
        const uint32_t pi[3] = {0, 1, 2};
        R_MaterialSpec textured = R_MaterialDefault(tb);
        textured.state.cull_mode = R_CULL_BACK;
        textured.state.blend_mode = R_BLEND_ALPHA;
        const R_MaterialHandle mt = R_RegisterMaterial(&textured);
        const R_MaterialHandle mp = R_RegisterMaterial(&(R_MaterialSpec){.texture = R_TEXTURE_NONE,
                                                                        .state = R_MaterialDefault(R_TEXTURE_NONE).state});
        R_Draw d[2];
        for (int i = 0; i < 2; ++i) {
            R_DrawInit(&d[i]);
            d[i].vertices = pv;
            d[i].vertex_count = 3;
            d[i].indices = pi;
            d[i].index_count = 3;
        }
        d[0].material = mt;
        d[0].ref_width = 320.0f;
        d[0].ref_height = 240.0f;
        d[0].viewport = (R_Viewport){80.0f, 60.0f, 160.0f, 120.0f, 0.0f, 1.0f, true};
        d[0].scissor = (R_Scissor){10, 20, 30, 40, true};
        d[0].fog = (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0.1f, 0.2f, 0.3f, 1.0f},
                                .near_plane = 0.2f, .far_plane = 0.9f};
        d[1].material = mp;
        d[1].model[12] = 2.0f;
        Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "the fog level is set to On");
        const R_Draw *ptrs[2] = {&d[0], &d[1]};
        const float clear[4] = {0.1f, 0.2f, 0.3f, 1.0f};
        R_CommandList list = {0};
        R_Build build = {0};
        R_Begin(&list, clear);
        Test_Check(mt != R_MATERIAL_NONE && mp != R_MATERIAL_NONE &&
                       R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT),
                   "native draws build passes");
        Test_Check(list.pass_count == 2 && R_Validate(&list), "one valid pass per draw");
        Test_Check(list.passes[0].clear_flags == R_CLEAR_ALL && list.passes[1].clear_flags == 0 &&
                       list.passes[0].clear_color[2] == 0.3f,
                   "the first pass clears and later passes keep the picture");
        const float *m0p = list.passes[0].projection.matrix, *m1p = list.passes[1].projection.matrix;
        Test_Check(m0p[0] == 1.0f && m0p[10] == 0.5f && m0p[14] == 0.5f && m1p[12] == 2.0f && m1p[14] == 0.5f,
                   "matrices fold with depth moved from GL clip to GPU clip");
        Test_Check(list.passes[0].viewport.enabled && list.passes[0].viewport.x == 160.0f &&
                       list.passes[0].viewport.y == 120.0f && list.passes[0].viewport.width == 320.0f &&
                       list.passes[0].viewport.height == 240.0f && !list.passes[1].viewport.enabled,
                   "a design space viewport scales to the target");
        Test_Check(list.passes[0].scissor.enabled && list.passes[0].scissor.x == 20 && list.passes[0].scissor.y == 40 &&
                       list.passes[0].scissor.width == 60 && list.passes[0].scissor.height == 80,
                   "a design space scissor scales to the target");
        Test_Check(list.passes[0].fog.enabled && list.passes[0].fog.near_plane == 0.2f && !list.passes[1].fog.enabled,
                   "fog rides with its draw");
        Test_Check(build.table_changed && build.table_count == R_RegistryTextureCount() &&
                       list.passes[0].mesh.textures == build.table &&
                       list.passes[0].mesh.materials[0].texture_index == tb &&
                       list.passes[1].mesh.materials[0].texture_index == R_TEXTURE_NONE,
                   "a texture handle is its index in the table");
        Test_Check(list.passes[0].draw_states[0].cull_mode == R_CULL_BACK &&
                       list.passes[0].draw_states[0].blend_mode == R_BLEND_ALPHA,
                   "draw state comes from the material");
        R_Mesh resources = R_BuildResources(&build);
        Test_Check(R_ValidateMesh(&resources) && resources.textures == build.table &&
                       resources.texture_count == build.table_count && build.first_new == 0,
                   "the resource mesh is valid and holds the table, all of it new the first time");
        /* The same registry builds the same table. */
        R_Free(&list);
        const R_Texture *table_before = build.table;
        R_Begin(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) && !build.table_changed &&
                       build.table == table_before,
                   "an unchanged registry keeps its table");
        /* Off draws no fog at all, keeps the colour and mix, and the other draw stays unfogged. Volumetric rebuilds
         * the same fog as the smooth atmosphere. */
        Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "the fog level is set to Off");
        R_Free(&list);
        R_Begin(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) &&
                       !list.passes[0].fog.enabled && !list.passes[1].fog.enabled &&
                       list.passes[0].fog.color[2] == 0.3f && R_Validate(&list),
                   "fog level Off suppresses the fog of a draw");
        Test_Check(R_FogSetLevel(R_FOG_LEVEL_ENHANCED), "the fog level is set to Enhanced");
        R_Free(&list);
        R_Begin(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) &&
                       list.passes[0].fog.enabled && list.passes[0].fog.mode == R_FOG_ENHANCED &&
                       list.passes[0].fog.near_plane == 0.2f && !list.passes[1].fog.enabled && R_Validate(&list),
                   "fog level Enhanced keeps the authentic range of a draw");
        Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "the fog level is set back to On");
        R_Free(&list);
        R_Begin(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) &&
                       list.passes[0].fog.enabled && list.passes[0].fog.mode == R_FOG_LINEAR_DEPTH &&
                       list.passes[0].fog.near_plane == 0.2f,
                   "fog level On restores the cartridge fog of a draw");
        /* A new texture makes a new table. */
        R_Free(&list);
        uint8_t c[4 * 4 * 4];
        fill(c, 4, 4, 9);
        const size_t before_count = build.table_count;
        Test_Check(R_RegisterTexture(4, 4, c) != R_TEXTURE_NONE, "a new texture registers");
        R_Begin(&list, clear);
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) && build.table_changed &&
                       build.table_count == before_count + 1 && build.first_new == before_count,
                   "a new texture makes a new table that keeps the old textures in place");
        /* A draw the backend cannot make yet refuses the whole list and leaves it as it was. */
        R_Free(&list);
        R_Begin(&list, clear);
        d[1].use_guest_matrices = true;
        Test_Check(!R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_THREE_POINT) && list.pass_count == 0,
                   "a draw that needs the guest's matrices refuses the list");
        d[1].use_guest_matrices = false;
        Test_Check(!R_BuildPasses(&list, &build, ptrs, 2, 0, 480, clear, R_TEXFILTER_THREE_POINT) &&
                       list.pass_count == 0,
                   "a target with no width is refused");
        d[1].use_guest_matrices = false;
        Test_Check(!R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_POINT + 1u) &&
                       list.pass_count == 0,
                   "a texture filter mode that does not exist is refused");
        Test_Check(R_BuildPasses(&list, &build, ptrs, 2, 640, 480, clear, R_TEXFILTER_POINT) &&
                       list.passes[0].texture_filter == R_TEXFILTER_POINT && R_Validate(&list),
                   "the pass carries the texture filter mode");
        R_Free(&list);
        R_BuildRelease(&build);
        Test_Check(build.table == NULL && build.capacity == 0, "release leaves the build zeroed");
    }

    /* Lit draws: a lit pass carries the model matrix, the normals and the frame's light set. Without a light set the
     * builder refuses a lit draw, and a pass that asks for light it cannot have does not validate. */
    {
        R_Vertex lv[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
        const float ln[3][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
        const uint32_t li[3] = {0, 1, 2};
        const R_MaterialHandle lit_material = R_RegisterMaterial(
            &(R_MaterialSpec){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
        R_Draw ld;
        R_DrawInit(&ld);
        ld.vertices = lv;
        ld.vertex_count = 3;
        ld.indices = li;
        ld.index_count = 3;
        ld.material = lit_material;
        ld.normals = ln;
        ld.lit = true;
        ld.weapon_pass = true;
        ld.model[12] = 5.0f;
        const R_Draw *lp[1] = {&ld};
        const MoTechLightRow lamps[2] = {{.position = {0, 0, 1}, .inverse_range = 0.5f, .radiance = {1, 1, 1}},
                                         {.position = {4, 0, 1}, .inverse_range = 0.5f, .radiance = {1, 0, 0}}};
        const MoTechShadowTile shades[1] = {{.scale = 1, .strength = 1, .caster = 1}};
        const R_LightSet light_set = {.lights = lamps, .light_count = 2, .world_light_count = 1, .tiles = shades,
                                      .tile_count = 1, .atlas_side = 64, .camera = {0, 0, 10}};
        R_CommandList ll = {0};
        R_Build lb = {0};
        R_Begin(&ll, NULL);
        Test_Check(!R_BuildPasses(&ll, &lb, lp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && ll.pass_count == 0,
                   "a lit draw is refused while the build has no light set");
        R_BuildSetLights(&lb, &light_set);
        Test_Check(R_BuildPasses(&ll, &lb, lp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && ll.pass_count == 1 &&
                       R_Validate(&ll),
                   "a lit draw builds once the build has a light set");
        Test_Check(ll.passes[0].lit && ll.passes[0].weapon_pass && ll.passes[0].lights == &light_set &&
                       ll.passes[0].mesh.normals == ln && ll.passes[0].model[12] == 5.0f,
                   "the lit pass carries the model matrix, the normals, the weapon flag and the light set");
        R_Pass bad = ll.passes[0];
        bad.lights = NULL;
        Test_Check(!R_ValidatePass(&bad), "a lit pass without lights does not validate");
        bad = ll.passes[0];
        bad.mesh.normals = NULL;
        Test_Check(!R_ValidatePass(&bad), "a lit pass without normals does not validate");
        R_LightSet crooked = light_set;
        crooked.world_light_count = 3;
        bad = ll.passes[0];
        bad.lights = &crooked;
        Test_Check(!R_ValidatePass(&bad), "more world lights than lights does not validate");
        crooked = light_set;
        crooked.atlas_side = 0;
        Test_Check(!R_ValidatePass(&bad), "shadow tiles without an atlas do not validate");
        crooked = light_set;
        crooked.preview_count = 1;
        bad.lighting = (R_LightState){.enabled = true, .diffuse_direction = {0, 0, 1}};
        bad.own_shadow = 3;
        Test_Check(R_ValidatePass(&bad), "a preview names the row behind the lights");
        bad.own_shadow = 2;
        Test_Check(!R_ValidatePass(&bad), "a light of the frame is no row of a preview");
        bad.own_shadow = 4;
        Test_Check(!R_ValidatePass(&bad), "a row that does not exist does not validate");
        bad.own_shadow = 0;
        bad.lighting.rim = 0.5f;
        bad.lighting.rim_direction[2] = -1.0f;
        crooked.outline_count = 1;
        Test_Check(!R_ValidatePass(&bad), "a light behind with no outline does not validate");
        bad.outline = 2;
        Test_Check(!R_ValidatePass(&bad), "an outline that does not exist does not validate");
        bad.outline = 1;
        Test_Check(R_ValidatePass(&bad), "the light behind shows on the outline of its preview");
        bad.lighting.rim = 0.0f;
        Test_Check(!R_ValidatePass(&bad), "no light behind has no outline");
        bad = ll.passes[0];
        bad.pickup = true;
        Test_Check(!R_ValidatePass(&bad), "a pickup that no level lights does not validate");
        R_Free(&ll);
        R_BuildRelease(&lb);
    }

    /* Depth clear markers: the draw after a marker clears the depth and keeps the colour, the first pass clears both, and a
     * marker with no draw after it clears nothing. */
    {
        R_Vertex dv[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
        const uint32_t di[3] = {0, 1, 2};
        const R_MaterialHandle dm = R_RegisterMaterial(
            &(R_MaterialSpec){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
        R_Draw d0;
        R_DrawInit(&d0);
        d0.vertices = dv;
        d0.vertex_count = 3;
        d0.indices = di;
        d0.index_count = 3;
        d0.material = dm;
        R_Draw *marker = R_DrawDepthClear();
        Test_Check(marker != NULL && marker->depth_clear && !R_ValidateDraw(marker),
                   "a depth clear marker is a marker and not a valid mesh");
        const float black[4] = {0, 0, 0, 1};
        const R_Draw *seq[5] = {marker, &d0, marker, &d0, marker};
        R_CommandList dl = {0};
        R_Build db = {0};
        R_Begin(&dl, black);
        Test_Check(marker && R_BuildPasses(&dl, &db, seq, 5, 64, 64, black, R_TEXFILTER_HARDWARE) &&
                       dl.pass_count == 2 && R_Validate(&dl),
                   "markers make no pass of their own: two draws, two passes");
        if (dl.pass_count == 2) {
            Test_Check(dl.passes[0].clear_flags == R_CLEAR_ALL,
                       "a marker before the first draw leaves the first pass clearing colour and depth");
            Test_Check(dl.passes[1].clear_flags == R_CLEAR_DEPTH && dl.passes[1].clear_depth == 1.0f,
                       "the draw after a marker clears the depth and keeps the colour");
        }
        R_Free(&dl);
        R_BuildRelease(&db);
        R_DrawFree(marker);
    }

    /* World draws: vertex coloured arena geometry has no normals (F3DEX2 lighting is off). A world_lit draw still gets the
     * frame's dynamic lights (lava glow, weapon flashes, inferred fixtures): the build derives unit normals from the
     * triangles, the baked vertex colours stay, and a frame with no lights leaves the draw unlit. */
    {
        /* A floor quad in the XZ plane facing +Y (counter clockwise seen from above) and a wall quad facing +Z. */
        R_Vertex wv[8] = {
            {{0, 0, 0}, {0.4f, 0.2f, 0.1f, 1}, {0, 0}}, {{0, 0, 1}, {0.4f, 0.2f, 0.1f, 1}, {0, 1}},
            {{1, 0, 1}, {0.4f, 0.2f, 0.1f, 1}, {1, 1}}, {{1, 0, 0}, {0.4f, 0.2f, 0.1f, 1}, {1, 0}},
            {{0, 0, 5}, {0.3f, 0.3f, 0.3f, 1}, {0, 0}}, {{1, 0, 5}, {0.3f, 0.3f, 0.3f, 1}, {1, 0}},
            {{1, 1, 5}, {0.3f, 0.3f, 0.3f, 1}, {1, 1}}, {{0, 1, 5}, {0.3f, 0.3f, 0.3f, 1}, {0, 1}}};
        const uint32_t wi[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
        const R_MaterialHandle world_material = R_RegisterMaterial(
            &(R_MaterialSpec){.texture = R_TEXTURE_NONE, .state = R_MaterialDefault(R_TEXTURE_NONE).state});
        R_Draw wd;
        R_DrawInit(&wd);
        wd.vertices = wv;
        wd.vertex_count = 8;
        wd.indices = wi;
        wd.index_count = 12;
        wd.material = world_material;
        wd.world_lit = true; /* no normals, lit false */
        const R_Draw *wp[1] = {&wd};
        const MoTechLightRow glow[1] = {
            {.position = {0.5f, 2, 0.5f}, .inverse_range = 0.1f, .radiance = {1.0f, 0.17f, 0.04f}, .outer_cosine = -2}};
        const R_LightSet world_set = {.lights = glow, .light_count = 1, .world_light_count = 1};
        const R_LightSet no_lights = {0};
        R_CommandList wl = {0};
        R_Build wb = {0};
        R_Begin(&wl, NULL);
        R_BuildSetLights(&wb, &world_set);
        Test_Check(R_BuildPasses(&wl, &wb, wp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && wl.pass_count == 1 &&
                       R_Validate(&wl),
                   "a world draw with no normals builds when the frame has lights");
        const R_Pass *wpass = &wl.passes[0];
        Test_Check(wpass->lit && !wpass->weapon_pass && wpass->lights == &world_set && wpass->mesh.normals != NULL,
                   "the world draw is lit by the frame's lights: dynamic light reaches vertex coloured geometry");
        bool unit = true;
        for (size_t i = 0; wpass->mesh.normals && i < 8; ++i) {
            const float *n = wpass->mesh.normals[i];
            const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            unit = unit && fabsf(len - 1.0f) < 1e-5f;
        }
        Test_Check(unit, "the derived normals are unit length");
        Test_Check(wpass->mesh.normals && wpass->mesh.normals[0][1] > 0.999f && wpass->mesh.normals[2][1] > 0.999f &&
                       wpass->mesh.normals[5][2] > 0.999f && wpass->mesh.normals[7][2] > 0.999f,
                   "the floor faces up and the wall faces the viewer, so the lava above the floor lights its top");
        Test_Check(wpass->mesh.vertices[0].color[0] == 0.4f && wpass->mesh.vertices[0].color[1] == 0.2f,
                   "the baked vertex colours stay as they were: the light adds to them");
        R_Free(&wl);

        /* A frame with no lights leaves the world draw as its baked colours, and a new frame gives the normals back. */
        R_Begin(&wl, NULL);
        R_BuildSetLights(&wb, &no_lights);
        Test_Check(R_BuildPasses(&wl, &wb, wp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && wl.pass_count == 1 &&
                       !wl.passes[0].lit && wl.passes[0].mesh.normals == NULL && wb.normal_block_count == 0,
                   "a world draw in a frame with no lights stays unlit and derives nothing");
        R_Free(&wl);
        R_Begin(&wl, NULL);
        R_BuildSetLights(&wb, &world_set);
        Test_Check(R_BuildPasses(&wl, &wb, wp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && wb.normal_block_count == 1,
                   "the derived normals of a frame are kept for that frame");
        R_BuildSetLights(&wb, &world_set);
        Test_Check(wb.normal_block_count == 0, "the next frame's light set gives the derived normals back");
        R_Free(&wl);
        /* A steady frame derives its normals into the blocks the last frame left: nothing new is made. */
        float(*const kept)[3] = wb.normal_blocks[0];
        const size_t made = wb.normal_block_made;
        R_Begin(&wl, NULL);
        Test_Check(R_BuildPasses(&wl, &wb, wp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) && wb.normal_block_count == 1 &&
                       wb.normal_block_made == made && wb.normal_blocks[0] == kept && wl.passes[0].mesh.normals == kept,
                   "the next frame derives its normals into the block of the last");
        R_Free(&wl);
        R_BuildSetLights(&wb, &world_set);
        R_BuildRelease(&wb);
        Test_Check(wb.normal_blocks == NULL && wb.normal_block_count == 0, "release frees the derived normals");
    }

    /* Resolution independence: the same draw on targets from a pixel to far past any display, with no table or size to
     * outgrow. Viewport and scissor scale linearly, and a scissor scaled past the pixel type is cut and not wrapped. */
    {
        R_Vertex rv[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}}, {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
        const uint32_t ri[3] = {0, 1, 2};
        const R_MaterialHandle flat = R_RegisterMaterial(&(R_MaterialSpec){.texture = R_TEXTURE_NONE,
                                                                         .state = R_MaterialDefault(R_TEXTURE_NONE).state});
        R_Draw rd;
        R_DrawInit(&rd);
        rd.vertices = rv;
        rd.vertex_count = 3;
        rd.indices = ri;
        rd.index_count = 3;
        rd.material = flat;
        rd.ref_width = 320.0f;
        rd.ref_height = 240.0f;
        rd.viewport = (R_Viewport){80.0f, 60.0f, 160.0f, 120.0f, 0.0f, 1.0f, true};
        rd.scissor = (R_Scissor){10, 20, 30, 40, true};
        const R_Draw *rp[1] = {&rd};
        const uint32_t sizes[] = {1u, 7u, 320u, 640u, 100000u, 1000000u, 2147483647u};
        for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
            R_CommandList rl = {0};
            R_Build rb = {0};
            R_Begin(&rl, NULL);
            const bool built = R_BuildPasses(&rl, &rb, rp, 1, sizes[s], sizes[s], NULL, R_TEXFILTER_HARDWARE);
            Test_Check(built && rl.pass_count == 1 && R_Validate(&rl), "a draw builds for every target size");
            const double scale = (double)sizes[s] / 320.0;
            Test_Check(fabs((double)rl.passes[0].viewport.width - 160.0 * scale) <= 160.0 * scale * 1e-6 + 1e-6,
                       "the viewport scales with the target");
            Test_Check(rl.passes[0].scissor.enabled && rl.passes[0].scissor.width >= 1 &&
                           (uint64_t)rl.passes[0].scissor.x + rl.passes[0].scissor.width <= (uint64_t)INT32_MAX,
                       "the scissor stays inside the pixel type");
            R_Free(&rl);
            R_BuildRelease(&rb);
        }
        /* A scissor scaled far past the pixel type is cut, and one wholly outside the surface draws nothing. */
        rd.scissor = (R_Scissor){100000, 0, 10, 10, true};
        R_CommandList far_list = {0};
        R_Build far_build = {0};
        R_Begin(&far_list, NULL);
        Test_Check(R_BuildPasses(&far_list, &far_build, rp, 1, 2147483647u, 2147483647u, NULL, R_TEXFILTER_HARDWARE) &&
                       far_list.pass_count == 0,
                   "a scissor past the pixel type draws nothing and does not wrap");
        R_Free(&far_list);
        R_BuildRelease(&far_build);

        /* A per draw scissor: a design space of 1280 by 960 in quarter pixel legacy units, enabled, with the
         * viewport disabled. At a 640 by 480 target the units halve. */
        rd.viewport.enabled = false;
        rd.ref_width = 1280.0f;
        rd.ref_height = 960.0f;
        rd.scissor = (R_Scissor){40, 80, 200, 120, true};
        R_CommandList quarter_list = {0};
        R_Build quarter_build = {0};
        R_Begin(&quarter_list, NULL);
        Test_Check(R_BuildPasses(&quarter_list, &quarter_build, rp, 1, 640, 480, NULL, R_TEXFILTER_HARDWARE) &&
                       quarter_list.pass_count == 1 && !quarter_list.passes[0].viewport.enabled &&
                       quarter_list.passes[0].scissor.enabled && quarter_list.passes[0].scissor.x == 20 &&
                       quarter_list.passes[0].scissor.y == 40 && quarter_list.passes[0].scissor.width == 100 &&
                       quarter_list.passes[0].scissor.height == 60,
                   "a quarter pixel design space scissor with no viewport scales to the target");
        R_Free(&quarter_list);
        R_BuildRelease(&quarter_build);

        /* A registry cleared between builds is a new table: nothing of the old one is kept. */
        R_RegistryClear();
        uint8_t first_texels[4 * 4 * 4], second_texels[4 * 4 * 4];
        fill(first_texels, 4, 4, 21);
        fill(second_texels, 4, 4, 22);
        const R_TextureHandle t1 = R_RegisterTexture(4, 4, first_texels);
        R_MaterialSpec after_clear = R_MaterialDefault(t1);
        rd.material = R_RegisterMaterial(&after_clear);
        rd.scissor.enabled = false;
        R_CommandList clear_list = {0};
        R_Build clear_build = {0};
        R_Begin(&clear_list, NULL);
        Test_Check(R_BuildPasses(&clear_list, &clear_build, rp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) &&
                       clear_build.table_changed && clear_build.first_new == 0 && clear_build.table_count == 1,
                   "the first table after a registry clear is all new");
        R_Free(&clear_list);
        R_RegistryClear();
        const R_TextureHandle t2 = R_RegisterTexture(4, 4, second_texels);
        after_clear = R_MaterialDefault(t2);
        rd.material = R_RegisterMaterial(&after_clear);
        R_Begin(&clear_list, NULL);
        Test_Check(R_BuildPasses(&clear_list, &clear_build, rp, 1, 64, 64, NULL, R_TEXFILTER_HARDWARE) &&
                       clear_build.table_changed && clear_build.first_new == 0 && clear_build.table_count == 1,
                   "a registry cleared and refilled to the same size keeps nothing of the old table");
        R_Free(&clear_list);
        R_BuildRelease(&clear_build);
    }

    R_RegistryClear();
    Test_Check(R_RegistryTextureCount() == 0 && R_TextureFromHandle(ta) == NULL, "clear drops the registry");
    return 0;
}
