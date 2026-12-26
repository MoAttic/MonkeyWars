/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Textures, materials, draws and the passes built from them, on odd sizes and hostile values. */
#include "renderer/r_draw.h"
#include "test_check.h"

#include <float.h>
#include <math.h>
#include <string.h>

static const uint32_t sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
enum { SIZE_COUNT = sizeof sizes / sizeof sizes[0] };

static const R_Vertex triangle[3] = {
    {.position = {0.0f, 0.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
    {.position = {1.0f, 0.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
    {.position = {0.0f, 1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
};
static const uint32_t corners[3] = {0, 1, 2};

static bool near_to(double a, double b) {
    return fabs(a - b) <= 1e-4 * (1.0 + fabs(b));
}

static R_MaterialHandle plain_material(void) {
    const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle handle = R_RegisterMaterial(&spec);
    Test_Check(handle != R_MATERIAL_NONE, "an untextured material registers");
    return handle;
}

static R_Draw triangle_draw(R_MaterialHandle material) {
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = triangle;
    draw.vertex_count = 3;
    draw.indices = corners;
    draw.index_count = 3;
    draw.material = material;
    return draw;
}

static void texture_registry_refuses_bad_sizes(void) {
    R_RegistryClear();
    const uint8_t texel[4] = {1, 2, 3, 4};
    Test_Check(R_RegisterTexture(0, 1, texel) == R_TEXTURE_NONE, "zero width is refused");
    Test_Check(R_RegisterTexture(1, 0, texel) == R_TEXTURE_NONE, "zero height is refused");
    Test_Check(R_RegisterTexture(1, 1, NULL) == R_TEXTURE_NONE, "NULL texels are refused");
    Test_Check(R_RegisterTexture(UINT32_MAX, UINT32_MAX, texel) == R_TEXTURE_NONE,
               "an overflowing size is refused");
    Test_Check(R_RegistryTextureCount() == 0, "a refused texture is not counted");
    Test_Check(R_TextureFromHandle(0) == NULL && R_TextureFromHandle(R_TEXTURE_NONE) == NULL,
               "dead handles read NULL");
}

static void texture_registry_keeps_odd_shapes_apart(void) {
    R_RegistryClear();
    const uint32_t odd[][2] = {{1, 1}, {1337, 777}, {777, 1337}, {419, 1999}, {1, 7}, {7, 1}};
    uint8_t *texels = calloc((size_t)1337 * 777, 4);
    Test_Check(texels != NULL, "texel memory");
    R_TextureHandle handles[sizeof odd / sizeof odd[0]];
    for (size_t i = 0; i < sizeof odd / sizeof odd[0]; ++i) {
        handles[i] = R_RegisterTexture(odd[i][0], odd[i][1], texels);
        Test_Check(handles[i] == (R_TextureHandle)i,
                   "each shape of equal bytes is its own texture");
        const R_Texture *texture = R_TextureFromHandle(handles[i]);
        Test_Check(texture && texture->width == odd[i][0] && texture->height == odd[i][1] &&
                       texture->rgba8 != texels,
                   "the registry keeps its own copy at the asked size");
    }
    Test_Check(R_RegisterTexture(1337, 777, texels) == handles[1], "equal content registers once");
    texels[(size_t)1337 * 777 * 4 - 1] = 9;
    Test_Check(R_RegisterTexture(1337, 777, texels) != handles[1],
               "the last byte tells two images apart");
    free(texels);
}

static void texture_registry_grows_past_its_first_tables(void) {
    R_RegistryClear();
    const uint64_t epoch = R_RegistryEpoch();
    for (uint32_t i = 0; i < 500; ++i) {
        uint8_t texel[4];
        memcpy(texel, &i, sizeof texel);
        Test_Check(R_RegisterTexture(1, 1, texel) == i, "handles count up through every growth");
    }
    for (uint32_t i = 0; i < 500; ++i) {
        const R_Texture *texture = R_TextureFromHandle(i);
        uint32_t stored;
        Test_Check(texture != NULL, "every handle reads back");
        memcpy(&stored, texture->rgba8, sizeof stored);
        Test_Check(stored == i, "growth moves no texels");
    }
    Test_Check(R_RegistryEpoch() == epoch, "growth keeps the epoch");
    R_RegistryClear();
    Test_Check(R_RegistryEpoch() == epoch + 1 && R_RegistryTextureCount() == 0,
               "a clear moves the epoch");
}

static void material_registry_refuses_hostile_state(void) {
    R_RegistryClear();
    Test_Check(R_RegisterMaterial(NULL) == R_MATERIAL_NONE, "NULL definition");
    const float bad[] = {NAN, INFINITY, -INFINITY, -1.0f, 2.0f};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
        spec.state.alpha_cutoff = bad[i];
        Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE, "bad alpha cutoff");
        spec = R_MaterialDefault(R_TEXTURE_NONE);
        spec.state.tint_amount = bad[i];
        Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE, "bad tint amount");
        spec = R_MaterialDefault(R_TEXTURE_NONE);
        spec.state.glyph_shadow_strength = bad[i];
        Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE, "bad shadow strength");
    }
    R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    spec.state.combine[R_COMBINE_SLOTS - 1] = R_CI_COUNT;
    Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE, "a combiner selector past the inputs");
    spec = R_MaterialDefault(R_TEXTURE_NONE);
    spec.state.tile_shift_t = 16;
    Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE, "a tile shift past 15");
    spec = R_MaterialDefault(0);
    Test_Check(R_RegisterMaterial(&spec) == R_MATERIAL_NONE,
               "a texture the registry does not hold");
    Test_Check(!R_MaterialFromHandle(R_MATERIAL_NONE, NULL) && R_RegistryMaterialCount() == 0,
               "nothing registered");
    for (uint32_t i = 0; i < 200; ++i) {
        spec = R_MaterialDefault(R_TEXTURE_NONE);
        spec.state.tint_amount = (float)i / 200.0f;
        Test_Check(R_RegisterMaterial(&spec) == i, "distinct materials grow the table");
        Test_Check(R_RegisterMaterial(&spec) == i, "equal materials register once");
    }
}

static void draw_validation_refuses_non_finite(void) {
    R_RegistryClear();
    const R_MaterialHandle material = plain_material();
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t b = 0; b < 3; ++b) {
        for (size_t field = 0; field < 9; ++field) {
            R_Vertex vertices[3];
            memcpy(vertices, triangle, sizeof vertices);
            float *values = vertices[2].position;
            if (field >= 3)
                values = field < 7 ? &vertices[2].color[field - 3] : &vertices[2].uv[field - 7];
            else
                values += field;
            *values = bad[b];
            R_Draw draw = triangle_draw(material);
            draw.vertices = vertices;
            Test_Check(!R_ValidateDraw(&draw), "a non finite vertex value");
        }
        R_Draw draw = triangle_draw(material);
        draw.model[7] = bad[b];
        Test_Check(!R_ValidateDraw(&draw), "a non finite model matrix");
        draw = triangle_draw(material);
        draw.view[15] = bad[b];
        Test_Check(!R_ValidateDraw(&draw), "a non finite view matrix");
        draw = triangle_draw(material);
        draw.projection[0] = bad[b];
        Test_Check(!R_ValidateDraw(&draw), "a non finite projection");
        draw = triangle_draw(material);
        draw.ref_width = bad[b];
        draw.ref_height = 1.0f;
        Test_Check(!R_ValidateDraw(&draw), "a non finite design width");
        const float normals[3][3] = {{0.0f, 0.0f, 1.0f}, {0.0f, bad[b], 1.0f}, {0.0f, 0.0f, 1.0f}};
        draw = triangle_draw(material);
        draw.normals = normals;
        Test_Check(!R_ValidateDraw(&draw), "a non finite normal");
    }
    R_Vertex tiny[3];
    memcpy(tiny, triangle, sizeof tiny);
    tiny[0].position[0] = FLT_TRUE_MIN;
    tiny[1].uv[1] = -FLT_TRUE_MIN;
    R_Draw draw = triangle_draw(material);
    draw.vertices = tiny;
    Test_Check(R_ValidateDraw(&draw), "subnormal values are finite and accepted");
}

static void draw_validation_refuses_bad_counts_and_pointers(void) {
    R_RegistryClear();
    const R_MaterialHandle material = plain_material();
    Test_Check(!R_ValidateDraw(NULL) && !R_DrawClone(NULL) && R_DrawCloneBytes(NULL) == 0,
               "NULL draw");
    R_Draw draw = triangle_draw(material);
    draw.vertices = NULL;
    Test_Check(!R_ValidateDraw(&draw), "NULL vertices");
    draw = triangle_draw(material);
    draw.indices = NULL;
    Test_Check(!R_ValidateDraw(&draw), "NULL indices");
    draw = triangle_draw(material);
    draw.vertex_count = 0;
    Test_Check(!R_ValidateDraw(&draw), "no vertices");
    draw = triangle_draw(material);
    draw.index_count = 2;
    Test_Check(!R_ValidateDraw(&draw), "a partial triangle");
    draw = triangle_draw(material);
    draw.vertex_count = 2;
    Test_Check(!R_ValidateDraw(&draw), "an index past the vertices");
    draw = triangle_draw(material);
    draw.lit = true;
    Test_Check(!R_ValidateDraw(&draw), "lit without normals");
    draw = triangle_draw(material);
    draw.model_factor_count = 1;
    Test_Check(!R_ValidateDraw(&draw), "a factor count with no factors");
    draw = triangle_draw(material);
    draw.scissor = (R_Scissor){.width = 0, .height = 1, .enabled = true};
    Test_Check(!R_ValidateDraw(&draw), "an empty scissor");
    draw = triangle_draw(material);
    draw.ref_width = 640.0f;
    Test_Check(!R_ValidateDraw(&draw), "a design width without a height");
    draw.ref_height = -480.0f;
    Test_Check(!R_ValidateDraw(&draw), "a negative design height");
    draw = triangle_draw(material);
    draw.vertex_count = SIZE_MAX;
    Test_Check(R_DrawCloneBytes(&draw) == 0, "a vertex count whose bytes overflow");
    draw = triangle_draw(material);
    draw.index_count = SIZE_MAX;
    Test_Check(R_DrawCloneBytes(&draw) == 0, "an index count whose bytes overflow");
}

static void draw_clone_is_deep(void) {
    R_RegistryClear();
    R_Vertex vertices[3];
    memcpy(vertices, triangle, sizeof vertices);
    R_Draw draw = triangle_draw(plain_material());
    draw.vertices = vertices;
    R_Draw *copy = R_DrawClone(&draw);
    Test_Check(copy && copy->vertices != vertices && copy->indices != corners,
               "the clone owns its arrays");
    vertices[0].position[0] = NAN;
    Test_Check(R_ValidateDraw(copy), "a clone keeps the values it was made from");
    R_DrawFree(copy);
    R_DrawFree(NULL);
    Test_Check(!R_DrawCloneInto(NULL, &draw), "no memory to clone into");
    R_Draw *marker = R_DrawDepthClear();
    Test_Check(marker && marker->depth_clear, "a depth clear marker");
    R_DrawFree(marker);
}

static void quads_refuse_hostile_input(void) {
    R_RegistryClear();
    const R_MaterialHandle material = plain_material();
    const R_DrawQuad quad = {.width = 1.0f, .height = 1.0f, .color = {1.0f, 1.0f, 1.0f, 1.0f}};
    Test_Check(R_DrawQuadsBytes(0) == 0 && R_DrawQuadsBytes(SIZE_MAX) == 0,
               "no size for a count that cannot be built");
    Test_Check(!R_DrawFromQuads(NULL, 1, material, 1.0f, 1.0f, NULL), "NULL quads");
    Test_Check(!R_DrawFromQuads(&quad, 0, material, 1.0f, 1.0f, NULL), "zero quads");
    Test_Check(!R_DrawFromQuads(&quad, 1, R_MATERIAL_NONE, 1.0f, 1.0f, NULL), "no material");
    const float bad[] = {0.0f, -1.0f, NAN, INFINITY, FLT_TRUE_MIN};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Test_Check(!R_DrawFromQuads(&quad, 1, material, bad[i], 100.0f, NULL), "bad width");
        Test_Check(!R_DrawFromQuads(&quad, 1, material, 100.0f, bad[i], NULL), "bad height");
    }
    R_DrawQuad poisoned = quad;
    poisoned.x = NAN;
    Test_Check(!R_DrawFromQuads(&poisoned, 1, material, 640.0f, 480.0f, NULL), "a NaN position");
    poisoned = quad;
    poisoned.color[3] = INFINITY;
    Test_Check(!R_DrawFromQuads(&poisoned, 1, material, 640.0f, 480.0f, NULL),
               "an infinite colour");
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const float w = (float)sizes[i][0], h = (float)sizes[i][1];
        const R_DrawQuad full = {.width = w, .height = h};
        R_Draw *draw = R_DrawFromQuads(&full, 1, material, w, h, NULL);
        Test_Check(draw && draw->vertex_count == 4 && draw->index_count == 6, "a full quad builds");
        Test_Check(
            draw->vertices[0].position[0] == -1.0f && draw->vertices[0].position[1] == 1.0f &&
                draw->vertices[2].position[0] == 1.0f && draw->vertices[2].position[1] == -1.0f,
            "a full quad spans clip space at every size");
        R_DrawFree(draw);
    }
}

static void build_maps_viewports_on_every_size(void) {
    R_RegistryClear();
    R_Draw draw = triangle_draw(plain_material());
    draw.ref_width = 1280.0f;
    draw.ref_height = 960.0f;
    draw.viewport =
        (R_Viewport){.width = 640.0f, .height = 480.0f, .max_depth = 1.0f, .enabled = true};
    const R_Draw *draws[1] = {&draw};
    R_Build build = {0};
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const uint32_t w = sizes[i][0], h = sizes[i][1];
        R_CommandList list = {0};
        Test_Check(R_BuildPasses(&list, &build, draws, 1, w, h, NULL, R_TEXFILTER_HARDWARE),
                   "builds");
        Test_Check(list.pass_count == 1 && near_to(list.passes[0].viewport.width, w / 2.0) &&
                       near_to(list.passes[0].viewport.height, h / 2.0),
                   "half the design space is half the target");
        Test_Check(R_Validate(&list), "the built list is valid");
        R_Free(&list);
    }
    R_BuildRelease(&build);
}

static void build_frames_a_preview_on_every_size(void) {
    R_RegistryClear();
    R_Draw draw = triangle_draw(plain_material());
    draw.ref_width = 1280.0f;
    draw.ref_height = 960.0f;
    draw.fit_frame = true;
    const R_Draw *draws[1] = {&draw};
    R_Build build = {0};
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const double w = sizes[i][0], h = sizes[i][1];
        const double fw = w / h > 4.0 / 3.0 ? h * 4.0 / 3.0 : w;
        const double fh = w / h > 4.0 / 3.0 ? h : w * 3.0 / 4.0;
        R_CommandList list = {0};
        Test_Check(R_BuildPasses(&list, &build, draws, 1, sizes[i][0], sizes[i][1], NULL,
                                 R_TEXFILTER_POINT),
                   "builds");
        const R_Viewport *v = &list.passes[0].viewport;
        Test_Check(v->enabled && near_to(v->width, fw) && near_to(v->height, fh),
                   "the centred 4:3 frame");
        Test_Check(near_to(v->x, (w - fw) / 2.0) && near_to(v->y, (h - fh) / 2.0),
                   "the frame is centred");
        R_Free(&list);
    }
    R_BuildRelease(&build);
}

static void build_keeps_world_pixels_square(void) {
    R_RegistryClear();
    R_Draw draw = triangle_draw(plain_material());
    draw.ref_width = 1280.0f;
    draw.ref_height = 960.0f;
    draw.projection[10] = -1.0f;
    draw.projection[11] = -1.0f;
    draw.projection[14] = -2.0f;
    draw.projection[15] = 0.0f;
    const R_Draw *draws[1] = {&draw};
    R_Build build = {0};
    for (size_t i = 0; i < SIZE_COUNT; ++i) {
        const double aspect = (double)sizes[i][0] / sizes[i][1];
        R_CommandList list = {0};
        Test_Check(R_BuildPasses(&list, &build, draws, 1, sizes[i][0], sizes[i][1], NULL, 0),
                   "builds");
        const float *m = list.passes[0].projection.matrix;
        Test_Check(near_to(m[0], aspect > 4.0 / 3.0 ? (4.0 / 3.0) / aspect : 1.0),
                   "Hor+ narrows x");
        Test_Check(near_to(m[5], aspect < 4.0 / 3.0 ? aspect / (4.0 / 3.0) : 1.0),
                   "Vert+ narrows y");
        R_Free(&list);
    }
    R_BuildRelease(&build);
}

static void build_refuses_without_touching_the_list(void) {
    R_RegistryClear();
    R_Draw good = triangle_draw(plain_material());
    R_Draw guest = good;
    guest.use_guest_matrices = true;
    R_Draw lit = good;
    const float normals[3][3] = {{0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}};
    lit.lit = true;
    lit.normals = normals;
    const R_Draw *one[1] = {&good};
    R_Build build = {0};
    R_CommandList list = {0};
    const uint32_t refused[][2] = {
        {0, 1}, {1, 0}, {0, 0}, {(uint32_t)-1, 1}, {1, (uint32_t)INT32_MAX + 1u}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!R_BuildPasses(&list, &build, one, 1, refused[i][0], refused[i][1], NULL, 0),
                   "bad target size");
    Test_Check(!R_BuildPasses(NULL, &build, one, 1, 1, 1, NULL, 0), "NULL list");
    Test_Check(!R_BuildPasses(&list, NULL, one, 1, 1, 1, NULL, 0), "NULL build");
    Test_Check(!R_BuildPasses(&list, &build, NULL, 1, 1, 1, NULL, 0), "NULL draws with a count");
    Test_Check(!R_BuildPasses(&list, &build, one, 1, 1, 1, NULL, R_TEXFILTER_POINT + 1),
               "unknown filter");
    const R_Draw *hole[2] = {&good, NULL};
    Test_Check(!R_BuildPasses(&list, &build, hole, 2, 1, 1, NULL, 0), "a NULL draw in the list");
    const R_Draw *guests[2] = {&good, &guest};
    Test_Check(!R_BuildPasses(&list, &build, guests, 2, 1, 1, NULL, 0), "a guest matrix draw");
    const R_Draw *unlit[1] = {&lit};
    Test_Check(!R_BuildPasses(&list, &build, unlit, 1, 1, 1, NULL, 0), "a lit draw with no lights");
    Test_Check(list.pass_count == 0, "a refused call adds nothing");
    Test_Check(R_BuildPasses(&list, &build, NULL, 0, 1, 1, NULL, 0) && list.pass_count == 0,
               "zero draws");
    R_BuildRelease(&build);
    R_BuildRelease(NULL);
    R_BuildSetLights(NULL, NULL);
    const R_Mesh mesh = R_BuildResources(NULL);
    Test_Check(mesh.vertex_count == 0, "no resources without a build");
}

static void build_joins_many_alike_draws(void) {
    enum { COUNT = 3000 };
    R_RegistryClear();
    R_Draw draw = triangle_draw(plain_material());
    const R_Draw *draws[COUNT];
    for (size_t i = 0; i < COUNT; ++i)
        draws[i] = &draw;
    R_Build build = {0};
    R_CommandList list = {0};
    const float clear[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    Test_Check(R_BuildPasses(&list, &build, draws, COUNT, 1337, 777, clear, 0), "builds");
    R_RenderStats stats;
    R_ComputeStats(&list, &stats);
    Test_Check(stats.triangle_count == COUNT && stats.pass_count == list.pass_count &&
                   list.pass_count < 3,
               "alike draws join and keep every triangle");
    Test_Check(R_Validate(&list), "the joined list is valid");
    R_Free(&list);
    R_BuildRelease(&build);
}

static void build_derives_world_normals_from_hostile_triangles(void) {
    R_RegistryClear();
    const R_MaterialHandle material = plain_material();
    R_Vertex vertices[4];
    memcpy(vertices, triangle, sizeof triangle);
    vertices[3] = triangle[0];
    vertices[1].position[0] = FLT_MAX;
    vertices[2].position[1] = FLT_MAX;
    R_Draw draw = triangle_draw(material);
    draw.vertices = vertices;
    draw.vertex_count = 4;
    draw.world_lit = true;
    const MoTechLightRow light = {.inverse_range = 1.0f, .radiance = {1.0f, 1.0f, 1.0f}, .outer_cosine = -2.0f};
    const R_LightSet set = {.lights = &light, .light_count = 1, .world_light_count = 1};
    R_Build build = {0};
    R_BuildSetLights(&build, &set);
    R_CommandList list = {0};
    const R_Draw *draws[1] = {&draw};
    Test_Check(R_BuildPasses(&list, &build, draws, 1, 419, 1999, NULL, 0) && list.passes[0].lit,
               "lit world draw");
    for (size_t i = 0; i < 4; ++i) {
        const float *n = list.passes[0].mesh.normals[i];
        Test_Check(isfinite(n[0]) && isfinite(n[1]) && near_to(n[2], 1.0),
                   "an overflowing or unused vertex gets a unit normal");
    }
    R_Free(&list);
    R_BuildRelease(&build);
}

int main(void) {
    void (*const cases[])(void) = {
        texture_registry_refuses_bad_sizes,
        texture_registry_keeps_odd_shapes_apart,
        texture_registry_grows_past_its_first_tables,
        material_registry_refuses_hostile_state,
        draw_validation_refuses_non_finite,
        draw_validation_refuses_bad_counts_and_pointers,
        draw_clone_is_deep,
        quads_refuse_hostile_input,
        build_maps_viewports_on_every_size,
        build_frames_a_preview_on_every_size,
        build_keeps_world_pixels_square,
        build_refuses_without_touching_the_list,
        build_joins_many_alike_draws,
        build_derives_world_normals_from_hostile_triangles,
    };
    const size_t count = sizeof cases / sizeof cases[0];
    for (size_t i = 0; i < count; ++i)
        cases[i]();
    R_RegistryClear();
    printf("renderer draw edges: %zu cases passed\n", count);
    return 0;
}
