/* SPDX-License-Identifier: GPL-3.0-or-later */
/* World pass building over r_draw.c, r_main.c and r_present.c: submission, joins, state keys,
 * scissors, matrices, the pass targets and the frame reset, the same bits over poisoned fresh runs
 * at odd sizes and tick rates. */
#include "determinism.h"
#include "renderer/r_draw.h"
#include "renderer/r_present.h"

enum { WORLD_DRAWS = 8, MENU_DRAWS = 3, QUADS = 2, DRAWS = 2 * WORLD_DRAWS + MENU_DRAWS + 2 };
/* The cartridge's design space, in quarter pixels. */
enum { REF_W = 1280, REF_H = 960 };

typedef struct {
    Det_Case at;
    uint32_t players;
    int fog_level;
} World;

static const R_Vertex quad_vertices[4] = {{{-1, -1, 0}, {1, 0.5f, 0.25f, 1}, {0, 0}},
                                          {{1, -1, 0}, {0.25f, 1, 0.5f, 1}, {1, 0}},
                                          {{1, 1, 0}, {0.5f, 0.25f, 1, 1}, {1, 1}},
                                          {{-1, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
static const uint32_t quad_indices[6] = {0, 1, 2, 0, 2, 3};

/* The panel of one player in a split of one to four, in design units. Three players leave the
 * fourth quarter empty. */
static R_Viewport panel(uint32_t players, uint32_t player) {
    const float w = players > 2 ? REF_W / 2.0f : REF_W;
    const float h = players > 1 ? REF_H / 2.0f : REF_H;
    const float x = players > 2 ? (float)(player % 2) * w : 0.0f;
    const float y = (float)(players > 2 ? player / 2 : player) * h;
    return (R_Viewport){x, y, w, h, 0.0f, 1.0f, true};
}

static void perspective(float m[16], float tick_shift) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = 1.5f;
    m[5] = 2.0f;
    m[10] = -1.0f;
    m[11] = -1.0f;
    m[14] = -0.5f;
    m[12] = tick_shift;
}

static void world_reset(void) {
    R_RegistryClear();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "fog off");
}

static R_MaterialHandle material(uint8_t seed, R_BlendMode blend) {
    uint8_t texels[4 * 2 * 4];
    for (size_t i = 0; i < sizeof texels; ++i)
        texels[i] = (uint8_t)(seed + i * 11u);
    const R_TextureHandle texture = R_RegisterTexture(4, 2, texels);
    Test_Check(texture != R_TEXTURE_NONE, "a texture registers");
    R_MaterialSpec spec = R_MaterialDefault(texture);
    spec.state.blend_mode = blend;
    spec.state.depth_write = blend == R_BLEND_NONE;
    const R_MaterialHandle handle = R_RegisterMaterial(&spec);
    Test_Check(handle != R_MATERIAL_NONE, "a material registers");
    return handle;
}

static void digest_frame(Det *d, const R_CommandList *list, R_Build *build, const World *w) {
    Test_Check(R_Validate(list), "the built list validates");
    det_list(d, list);
    for (size_t i = 0; i < list->pass_count; ++i) {
        R_PassTarget target;
        memset(&target, det_poison, sizeof target);
        R_ResolvePassTarget(&list->passes[i], i, w->at.width, w->at.height, &target);
        Test_Check(target.scissor_x >= 0 && target.scissor_y >= 0 &&
                       (uint64_t)target.scissor_x + target.scissor_w <= w->at.width &&
                       (uint64_t)target.scissor_y + target.scissor_h <= w->at.height,
                   "a pass scissor stays inside the target");
        Test_Check(i != 0 || (target.clear_color && target.clear_depth), "the first pass clears");
        det_u64(d, target.clear_color);
        det_u64(d, target.clear_depth);
        det_floats(d, target.color, 4);
        const float view[6] = {target.viewport_x, target.viewport_y, target.viewport_w,
                               target.viewport_h, target.min_depth,  target.max_depth};
        det_floats(d, view, 6);
        det_scissor(d, &(R_Scissor){target.scissor_x, target.scissor_y, target.scissor_w,
                                    target.scissor_h, true});
    }
    R_RenderStats stats;
    memset(&stats, det_poison, sizeof stats);
    R_ComputeStats(list, &stats);
    det_u64(d, stats.pass_count);
    det_u64(d, stats.batch_count);
    det_u64(d, stats.triangle_count);
    det_u64(d, stats.texture_bytes);
    const R_Mesh resources = R_BuildResources(build);
    det_u64(d, resources.texture_count);
    det_bytes(d, resources.vertices, resources.vertex_count * sizeof *resources.vertices);
}

static uint64_t world_scenario(const void *input) {
    const World *w = input;
    Test_Check(R_FogSetLevel(w->fog_level), "the fog level is set");
    const R_MaterialHandle opaque = material(3, R_BLEND_NONE);
    const R_MaterialHandle other = material(90, R_BLEND_NONE);
    const R_MaterialHandle glass = material(41, R_BLEND_ALPHA);
    /* One instant of the match, seen at the tick the rate has reached. */
    const uint32_t tick = (uint32_t)(1.2345 * w->at.hz);
    const float shift = (float)tick * 0.001f;

    R_Draw draws[DRAWS];
    memset(draws, det_poison, sizeof draws);
    const R_Draw *order[DRAWS];
    size_t count = 0;
    for (uint32_t i = 0; i < 2 * WORLD_DRAWS; ++i) {
        R_Draw *draw = &draws[count];
        const uint32_t player = (i / (2 * WORLD_DRAWS / w->players)) % w->players;
        R_DrawInit(draw);
        draw->vertices = quad_vertices;
        draw->vertex_count = 4;
        draw->indices = quad_indices;
        draw->index_count = 6;
        draw->material = i % 5 == 4 ? glass : (i % 4 < 2 ? opaque : other);
        perspective(draw->projection, shift);
        draw->view[14] = -4.0f;
        /* Neighbours share a model matrix, so their passes can join. */
        const uint32_t pair = i / 2;
        draw->model[13] = (float)pair * 0.125f;
        draw->ref_width = REF_W;
        draw->ref_height = REF_H;
        draw->viewport = panel(w->players, player);
        draw->scissor = (R_Scissor){(int32_t)draw->viewport.x + 3, (int32_t)draw->viewport.y + 3,
                                    (uint32_t)draw->viewport.width - 6,
                                    (uint32_t)draw->viewport.height - 6, true};
        /* The fog changes from pair to pair, never inside one. */
        draw->fog = (R_FogState){.enabled = pair % 3 == 0,
                                 .color = {0.2f, 0.3f, 0.4f, 1.0f},
                                 .near_plane = 0.1f,
                                 .far_plane = 0.9f};
        if (i == 7) {
            draw->override_colors = true;
            for (int k = 0; k < 4; ++k)
                draw->prim_color[k] = draw->env_color[k] = (float)(tick % 7) / 7.0f;
            draw->tint_amount = 0.5f;
            draw->tint_color[0] = draw->tint_color[1] = draw->tint_color[2] = 0.25f;
        }
        order[count++] = draw;
    }
    R_Draw *clear = R_DrawDepthClear();
    Test_Check(clear != NULL, "a depth clear marker");
    order[count++] = clear;

    /* 2D quads, a framed menu preview under a scissor limit, and a draw whose scissor misses the
     * surface. */
    const R_DrawQuad quads[QUADS] = {{.x = shift,
                                      .y = 4,
                                      .width = 160,
                                      .height = 90,
                                      .src_width = 4,
                                      .src_height = 2,
                                      .color = {1, 1, 1, 1}},
                                     {.x = 200,
                                      .y = 120,
                                      .width = 33,
                                      .height = 17,
                                      .src_x = 1,
                                      .src_width = 2,
                                      .src_height = 2,
                                      .color = {1, 0, 0, 0.5f}}};
    const size_t quad_bytes = R_DrawQuadsBytes(QUADS);
    unsigned char *menu = malloc(quad_bytes * MENU_DRAWS);
    Test_Check(quad_bytes && menu, "room for the quad draws");
    for (size_t i = 0; i < MENU_DRAWS; ++i) {
        R_Draw *draw = R_DrawFromQuadsInto(menu + i * quad_bytes, quads, QUADS, glass, 320.0f,
                                           240.0f, &(R_Scissor){1, 1, 301, 201, true});
        Test_Check(draw != NULL, "a quad draw builds");
        if (i == 1) {
            draw->fit_frame = true;
            draw->has_scissor_limit = true;
            draw->scissor_limit[0] = draw->scissor_limit[1] = 7.5f;
            draw->scissor_limit[2] = (float)w->at.width * 0.75f;
            draw->scissor_limit[3] = (float)w->at.height * 0.75f;
        }
        if (i == 2)
            draw->scissor = (R_Scissor){4000, 4000, 8, 8, true};
        order[count++] = draw;
    }

    R_CommandList list = {0};
    R_Build build = {0};
    const float grey[4] = {0.1f, 0.2f, 0.3f, 1.0f};
    R_Begin(&list, grey);
    Test_Check(R_BuildPasses(&list, &build, order, count, w->at.width, w->at.height, grey,
                             R_TEXFILTER_THREE_POINT),
               "the frame builds");
    Test_Check(list.pass_count > 1 && list.pass_count < count - 2, "alike passes join");
    Det first = det_start();
    digest_frame(&first, &list, &build, w);

    /* A pass taken back leaves no trace. */
    Det before = det_start(), after = det_start();
    det_list(&before, &list);
    const R_ListMark mark = R_ListMarkGet(&list);
    R_Pass again = list.passes[0];
    again.clear_flags = R_CLEAR_NONE;
    Test_Check(R_SubmitPass(&list, &(R_Pass){.clear_depth = 1.0f}) && R_SubmitPass(&list, &again),
               "passes submit after the mark");
    R_ListRewind(&list, &mark);
    det_list(&after, &list);
    Test_Check(before.hash == after.hash, "a rewind restores the list");

    /* A refused draw leaves the list as it was. */
    R_Draw bad = draws[0];
    bad.index_count = 4;
    const R_Draw *refused[2] = {&draws[1], &bad};
    Test_Check(!R_BuildPasses(&list, &build, refused, 2, w->at.width, w->at.height, grey,
                              R_TEXFILTER_HARDWARE),
               "an invalid draw refuses the call");
    after = det_start();
    det_list(&after, &list);
    Test_Check(before.hash == after.hash, "a refused call changes nothing");

    /* The next frame over the same list and build draws the same bits. */
    R_BeginKeep(&list, grey);
    Test_Check(R_BuildPasses(&list, &build, order, count, w->at.width, w->at.height, grey,
                             R_TEXFILTER_THREE_POINT),
               "the second frame builds");
    Det second = det_start();
    digest_frame(&second, &list, &build, w);
    Test_Check(first.hash == second.hash, "a frame reset leaves nothing of the frame before");

    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(clear);
    free(menu);
    return first.hash;
}

int main(void) {
    det_check_poison();
    uint64_t digests[DET_SIZES * DET_RATES + 6];
    size_t n = 0;
    for (size_t size = 0; size < DET_SIZES; ++size)
        for (size_t rate = 0; rate < DET_RATES; ++rate)
            digests[n++] = det_agree(world_scenario, world_reset,
                                     &(World){det_case(size, rate), 1, R_FOG_LEVEL_LINEAR});
    for (uint32_t players = 2; players <= 4; ++players)
        digests[n++] = det_agree(world_scenario, world_reset,
                                 &(World){det_case(1, 1), players, R_FOG_LEVEL_LINEAR});
    digests[n++] =
        det_agree(world_scenario, world_reset, &(World){det_case(1, 1), 1, R_FOG_LEVEL_OFF});
    digests[n++] =
        det_agree(world_scenario, world_reset, &(World){det_case(1, 1), 1, R_FOG_LEVEL_VOLUMETRIC});
    det_distinct(digests, n, "another size, rate, split or fog level draws other bits");
    return 0;
}
