/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Draw list batching through R_BuildPasses and R_SubmitPass: what splits a batch, what splits a
 * pass, large draw counts, the rewind of a refused build, the reuse of the joined arrays and NULL
 * arguments. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

enum { BATCHES = 1024, LARGEST = 8192 };

static const R_Vertex triangle[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                     {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                     {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
static const uint32_t corners[3] = {0, 1, 2};
static const float black[4] = {0, 0, 0, 1};
static R_Draw draws[LARGEST];
static const R_Draw *order[LARGEST];

static R_Draw draw_with(R_MaterialHandle material) {
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = triangle;
    draw.vertex_count = 3;
    draw.indices = corners;
    draw.index_count = 3;
    draw.material = material;
    return draw;
}

static R_MaterialHandle textured_material(uint8_t shade) {
    const uint8_t texel[4] = {shade, shade, shade, 255};
    const R_MaterialSpec def = R_MaterialDefault(R_RegisterTexture(1, 1, texel));
    return R_RegisterMaterial(&def);
}

/* Fills count draws that take the given materials in turn. */
static void alternate(size_t count, const R_MaterialHandle *materials, size_t material_count) {
    for (size_t i = 0; i < count; ++i) {
        draws[i] = draw_with(materials[i % material_count]);
        order[i] = &draws[i];
    }
}

static bool build(R_CommandList *list, R_Build *frame, size_t count) {
    return R_BuildPasses(list, frame, order, count, 640, 480, black, R_TEXFILTER_HARDWARE);
}

/* The triangles of a joined pass stay in submission order and the batches cover them with no gap.
 */
static bool covers_in_order(const R_Pass *pass) {
    size_t cursor = 0;
    for (size_t i = 0; i < pass->mesh.batch_count; ++i) {
        if (pass->mesh.batches[i].first_index != cursor)
            return false;
        cursor += pass->mesh.batches[i].index_count;
    }
    for (size_t i = 0; i < pass->mesh.index_count; ++i)
        if (pass->mesh.indices[i] != i)
            return false;
    return cursor == pass->mesh.index_count;
}

static void test_counts(void) {
    R_RegistryClear();
    const R_MaterialHandle two[2] = {textured_material(1), textured_material(2)};
    R_Build frame = {0};
    R_CommandList list = {0};
    R_RenderStats stats;

    Test_Check(R_BuildPasses(&list, &frame, NULL, 0, 640, 480, black, R_TEXFILTER_HARDWARE) &&
                   list.pass_count == 0,
               "no draws make no pass");

    alternate(1, two, 2);
    Test_Check(
        build(&list, &frame, 1) && list.pass_count == 1 && list.passes[0].mesh.batch_count == 1 &&
            list.passes[0].mesh.vertices == triangle && list.passes[0].clear_flags == R_CLEAR_ALL,
        "one draw is one clearing pass on the caller's arrays");

    static const size_t counts[] = {BATCHES, LARGEST};
    for (size_t n = 0; n < 2; ++n) {
        const size_t count = counts[n];
        R_BeginKeep(&list, black);
        alternate(count, two, 2);
        Test_Check(build(&list, &frame, count) && list.pass_count == 1,
                   "alternating materials stay in one pass");
        const R_Pass *pass = &list.passes[0];
        Test_Check(pass->mesh.batch_count == count && pass->mesh.index_count == count * 3 &&
                       covers_in_order(pass),
                   "every material change starts a batch");
        Test_Check(
            pass->mesh.materials[pass->mesh.batches[count - 1].material_index].texture_index == 1,
            "the last batch keeps its texture");
        R_ComputeStats(&list, &stats);
        Test_Check(stats.pass_count == 1 && stats.batch_count == count &&
                       stats.triangle_count == count && stats.texture_bytes == 8,
                   "the counts of the frame");
        Test_Check(R_Validate(&list), "the large frame is valid");

        R_BeginKeep(&list, black);
        alternate(count, two, 1);
        Test_Check(build(&list, &frame, count) && list.pass_count == 1 &&
                       list.passes[0].mesh.batch_count == 1 &&
                       list.passes[0].mesh.batches[0].index_count == count * 3,
                   "one material makes one batch at any count");
    }

    R_BeginKeep(&list, black);
    alternate(BATCHES, two, 2);
    Test_Check(build(&list, &frame, BATCHES), "a frame after the largest one");
    const R_Vertex *vertices = list.passes[0].mesh.vertices;
    const uint32_t *indices = list.passes[0].mesh.indices;
    R_BeginKeep(&list, black);
    Test_Check(build(&list, &frame, BATCHES) && list.passes[0].mesh.vertices == vertices &&
                   list.passes[0].mesh.indices == indices,
               "a steady frame reuses the joined arrays");
    R_Free(&list);
    R_BuildRelease(&frame);
}

/* One change to a draw state, and whether it ends the pass (depth test) or only the batch. */
typedef void (*Change)(R_DrawState *);
static void change_depth_test(R_DrawState *s) {
    s->depth_test = false;
}
static void change_depth_write(R_DrawState *s) {
    s->depth_write = false;
}
static void change_cull_front(R_DrawState *s) {
    s->cull_mode = R_CULL_FRONT;
}
static void change_cull_back(R_DrawState *s) {
    s->cull_mode = R_CULL_BACK;
}
static void change_blend_alpha(R_DrawState *s) {
    s->blend_mode = R_BLEND_ALPHA;
}
static void change_blend_add(R_DrawState *s) {
    s->blend_mode = R_BLEND_ADDITIVE;
}
static void change_blend_screen(R_DrawState *s) {
    s->blend_mode = R_BLEND_SCREEN;
}
static void change_compare(R_DrawState *s) {
    s->alpha_compare = R_ALPHA_COMPARE_DITHER;
}
static void change_cutoff(R_DrawState *s) {
    s->alpha_cutoff = 0.5f;
}
static void change_combiner(R_DrawState *s) {
    s->combiner_mode = R_COMBINER_TEXTURE_ONLY;
}
static void change_shadow(R_DrawState *s) {
    s->glyph_shadow_strength = 1.0f;
}
static void change_wrap_u(R_DrawState *s) {
    s->sampler.wrap_u = R_WRAP_CLAMP;
}
static void change_wrap_v(R_DrawState *s) {
    s->sampler.wrap_v = R_WRAP_MIRROR;
}
static void change_filter(R_DrawState *s) {
    s->sampler.filter = R_FILTER_LINEAR;
}
static void change_shift_s(R_DrawState *s) {
    s->tile_shift_s = 15;
}
static void change_shift_t(R_DrawState *s) {
    s->tile_shift_t = 1;
}
static void change_two_cycle(R_DrawState *s) {
    s->two_cycle = true;
}
static void change_prim(R_DrawState *s) {
    s->prim_color[3] = 0.25f;
}
static void change_env(R_DrawState *s) {
    s->env_color[0] = 0.25f;
}
static void change_combine(R_DrawState *s) {
    s->combine[R_COMBINE_SLOTS - 1] = R_CI_ENV;
}
static void change_tint_color(R_DrawState *s) {
    s->tint_color[2] = 1.0f;
}
static void change_tint_amount(R_DrawState *s) {
    s->tint_amount = 1.0f;
}

static void test_states(void) {
    static const Change changes[] = {
        change_depth_test,  change_depth_write, change_cull_front,   change_cull_back,
        change_blend_alpha, change_blend_add,   change_blend_screen, change_compare,
        change_cutoff,      change_combiner,    change_shadow,       change_wrap_u,
        change_wrap_v,      change_filter,      change_shift_s,      change_shift_t,
        change_two_cycle,   change_prim,        change_env,          change_combine,
        change_tint_color,  change_tint_amount};
    R_RegistryClear();
    const R_MaterialHandle base = textured_material(3);
    R_MaterialSpec base_def;
    Test_Check(R_MaterialFromHandle(base, &base_def), "the base material reads back");
    R_Build frame = {0};
    for (size_t i = 0; i < sizeof changes / sizeof changes[0]; ++i) {
        R_MaterialSpec def = base_def;
        changes[i](&def.state);
        const size_t before = R_RegistryMaterialCount();
        const R_MaterialHandle other = R_RegisterMaterial(&def);
        Test_Check(other != R_MATERIAL_NONE && other != base &&
                       R_RegistryMaterialCount() == before + 1,
                   "a changed state is a new material");
        Test_Check(R_RegisterMaterial(&def) == other && R_RegistryMaterialCount() == before + 1,
                   "the changed material registers once");
        Test_Check(!R_DrawStateEqual(&base_def.state, &def.state),
                   "the changed state compares unequal");

        const R_MaterialHandle pair[2] = {base, other};
        R_CommandList list = {0};
        alternate(4, pair, 2);
        Test_Check(build(&list, &frame, 4) && R_Validate(&list), "the four draws build");
        if (changes[i] == change_depth_test) {
            Test_Check(list.pass_count == 4, "a depth test change ends the pass");
        } else {
            Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 4 &&
                           covers_in_order(&list.passes[0]),
                       "a state change ends the batch and not the pass");
            Test_Check(R_DrawStateEqual(&list.passes[0].draw_states[1], &def.state) &&
                           R_DrawStateEqual(&list.passes[0].draw_states[2], &base_def.state),
                       "each batch keeps its state");
        }
        R_Free(&list);
    }
    R_BuildRelease(&frame);
}

static void test_override_colors(void) {
    R_RegistryClear();
    const R_MaterialHandle one = textured_material(4);
    R_Build frame = {0};
    R_CommandList list = {0};
    alternate(4, &one, 1);
    for (size_t i = 0; i < 4; ++i) {
        draws[i].override_colors = true;
        draws[i].tint_amount = i < 2 ? 0.25f : 0.75f;
    }
    Test_Check(build(&list, &frame, 4) && list.pass_count == 1 &&
                   list.passes[0].mesh.batch_count == 2 &&
                   list.passes[0].mesh.batches[1].index_count == 6,
               "equal override colours share a batch");
    Test_Check(R_RegistryMaterialCount() == 1, "override colours register no material");
    R_Free(&list);
    R_BuildRelease(&frame);
}

static void test_scissors(void) {
    R_RegistryClear();
    const R_MaterialHandle one = textured_material(5);
    R_Build frame = {0};
    R_CommandList list = {0};
    alternate(6, &one, 1);
    const R_Scissor left = {0, 0, 320, 480, true}, right = {320, 0, 320, 480, true},
                    outside = {-16, 0, 8, 8, true};
    draws[0].scissor = left;
    draws[1].scissor = left;
    draws[2].scissor = outside;
    draws[3].scissor = left;
    draws[4].scissor = right;
    draws[5].scissor = right;
    Test_Check(build(&list, &frame, 6) && list.pass_count == 2, "a new scissor ends the pass");
    Test_Check(list.passes[0].mesh.index_count == 9 && list.passes[1].mesh.index_count == 6,
               "a draw scissored off the surface is dropped and breaks no join");
    Test_Check(list.passes[0].scissor.width == 320 && list.passes[1].scissor.x == 320 &&
                   R_Validate(&list),
               "each pass keeps its scissor");
    R_Free(&list);
    R_BuildRelease(&frame);
}

/* A refused build leaves a list that already holds joined passes as it was. */
static void test_refused_build(void) {
    R_RegistryClear();
    const R_MaterialHandle two[2] = {textured_material(6), textured_material(7)};
    R_Build frame = {0};
    R_CommandList list = {0};
    alternate(3, two, 2);
    Test_Check(build(&list, &frame, 3) && list.pass_count == 1, "the first build");
    const R_ListMark mark = R_ListMarkGet(&list);
    const R_Pass extra = list.passes[0];
    R_Pass alike = extra;
    alike.clear_flags = R_CLEAR_NONE;
    alike.draw_state_count = 1;
    alike.mesh.vertices = triangle;
    alike.mesh.vertex_count = 3;
    alike.mesh.indices = corners;
    alike.mesh.index_count = 3;
    static const R_Batch whole = {.index_count = 3};
    static const R_Material first_texture = {.texture_index = 0};
    alike.mesh.batches = &whole;
    alike.mesh.batch_count = 1;
    alike.mesh.materials = &first_texture;
    alike.mesh.material_count = 1;
    Test_Check(R_SubmitPass(&list, &alike) && list.pass_count == 1 &&
                   list.passes[0].mesh.index_count == 12 && list.passes[0].mesh.batch_count == 3 &&
                   list.passes[0].mesh.batches[2].index_count == 6,
               "an alike pass lengthens the last batch");
    R_ListRewind(&list, &mark);
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.index_count == 9 &&
                   list.passes[0].mesh.batches[2].index_count == 3 && R_Validate(&list),
               "the rewind takes it back");

    static const float huge[] = {1e30f, -1e30f};
    for (size_t n = 0; n < 2; ++n) {
        R_Draw overflow = draw_with(two[0]);
        overflow.model[0] = huge[n];
        overflow.projection[0] = huge[n];
        Test_Check(R_ValidateDraw(&overflow), "each matrix alone is finite");
        R_Draw good = draw_with(two[0]);
        good.scissor = (R_Scissor){0, 0, 8, 8, true};
        const R_Draw *both[2] = {&good, &overflow};
        R_Build second = {0};
        Test_Check(!R_BuildPasses(&list, &second, both, 2, 640, 480, black, R_TEXFILTER_HARDWARE),
                   "matrices whose product overflows are refused");
        Test_Check(list.pass_count == 1 && list.passes[0].mesh.index_count == 9 &&
                       R_Validate(&list),
                   "the refused build leaves the list");
        R_BuildRelease(&second);
    }
    R_Free(&list);
    R_BuildRelease(&frame);
}

static void test_null_arguments(void) {
    R_CommandList list = {0};
    R_Build frame = {0};
    R_Pass pass;
    R_PassInit(&pass);
    R_PassInit(NULL);
    R_Begin(NULL, black);
    R_BeginKeep(NULL, black);
    R_Free(NULL);
    R_Begin(&list, NULL);
    Test_Check(list.clear[3] == 0.0f && !R_SubmitPass(NULL, &pass) && !R_SubmitPass(&list, NULL),
               "no list, no pass");
    Test_Check(!R_Validate(NULL) && !R_ValidatePass(NULL) && !R_ValidateMesh(NULL) &&
                   !R_ValidateDrawState(NULL) && !R_ValidateViewport(NULL) &&
                   !R_ValidateScissor(NULL) && !R_ValidateFog(NULL) && !R_ValidateLight(NULL) &&
                   !R_ValidateDraw(NULL),
               "nothing is not valid");
    R_RenderStats stats = {.pass_count = 7};
    R_ComputeStats(NULL, &stats);
    R_ComputeStats(&list, NULL);
    Test_Check(stats.pass_count == 0, "no list counts nothing");
    Test_Check(!R_BuildPasses(NULL, &frame, order, 0, 1, 1, NULL, 0) &&
                   !R_BuildPasses(&list, NULL, order, 0, 1, 1, NULL, 0) &&
                   !R_BuildPasses(&list, &frame, NULL, 1, 1, 1, NULL, 0),
               "a build needs its arguments");
    Test_Check(!R_BuildPasses(&list, &frame, order, 0, 0, 1, NULL, 0) &&
                   !R_BuildPasses(&list, &frame, order, 0, 1, UINT32_MAX, NULL, 0) &&
                   !R_BuildPasses(&list, &frame, order, 0, 1, 1, NULL, R_TEXFILTER_POINT + 1),
               "a bad target or filter is refused");
    const R_Draw *none[1] = {NULL};
    Test_Check(!R_BuildPasses(&list, &frame, none, 1, 1, 1, NULL, 0) && list.pass_count == 0,
               "a NULL draw is refused");
    Test_Check(R_BuildResources(NULL).vertex_count == 0, "no build has no resources");
    R_BuildSetLights(NULL, NULL);
    R_BuildRelease(NULL);
    R_DrawInit(NULL);
    Test_Check(!R_DrawClone(NULL) && !R_DrawCloneInto(NULL, NULL) && R_DrawCloneBytes(NULL) == 0,
               "no draw to clone");
    Test_Check(!R_DrawFromQuads(NULL, 1, 0, 1, 1, NULL), "no quads to draw");
    R_Free(&list);
}

static void test_quads(void) {
    R_RegistryClear();
    const R_MaterialHandle one = textured_material(8);
    static R_DrawQuad quads[BATCHES];
    for (size_t i = 0; i < BATCHES; ++i)
        quads[i] = (R_DrawQuad){.x = (float)i,
                                .width = 1,
                                .height = 1,
                                .src_width = 1,
                                .src_height = 1,
                                .color = {1, 1, 1, 1}};
    R_Draw *draw = R_DrawFromQuads(quads, BATCHES, one, BATCHES, 1, NULL);
    const size_t vertices = (size_t)BATCHES * 4, indices = (size_t)BATCHES * 6;
    Test_Check(draw && draw->vertex_count == vertices && draw->index_count == indices &&
                   draw->indices[indices - 1] == vertices - 1,
               "a large quad draw");
    Test_Check(fabsf(draw->vertices[vertices - 3].position[0] - 1.0f) < 1e-6f,
               "the last quad ends at the edge");
    R_DrawFree(draw);
    Test_Check(!R_DrawFromQuads(quads, 0, one, 1, 1, NULL) && R_DrawQuadsBytes(0) == 0 &&
                   R_DrawQuadsBytes((size_t)UINT32_MAX / 6 + 1) == 0 &&
                   R_DrawQuadsBytes(SIZE_MAX) == 0,
               "an empty or impossible quad count is refused");
}

int main(void) {
    test_counts();
    test_states();
    test_override_colors();
    test_scissors();
    test_refused_build();
    test_null_arguments();
    test_quads();
    R_RegistryClear();
    return 0;
}
