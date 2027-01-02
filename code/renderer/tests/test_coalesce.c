/* SPDX-License-Identifier: GPL-3.0-or-later */
/* R_SubmitPass joins neighbouring passes that draw alike: what joins, what keeps passes apart, the rewind of a list's
 * end, the reuse of the joined arrays and a large frame. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

enum { MANY = 4000, QUADS = 347 };

static const R_Vertex triangle[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}},
                                     {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                     {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
static const uint32_t corners[3] = {0, 1, 2};
static const uint8_t texel[4] = {9, 9, 9, 255};
static const R_Texture table[2] = {{1, 1, texel, 0}, {1, 1, texel, 0}};
static const R_Texture other_table[2] = {{1, 1, texel, 0}, {1, 1, texel, 0}};
static const R_Material flat = {.texture_index = 0};
static const R_Material second = {.texture_index = 1};
static const R_Batch whole = {.index_count = 3};

static R_Pass pass_with(const R_Material *material) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.mesh = (R_Mesh){.vertices = triangle, .vertex_count = 3, .indices = corners, .index_count = 3,
                         .textures = table, .texture_count = 2, .materials = material, .material_count = 1,
                         .batches = &whole, .batch_count = 1};
    return pass;
}

static void test_join_and_order(void) {
    R_CommandList list = {0};
    const R_Pass a = pass_with(&flat), b = pass_with(&second);
    Test_Check(R_SubmitPass(&list, &a) && list.passes[0].mesh.vertices == triangle, "a lone pass keeps its arrays");
    Test_Check(R_SubmitPass(&list, &a) && R_SubmitPass(&list, &b) && R_SubmitPass(&list, &a) && R_Validate(&list),
               "four alike passes are submitted");
    const R_Mesh *mesh = &list.passes[0].mesh;
    Test_Check(list.pass_count == 1 && mesh->vertex_count == 12 && mesh->index_count == 12, "they are one pass");
    Test_Check(mesh->batch_count == 3 && mesh->batches[0].index_count == 6 && mesh->batches[1].first_index == 6 &&
                   mesh->batches[2].first_index == 9,
               "a texture change starts a batch and the order of the triangles is kept");
    Test_Check(mesh->materials[mesh->batches[1].material_index].texture_index == 1 &&
                   mesh->materials[mesh->batches[2].material_index].texture_index == 0,
               "each batch keeps its texture");
    Test_Check(mesh->indices[3] == 3 && mesh->indices[11] == 11, "indices follow their vertices");
    Test_Check(corners[0] == 0 && whole.index_count == 3, "the caller's arrays are not written");
    R_Free(&list);
}

/* Each change keeps the second pass apart from the first. */
static void test_boundaries(void) {
    static const float normals[3][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    static const R_LightSet lights = {0};
    enum { CLEAR, VIEWPORT, SCISSOR, PROJECTION, FOG, OVERLAY, LIT, FILTER, TABLE, NO_MESH, CHANGES };
    for (int change = 0; change < CHANGES; ++change) {
        R_CommandList list = {0};
        const R_Pass first = pass_with(&flat);
        R_Pass next = pass_with(&flat);
        switch (change) {
        case CLEAR: next.clear_flags = R_CLEAR_DEPTH; break;
        case VIEWPORT: next.viewport = (R_Viewport){0, 0, 8, 8, 0.0f, 1.0f, true}; break;
        case SCISSOR: next.scissor = (R_Scissor){0, 0, 8, 8, true}; break;
        case PROJECTION: next.projection.matrix[12] = 1.0f; break;
        case FOG: next.fog = (R_FogState){.enabled = true, .far_plane = 1.0f}; break;
        case OVERLAY: next.overlay = true; break;
        case LIT:
            next.lit = true;
            next.lights = &lights;
            next.mesh.normals = normals;
            break;
        case FILTER: next.texture_filter = R_TEXFILTER_POINT; break;
        case TABLE: next.mesh.textures = other_table; break;
        default: next.has_mesh = false; break;
        }
        Test_Check(R_SubmitPass(&list, &first) && R_SubmitPass(&list, &next) && list.pass_count == 2,
                   "a changed pass state keeps two passes");
        R_Free(&list);
    }
}

/* A pass that tests depth and one that does not join: each batch keeps its own draw state. */
static void test_depth_join(void) {
    static R_DrawState untested;
    untested = R_DrawStateFromMaterial(&flat);
    untested.depth_test = false;
    R_CommandList list = {0};
    const R_Pass first = pass_with(&flat);
    R_Pass next = pass_with(&flat);
    next.draw_states = &untested;
    next.draw_state_count = 1;
    Test_Check(R_SubmitPass(&list, &first) && R_SubmitPass(&list, &next) && list.pass_count == 1 && R_Validate(&list),
               "passes that differ only in depth test join");
    const R_Pass *joined = &list.passes[0];
    Test_Check(joined->mesh.batch_count == 2 && joined->draw_states[0].depth_test && !joined->draw_states[1].depth_test,
               "each batch keeps its depth test");
    R_Free(&list);
}

/* Opaque batches that test and write depth come together by texture. A blended one stays where it was drawn. */
static void test_group(void) {
    static R_DrawState blended;
    blended = R_DrawStateFromMaterial(&flat);
    blended.blend_mode = R_BLEND_ALPHA;
    R_CommandList list = {0};
    const R_Pass a = pass_with(&flat), b = pass_with(&second);
    R_Pass clear = pass_with(&flat);
    clear.draw_states = &blended;
    clear.draw_state_count = 1;
    Test_Check(R_SubmitPass(&list, &a) && R_SubmitPass(&list, &b) && R_SubmitPass(&list, &a) && R_SubmitPass(&list, &b) &&
                   R_SubmitPass(&list, &clear) && R_SubmitPass(&list, &b) && R_SubmitPass(&list, &a) &&
                   R_SubmitPass(&list, &b),
               "eight alike passes are submitted");
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 8, "each change of texture starts a batch");
    Test_Check(R_ListGroupBatches(&list) && R_Validate(&list), "the grouped list is valid");
    const R_Mesh *mesh = &list.passes[0].mesh;
    Test_Check(mesh->batch_count == 5 && mesh->material_count == 5 && list.passes[0].draw_state_count == 5,
               "each run has one batch for a texture");
    static const uint32_t textures[5] = {0, 1, 0, 1, 0}, sizes[5] = {6, 6, 3, 6, 3};
    static const uint32_t order[24] = {0,  1,  2,  6,  7,  8,  3,  4,  5,  9,  10, 11,
                                       12, 13, 14, 15, 16, 17, 21, 22, 23, 18, 19, 20};
    uint32_t next = 0;
    for (size_t i = 0; i < 5; ++i) {
        const R_Batch *batch = &mesh->batches[i];
        Test_Check(batch->first_index == next && batch->index_count == sizes[i] &&
                       mesh->materials[batch->material_index].texture_index == textures[i],
                   "kinds stand in the order they first appear");
        next += batch->index_count;
    }
    Test_Check(list.passes[0].draw_states[2].blend_mode == R_BLEND_ALPHA, "the blended batch stays between the runs");
    Test_Check(memcmp(mesh->indices, order, sizeof order) == 0, "the triangles of a kind keep their order");
    R_Free(&list);
    Test_Check(R_ListGroupBatches(&list) && R_SubmitPass(&list, &a) && R_ListGroupBatches(&list) &&
                   list.passes[0].mesh.vertices == triangle,
               "an empty list and a lone pass are left alone");
    R_Free(&list);
}

static void test_lit_join(void) {
    static const float up[3][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    static const float side[3][3] = {{1, 0, 0}, {1, 0, 0}, {1, 0, 0}};
    static const R_LightSet lights = {0};
    R_CommandList list = {0};
    R_Pass a = pass_with(&flat);
    a.lit = true;
    a.lights = &lights;
    a.mesh.normals = up;
    R_Pass b = a;
    b.mesh.normals = side;
    Test_Check(R_SubmitPass(&list, &a) && R_SubmitPass(&list, &b) && list.pass_count == 1 && R_Validate(&list),
               "lit passes of one light set join");
    Test_Check(list.passes[0].mesh.normals[0][2] == 1.0f && list.passes[0].mesh.normals[3][0] == 1.0f,
               "each vertex keeps its normal");
    b.weapon_pass = true;
    Test_Check(R_SubmitPass(&list, &b) && list.pass_count == 2, "the weapon pass stays apart");
    b.held = true;
    Test_Check(R_SubmitPass(&list, &b) && list.pass_count == 3, "a pass held to the camera stays apart");
    R_Free(&list);
}

static void test_rewind(void) {
    R_CommandList list = {0};
    const R_Pass a = pass_with(&flat);
    R_Pass apart = pass_with(&flat);
    apart.projection.matrix[12] = 1.0f;
    Test_Check(R_SubmitPass(&list, &a), "a pass");
    R_ListMark mark = R_ListMarkGet(&list);
    Test_Check(R_SubmitPass(&list, &a) && R_SubmitPass(&list, &apart), "a join and a new pass");
    R_ListRewind(&list, &mark);
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.vertices == triangle && list.passes[0].mesh.index_count == 3,
               "a rewind puts a lone pass back on its own arrays");
    Test_Check(R_SubmitPass(&list, &a), "a join");
    mark = R_ListMarkGet(&list);
    Test_Check(R_SubmitPass(&list, &a) && R_SubmitPass(&list, &apart), "more on a joined pass");
    R_ListRewind(&list, &mark);
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.index_count == 6 && list.passes[0].mesh.batch_count == 1 &&
                   list.passes[0].mesh.batches[0].index_count == 6 && R_Validate(&list),
               "a rewind shortens a joined pass to what it held");
    R_Free(&list);
}

static void test_large_frames(void) {
    R_CommandList list = {0};
    const R_Pass a = pass_with(&flat), b = pass_with(&second);
    const float clear[4] = {0, 0, 0, 1};
    const R_Pass *passes = NULL;
    R_Mesh kept = {0};
    const R_DrawState *states = NULL;
    for (int frame = 0; frame < 3; ++frame) {
        R_BeginKeep(&list, clear);
        bool all = true;
        for (int i = 0; i < MANY; ++i)
            all = all && R_SubmitPass(&list, (i / 1000) % 2 ? &b : &a);
        Test_Check(all && list.pass_count == 1 && list.passes[0].mesh.batch_count == 4 &&
                       list.passes[0].mesh.index_count == (size_t)MANY * 3,
                   "thousands of draws are one pass with a batch for each run of one texture");
        Test_Check(R_Validate(&list), "the joined list is valid");
        const R_Mesh *mesh = &list.passes[0].mesh;
        if (frame > 0)
            Test_Check(list.passes == passes && mesh->vertices == kept.vertices && mesh->indices == kept.indices &&
                           mesh->batches == kept.batches && mesh->materials == kept.materials &&
                           list.passes[0].draw_states == states,
                       "a steady frame reuses the pass array and every joined array");
        passes = list.passes;
        kept = *mesh;
        states = list.passes[0].draw_states;
    }
    R_Free(&list);
}

/* Null arguments do nothing, and a normal that is not finite gets the ambient term alone. */
static void test_bad_inputs(void) {
    R_CommandList list = {0};
    const R_ListMark mark = R_ListMarkGet(NULL);
    R_ListRewind(NULL, &mark);
    R_ListRewind(&list, NULL);
    Test_Check(mark.pass_count == 0 && !R_FogResolve(NULL).enabled, "no list marks nothing and no fog is no fog");
    const R_LightState light = {.enabled = true,
                                .ambient = {0.25f, 0.25f, 0.25f},
                                .diffuse_color = {0.5f, 0.5f, 0.5f},
                                .diffuse_direction = {0, 0, 1}};
    const float normals[4][3] = {{0, 0, INFINITY}, {-INFINITY, 0, 0}, {NAN, 0, 1}, {0, 0, 1e30f}};
    for (size_t i = 0; i < 4; ++i) {
        float color[4] = {1, 1, 1, 1};
        R_LightShadeVertex(&light, normals[i], color);
        Test_Check(color[0] == 0.25f && color[1] == 0.25f && color[2] == 0.25f && color[3] == 1.0f,
                   "a normal that is not finite is lit by the ambient term");
    }
    float color[4] = {1, 1, 1, 1};
    R_LightShadeVertex(NULL, normals[0], color);
    R_LightShadeVertex(&light, NULL, color);
    R_LightShadeVertex(&light, normals[0], NULL);
    Test_Check(color[0] == 1.0f, "a missing argument leaves the colour");
}

/* The 2D path: one native draw a glyph comes out as one pass and one batch. */
static void test_built_draws(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_RegisterTexture(1, 1, texel));
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_DrawQuad quad = {.width = 8, .height = 8, .src_width = 1, .src_height = 1, .color = {1, 1, 1, 1}};
    R_Draw *draw = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, NULL);
    const R_Draw *draws[QUADS];
    for (int i = 0; i < QUADS; ++i)
        draws[i] = draw;
    R_CommandList list = {0};
    R_Build build = {0};
    const float clear[4] = {0, 0, 0, 1};
    Test_Check(draw && R_BuildPasses(&list, &build, draws, QUADS, 640, 480, clear, R_TEXFILTER_HARDWARE),
               "the draws build");
    Test_Check(list.pass_count == 1 && list.passes[0].clear_flags == R_CLEAR_ALL && list.passes[0].mesh.batch_count == 1 &&
                   list.passes[0].mesh.index_count == (size_t)QUADS * 6 && R_Validate(&list),
               "347 alike draws are one pass and one batch");
    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(draw);
    R_RegistryClear();
}

enum { FILL_WIDTH = 64, FILL_HEIGHT = 32 };

/* A rectangle over the whole clip space in one colour, as a HUD fill of the whole view draws it. */
typedef struct Fill {
    R_Vertex vertices[4];
    R_DrawState state;
    R_Pass pass;
} Fill;

static void fill_make(Fill *fill) {
    static const uint32_t rectangle[6] = {0, 1, 2, 0, 2, 3};
    static const float corner[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    static const R_Batch all = {.index_count = 6};
    *fill = (Fill){.state = {.combiner_mode = R_COMBINER_UNTEXTURED, .blend_mode = R_BLEND_ALPHA}, .pass = pass_with(&flat)};
    for (size_t i = 0; i < 4; ++i)
        fill->vertices[i] = (R_Vertex){.position = {corner[i][0], corner[i][1], 0}, .color = {0.25f, 0.5f, 0.75f, 1}};
    R_Mesh *mesh = &fill->pass.mesh;
    mesh->vertices = fill->vertices;
    mesh->vertex_count = 4;
    mesh->indices = rectangle;
    mesh->index_count = 6;
    mesh->batches = &all;
    fill->pass.draw_states = &fill->state;
    fill->pass.draw_state_count = 1;
}

/* A surface of the level, which has a view of its own and so joins no fill. */
static R_Pass level_pass(void) {
    R_Pass pass = pass_with(&flat);
    pass.projection.matrix[12] = 0.5f;
    return pass;
}

/* Submits a clear, the fill and a surface, folds the list and tells whether the fill is gone. */
static bool folds(const Fill *fill) {
    R_CommandList list = {0};
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = R_CLEAR_ALL;
    const R_Pass after = level_pass();
    Test_Check(R_SubmitPass(&list, &clear) && R_SubmitPass(&list, &fill->pass) && R_SubmitPass(&list, &after), "a frame is built");
    Test_Check(list.pass_count == 3, "the fill is a pass of its own");
    R_ListFoldFills(&list, FILL_WIDTH, FILL_HEIGHT);
    Test_Check(R_Validate(&list) && list.pass_count == 3 && list.passes[2].has_mesh, "the list stays whole");
    const R_Pass *folded = &list.passes[1];
    const bool gone = !folded->has_mesh;
    if (gone)
        Test_Check((folded->clear_flags & (uint32_t)R_CLEAR_COLOR) != 0 && folded->clear_color[0] == 0.25f &&
                       folded->clear_color[1] == 0.5f && folded->clear_color[2] == 0.75f && folded->clear_color[3] == 1.0f,
                   "its colour is the clear colour");
    R_Free(&list);
    return gone;
}

/* A fill of the whole target at the start of a frame is a clear. One that leaves a pixel out, or that shows more than its colour,
 * is drawn. */
static void test_fold_fills(void) {
    Fill fill;
    fill_make(&fill);
    Test_Check(folds(&fill), "a fill of the whole target folds");
    fill.pass.viewport = (R_Viewport){0, 0, FILL_WIDTH, FILL_HEIGHT, 0.0f, 1.0f, true};
    fill.pass.scissor = (R_Scissor){0, 0, FILL_WIDTH, FILL_HEIGHT, true};
    Test_Check(folds(&fill), "and one whose viewport and scissor are the target");
    enum { CLEARISH, SHORT, SHADED, TEXTURED, ADDED, CUT, VIEW, FOGGED, TINTED, DEPTH, HALF, FOLD_CHANGES };
    static const uint32_t twice[6] = {0, 1, 2, 0, 1, 2};
    for (int change = 0; change < FOLD_CHANGES; ++change) {
        fill_make(&fill);
        switch (change) {
        case CLEARISH:
            for (size_t i = 0; i < 4; ++i)
                fill.vertices[i].color[3] = 0.996f;
            break;
        case SHORT: fill.vertices[1].position[0] = fill.vertices[2].position[0] = 0.95f; break;
        case SHADED: fill.vertices[2].color[0] = 0.5f; break;
        case TEXTURED: fill.state.combiner_mode = R_COMBINER_MODULATE; break;
        case ADDED: fill.state.blend_mode = R_BLEND_ADDITIVE; break;
        case CUT: fill.pass.scissor = (R_Scissor){0, 1, FILL_WIDTH, FILL_HEIGHT - 1, true}; break;
        case VIEW: fill.pass.viewport = (R_Viewport){0, 0, FILL_WIDTH / 2, FILL_HEIGHT, 0.0f, 1.0f, true}; break;
        case FOGGED: fill.pass.fog = (R_FogState){.enabled = true, .far_plane = 1.0f}; break;
        case TINTED: fill.state.tint_amount = 0.5f; break;
        case DEPTH: fill.state.depth_test = fill.state.depth_write = true; break;
        default: fill.pass.mesh.indices = twice; break;
        }
        Test_Check(!folds(&fill), "a fill that is more or less than a clear is drawn");
    }
    /* Behind a surface a fill is a picture of its own. */
    R_CommandList list = {0};
    const R_Pass before = level_pass();
    fill_make(&fill);
    Test_Check(R_SubmitPass(&list, &before) && R_SubmitPass(&list, &fill.pass), "a fill over a surface");
    R_ListFoldFills(&list, FILL_WIDTH, FILL_HEIGHT);
    Test_Check(list.passes[0].has_mesh && list.passes[1].has_mesh, "both are drawn");
    R_Free(&list);
    R_ListFoldFills(NULL, FILL_WIDTH, FILL_HEIGHT);
}

int main(void) {
    test_fold_fills();
    test_join_and_order();
    test_boundaries();
    test_depth_join();
    test_group();
    test_lit_join();
    test_rewind();
    test_large_frames();
    test_built_draws();
    test_bad_inputs();
    return 0;
}
