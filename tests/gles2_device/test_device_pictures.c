/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of two GPU devices side by side, on real devices and with no cartridge. The program is built once for
 * each device. The scenes hold every combiner, blend, alpha compare, wrap, filter and fog that a draw without dynamic lights
 * can have, both sides of a face, the composite of a smaller world with and without the edge smoothing, a mesh with more
 * vertices than 16 bits count, animated images that fade into one of another size under both filters, smoke that a slanted wall cuts, in two views, a part of a mesh that the renderer keeps, before and after new colours, and for
 * the devices that draw lights every way a lit surface takes them, with the shadow of a body, under each shadow tier. The noise alpha compare is left out: OpenGL ES 2.0 has a noise of its own. No scene draws an image smaller than it
 * is, since the desktop device then filters with anisotropy and the OpenGL ES devices do not.
 *
 *   draw <file>           draws every scene and writes the pictures
 *   compare <file> <file> fails when a scene of the second file differs from the first by more than rounding. The edge smoothing
 *                         may instead hold to the formula of the shader on the world that its own device drew
 */
#include "motech/shadow.h"
#include "motech/status.h"
#include "renderer/r_composite.h"
#include "renderer/r_draw.h"
#include "renderer/r_lights.h"
#include "renderer/r_outline.h"
#include "sys/sys_gpu.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 240, COLUMNS = 8, ROWS = 6, CELLS = COLUMNS * ROWS, IMAGE = 16, BYTES = WIDTH * HEIGHT * 3 };
enum { STEP = 2, OFF_MOST = WIDTH * HEIGHT / 500 }; /* the rounding of a channel, and the pixels that may lie past it */
enum { OFF_SMOOTHED = OFF_MOST * 2 }; /* the edge smoothing divides by small differences, so it widens the rounding */
/* The pixels of an edge smoothing that may lie past the rounding of its formula. Mesa's processor driver, which draws the desktop
 * and the OpenGL ES pictures here, leaves about 190. So a device that does not share it is held to the formula and not to them. */
enum { OFF_FORMULA = 16 };
enum { ACROSS = WIDTH / 2, DOWN = HEIGHT / 2, WORLD_BYTES = ACROSS * DOWN * 3 }; /* the world under a composite */
enum { BAR_END = HEIGHT / 8 }; /* the HUD of the composite scenes lies above this row */
enum { QUADS = 17500, MANY = QUADS * 4 };            /* the large mesh, with more vertices than 16 bits count */

typedef enum { PLAIN, THREE_POINT, FOG_DEPTH, FOG_ENHANCED, WORLD, WORLD_SMOOTHED, LARGE, FADE, FADE_THREE_POINT, SOFT, SOFT_APART, SOFT_OVER, STILL,
               LIT_LEVEL, LIT_RIG, LIT_MENU, LIT_STILL, LIT_STILL_THREE, SCENES } Scene;
static const char *const names[SCENES] = {"draw states", "three point filter", "depth fog", "volumetric fog", "world composite",
                                          "smoothed composite", "large mesh", "fade", "three point fade", "soft smoke",
                                          "soft smoke, a scene a view", "soft smoke, scene over scene", "still level",
                                          "lit level", "lit rig", "lit menu", "still light",
                                          "still light, three point"};
/* The images: two patterns with a glyph between them, a normal map, the baked light of a wall and its visibility. */
enum { PATTERN, GLYPH, WIDE, BUMPS, BAKE, SEEN, TABLE };

static int larger(int a, int b) { return a > b ? a : b; }

static R_Vertex vertices[CELLS * 4];
static uint32_t indices[CELLS * 6];
static R_Batch batches[CELLS];
static R_Material materials[CELLS];
static R_DrawState states[CELLS];
static uint8_t images[2][IMAGE * IMAGE * 4], wide[IMAGE * IMAGE * 2 * 4];
static uint8_t lit_images[3][IMAGE * IMAGE * 4];
static R_Texture table[TABLE];

/** The images of the lit scenes: waves of a normal map, a baked light and the share of four lights. */
static void paint_light(void) {
    for (uint32_t y = 0; y < IMAGE; ++y)
        for (uint32_t x = 0; x < IMAGE; ++x) {
            const size_t at = ((size_t)y * IMAGE + x) * 4u;
            const float lean[2] = {0.5f * sinf((float)x * 0.8f), 0.4f * cosf((float)y * 0.6f)};
            const float up = sqrtf(1.0f - lean[0] * lean[0] - lean[1] * lean[1]);
            const uint8_t bump[4] = {(uint8_t)(128.0f + 127.0f * lean[0]), (uint8_t)(128.0f + 127.0f * lean[1]),
                                     (uint8_t)(128.0f + 127.0f * up), 255};
            const uint8_t bake[4] = {(uint8_t)(90 + x * 6), (uint8_t)(150 - y * 4), (uint8_t)(70 + y * 5), 255};
            const uint8_t seen[4] = {(uint8_t)(255 - x * 9), (uint8_t)(120 + y * 9), 200, 255};
            memcpy(&lit_images[0][at], bump, sizeof bump);
            memcpy(&lit_images[1][at], bake, sizeof bake);
            memcpy(&lit_images[2][at], seen, sizeof seen);
        }
    for (int i = 0; i < 3; ++i)
        table[BUMPS + i] =
            (R_Texture){.width = IMAGE, .height = IMAGE, .rgba8 = lit_images[i], .serial = (uint64_t)(BUMPS + i) + 1u};
}

/** Three images: a pattern with four alphas, a glyph's coverage, and a wider pattern that the first one fades into. */
static void paint(void) {
    for (uint32_t y = 0; y < IMAGE; ++y)
        for (uint32_t x = 0; x < IMAGE; ++x) {
            const size_t at = ((size_t)y * IMAGE + x) * 4u;
            uint8_t *pattern = &images[0][at], *glyph = &images[1][at];
            pattern[0] = (uint8_t)(x * 16);
            pattern[1] = (uint8_t)(y * 16);
            pattern[2] = (uint8_t)((x ^ y) & 4u ? 220 : 30);
            pattern[3] = (uint8_t)(64u * (1u + ((x / 4 + y / 4) & 3u)) - 1u);
            memset(glyph, 255, 3);
            glyph[3] = (uint8_t)(x > 4 && x < 11 && y > 2 && y < 13 ? 255 : 0);
        }
    for (int i = 0; i < 2; ++i)
        table[i] = (R_Texture){.width = IMAGE, .height = IMAGE, .rgba8 = images[i], .serial = (uint64_t)i + 1u};
    for (uint32_t at = 0; at < IMAGE * IMAGE * 2; ++at)
        memcpy(&wide[(size_t)at * 4u],
               (const uint8_t[4]){(uint8_t)(255u - at % 32u * 8u), (uint8_t)(at / 32u * 16u), 90, (uint8_t)(255u - at / 32u * 9u)}, 4);
    table[2] = (R_Texture){.width = IMAGE * 2, .height = IMAGE, .rgba8 = wide, .serial = 3};
}

/** The draw state of a cell. Each row turns one part of the state, over a coloured backdrop that the blends read. */
static R_DrawState state_of(int row, int column) {
    static const uint32_t mixes[COLUMNS][4] = {
        {R_CI_TEXEL, R_CI_ZERO, R_CI_SHADE, R_CI_ZERO},      {R_CI_PRIM, R_CI_ENV, R_CI_TEXEL, R_CI_ENV},
        {R_CI_ONE, R_CI_TEXEL, R_CI_SHADE_ALPHA, R_CI_ZERO}, {R_CI_TEXEL, R_CI_SHADE, R_CI_TEXEL_ALPHA, R_CI_SHADE},
        {R_CI_SHADE, R_CI_PRIM, R_CI_ENV_ALPHA, R_CI_PRIM},  {R_CI_TEXEL, R_CI_ENV, R_CI_PRIM_ALPHA, R_CI_ENV},
        {R_CI_ZERO, R_CI_ZERO, R_CI_ZERO, R_CI_PRIM},        {R_CI_ENV, R_CI_ZERO, R_CI_TEXEL, R_CI_SHADE}};
    R_DrawState state = R_DrawStateFromMaterial(&(R_Material){.filter = R_FILTER_LINEAR});
    state.depth_test = state.depth_write = false;
    switch (row) {
    case 0: state.combiner_mode = (uint32_t)column % 4u; state.sampler.filter = (uint32_t)column / 4u; break;
    case 1: state.blend_mode = (uint32_t)column % 7u; break;
    case 2:
        state.alpha_compare = 1u + (uint32_t)column % 2u;
        state.alpha_cutoff = 0.207f + 0.1f * (float)column; /* no alpha of a pixel */
        state.cull_mode = (uint32_t)column / 3u;
        break;
    case 3:
        state.sampler.wrap_u = (uint32_t)column % 3u;
        state.sampler.wrap_v = (uint32_t)column / 3u;
        state.tile_shift_s = column == 7 ? 1u : 0u;
        state.tile_shift_t = column == 6 ? 15u : 0u;
        break;
    default:
        state.combiner_mode = R_COMBINER_GUEST;
        state.two_cycle = row == 5;
        for (uint32_t slot = 0; slot < 4; ++slot) {
            state.combine[R_COMBINE_SLOT(0, 0, slot)] = state.combine[R_COMBINE_SLOT(0, 1, slot)] = mixes[column][slot];
            state.combine[R_COMBINE_SLOT(1, 0, slot)] = state.combine[R_COMBINE_SLOT(1, 1, slot)] =
                slot == 0 ? (uint32_t)R_CI_COMBINED : mixes[(column + 3) % COLUMNS][slot];
        }
        state.tint_amount = 0.05f * (float)column;
        break;
    }
    memcpy(state.prim_color, (const float[4]){0.9f, 0.4f, 0.1f, 0.6f}, sizeof state.prim_color);
    memcpy(state.env_color, (const float[4]){0.1f, 0.3f, 0.8f, 0.7f}, sizeof state.env_color);
    state.tint_color[0] = 1.0f;
    return state;
}

/** Builds the grid of cells, each a leaning quad with its own state. */
static void make_cells(void) {
    for (int cell = 0; cell < CELLS; ++cell) {
        const int row = cell / COLUMNS, column = cell % COLUMNS;
        const float left = -1.0f + 2.0f * (float)column / COLUMNS, top = 1.0f - 2.0f * (float)row / ROWS;
        /* The row of wraps starts before the image, and its shifted cell reads half as far. The others stay inside it, and
         * no pixel of theirs lies on the edge of a texel, where each device rounds its own way. */
        const float start = row == 3 ? -0.5f : 0.02f;
        float reach = row == 3 ? 1.0f : 0.95f;
        if (row == 3 && column == 6)
            reach = 0.5f;
        for (int corner = 0; corner < 4; ++corner) {
            const float across = corner == 1 || corner == 2 ? 1.0f : 0.0f, down = corner >= 2 ? 1.0f : 0.0f;
            vertices[cell * 4 + corner] =
                (R_Vertex){.position = {left + across * 1.9f / COLUMNS, top - down * 1.9f / ROWS, 0.1f + 0.7f * down},
                           .color = {0.3f + 0.7f * across, 1.0f - 0.5f * down, 0.6f, 0.4f + 0.6f * across},
                           .uv = {start + across * reach, start + down * reach}};
        }
        const uint32_t first = (uint32_t)cell * 4u;
        memcpy(indices + (size_t)cell * 6u, (const uint32_t[6]){first, first + 1, first + 2, first, first + 2, first + 3},
               6 * sizeof *indices);
        states[cell] = state_of(row, column);
        materials[cell] = (R_Material){.texture_index = 0, .filter = R_FILTER_LINEAR};
        batches[cell] = (R_Batch){.first_index = (uint32_t)cell * 6u, .index_count = 6, .material_index = (uint32_t)cell,
                                  .draw_state_index = (uint32_t)cell};
    }
    /* The last cell of the row of blends is a glyph with its shadow. */
    states[COLUMNS * 2 - 1].combiner_mode = R_COMBINER_GLYPH;
    states[COLUMNS * 2 - 1].blend_mode = R_BLEND_PREMULTIPLIED;
    states[COLUMNS * 2 - 1].glyph_shadow_strength = 0.8f;
    materials[COLUMNS * 2 - 1].texture_index = 1;
}

/** A pass over the whole target with the cells. */
static R_Pass cells_pass(Scene scene) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.clear_flags = R_CLEAR_ALL;
    memcpy(pass.clear_color, (const float[4]){0.25f, 0.5f, 0.35f, 1.0f}, sizeof pass.clear_color);
    pass.mesh = (R_Mesh){.vertices = vertices, .vertex_count = (size_t)CELLS * 4, .indices = indices,
                         .index_count = (size_t)CELLS * 6,
                         .textures = table, .texture_count = TABLE, .materials = materials, .material_count = CELLS,
                         .batches = batches, .batch_count = CELLS};
    pass.has_mesh = true;
    pass.draw_states = states;
    pass.draw_state_count = CELLS;
    pass.texture_filter = scene == THREE_POINT || scene == FADE_THREE_POINT ? R_TEXFILTER_THREE_POINT : R_TEXFILTER_HARDWARE;
    if (scene == FOG_DEPTH || scene == FOG_ENHANCED) {
        const bool enhanced = scene == FOG_ENHANCED;
        pass.fog = (R_FogState){.enabled = true, .mode = enhanced ? R_FOG_ENHANCED : R_FOG_LINEAR_DEPTH,
                                .color = {0.8f, 0.8f, 0.9f, 1}, .near_plane = 0.2f,
                                .far_plane = 0.9f};
        pass.model[0] = pass.model[5] = pass.model[10] = pass.model[15] = 1.0f;
    }
    return pass;
}

/** Draws a list on a target of a size and gives its picture, freed with Sys_FreeCapture. */
static unsigned char *shoot_sized(const R_CommandList *list, uint32_t across, uint32_t down) {
    unsigned char *rgb = nullptr;
    uint32_t width = 0, height = 0;
    Test_Check(Sys_Render(list) && Sys_Present(), "the frame is drawn and shown");
    Test_Check(Sys_CaptureFrameToMemory(&rgb, &width, &height) && width == across && height == down, "the frame reads back");
    return rgb;
}

static unsigned char *shoot(const R_CommandList *list) { return shoot_sized(list, WIDTH, HEIGHT); }

/** Draws a list and writes its picture. */
static void take(const R_CommandList *list, FILE *out) {
    unsigned char *rgb = shoot(list);
    Test_Check(fwrite(rgb, 1, BYTES, out) == BYTES, "the picture is written");
    Sys_FreeCapture(rgb);
}

/** The world at half the size under a bar of the HUD. */
static void draw_world(bool smoothed, FILE *out) {
    static const float black[4] = {0, 0, 0, 1};
    static const R_Vertex bar[4] = {{.position = {-0.9f, 0.9f, 0}, .color = {1, 0.8f, 0, 1}},
                                    {.position = {0.2f, 0.9f, 0}, .color = {1, 0.8f, 0, 1}},
                                    {.position = {0.2f, 0.8f, 0}, .color = {1, 0, 0, 1}},
                                    {.position = {-0.9f, 0.8f, 0}, .color = {1, 0, 0, 1}}};
    static const uint32_t order[6] = {0, 1, 2, 0, 2, 3};
    static const R_Material flat = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batch = {.index_count = 6};
    R_CommandList built = {0};
    R_Composite composite = {0};
    R_Pass world = cells_pass(PLAIN), hud;
    R_PassInit(&hud);
    hud.ui = true;
    hud.has_mesh = true;
    hud.mesh = (R_Mesh){.vertices = bar, .vertex_count = 4, .indices = order, .index_count = 6, .textures = table,
                        .texture_count = TABLE, .materials = &flat, .material_count = 1, .batches = &batch, .batch_count = 1};
    R_Begin(&built, black);
    Test_Check(R_SubmitPass(&built, &world) && R_SubmitPass(&built, &hud) &&
                   R_CompositeStage(&composite, &built, WIDTH, HEIGHT, smoothed) == 0,
               "the world is staged");
    composite.list.world_width = WIDTH / 2;
    composite.list.world_height = HEIGHT / 2;
    take(&composite.list, out);
    R_CompositeFree(&composite);
    R_Free(&built);
}

/** Writes the world that the composite scenes scale, as the device draws it on a target of its size. */
static void draw_world_alone(FILE *out) {
    static const float black[4] = {0, 0, 0, 1};
    const R_Pass world = cells_pass(PLAIN);
    R_CommandList list = {0};
    R_Begin(&list, black);
    Test_Check(R_SubmitPass(&list, &world) && Sys_SetRenderSize(ACROSS, DOWN), "the world is staged alone");
    unsigned char *rgb = shoot_sized(&list, ACROSS, DOWN);
    Test_Check(fwrite(rgb, 1, WORLD_BYTES, out) == WORLD_BYTES, "the world is written");
    Sys_FreeCapture(rgb);
    Test_Check(Sys_SetRenderSize(WIDTH, HEIGHT), "the target gets its size back");
    R_Free(&list);
}

/** A mesh of quads along a circle whose last ones lie past the reach of a 16 bit index. One batch holds them all. */
static void draw_large(FILE *out) {
    static const float grey[4] = {0.2f, 0.2f, 0.2f, 1};
    static R_Vertex many[MANY];
    static uint32_t order[QUADS * 6];
    static const R_Material plain = {.texture_index = 0, .filter = R_FILTER_LINEAR};
    for (uint32_t quad = 0; quad < QUADS; ++quad) {
        const float turn = (float)quad * 6.2831853f / (float)QUADS;
        for (uint32_t corner = 0; corner < 4; ++corner) {
            const float across = corner == 1 || corner == 2 ? 0.1f : 0.0f, down = corner >= 2 ? 0.1f : 0.0f;
            many[quad * 4 + corner] = (R_Vertex){.position = {0.7f * cosf(turn) + across, 0.7f * sinf(turn) - down, 0},
                                                 .color = {0.5f + 0.5f * cosf(turn), 0.5f + 0.5f * sinf(turn), 0.5f, 1},
                                                 .uv = {0.25f + across * 5, 0.25f + down * 5}};
        }
        const uint32_t first = quad * 4;
        memcpy(order + (size_t)quad * 6u, (const uint32_t[6]){first, first + 1, first + 2, first, first + 2, first + 3},
               6 * sizeof *order);
    }
    const R_Batch batch = {.index_count = QUADS * 6};
    R_DrawState state = R_DrawStateFromMaterial(&plain);
    state.depth_test = state.depth_write = false;
    R_Pass pass = cells_pass(PLAIN);
    pass.mesh = (R_Mesh){.vertices = many, .vertex_count = MANY, .indices = order,
                         .index_count = (size_t)QUADS * 6, .textures = table, .texture_count = TABLE, .materials = &plain, .material_count = 1, .batches = &batch, .batch_count = 1};
    pass.draw_states = &state;
    pass.draw_state_count = 1;
    R_CommandList list = {0};
    R_Begin(&list, grey);
    Test_Check(R_SubmitPass(&list, &pass), "the large mesh is a valid pass");
    take(&list, out);
    R_Free(&list);
}

/** The cells while each image but the glyph's shows two fifths of the next one. */
static void draw_fade(Scene scene, FILE *out) {
    static const float black[4] = {0, 0, 0, 1};
    for (int cell = 0; cell < CELLS; ++cell) {
        if (materials[cell].texture_index != 0)
            continue;
        materials[cell].later_texture[0] = materials[cell].later_texture[1] = 3;
        materials[cell].clock_rate = 0.5f;
    }
    const R_Pass pass = cells_pass(scene);
    R_CommandList list = {0};
    R_Begin(&list, black);
    list.clock_passed = 0.8f;
    Test_Check(R_SubmitPass(&list, &pass), "the fading pass is valid");
    take(&list, out);
    R_Free(&list);
}

/** The largest step of the red channel between two neighbours of a row, inside one view. */
static int largest_step(const unsigned char *rgb, int row, int from, int to) {
    int most = 0;
    for (int x = from + 1; x < to; ++x) {
        const unsigned char *at = rgb + ((size_t)row * WIDTH + (size_t)x) * 3u;
        most = larger(most, abs(at[0] - at[-3]));
    }
    return most;
}

/**
 * White smoke that faces the eye and a dark wall that slants through it, in two views of another size and another depth range,
 * the second one low on the target. The smoke stands 100 units away and the wall runs from 60 on the left to 140 on the right,
 * so it cuts the smoke in the middle of the view. SOFT_APART clears the depth before each view, as a split screen does. SOFT_OVER
 * starts with a pass that only clears and puts the second view over the first one, so each needs a scene depth of its own.
 */
static R_CommandList smoke_list(Scene scene, float soft) {
    static const R_Vertex corners[8] = {{.position = {-90, 60, 60}, .color = {0.1f, 0.1f, 0.1f, 1}},
                                        {.position = {90, 60, 140}, .color = {0.1f, 0.1f, 0.1f, 1}},
                                        {.position = {90, -60, 140}, .color = {0.1f, 0.1f, 0.1f, 1}},
                                        {.position = {-90, -60, 60}, .color = {0.1f, 0.1f, 0.1f, 1}},
                                        {.position = {-60, 40, 100}, .color = {1, 1, 1, 0.8f}},
                                        {.position = {60, 40, 100}, .color = {1, 1, 1, 0.8f}},
                                        {.position = {60, -40, 100}, .color = {1, 1, 1, 0.8f}},
                                        {.position = {-60, -40, 100}, .color = {1, 1, 1, 0.8f}}};
    static const uint32_t order[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    static const R_Material flat = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch parts[2] = {{.index_count = 6}, {.first_index = 6, .index_count = 6, .draw_state_index = 1}};
    const R_Viewport views[2] = {{.width = ACROSS, .height = HEIGHT, .max_depth = 1, .enabled = true},
                                 {.x = scene == SOFT_OVER ? ACROSS / 2 : ACROSS, .y = DOWN, .width = ACROSS, .height = DOWN,
                                  .min_depth = 0.25f, .max_depth = 0.75f, .enabled = true}};
    static const float bend = 1000.0f / 990.0f, black[4] = {0, 0, 0, 1};
    static R_DrawState kinds[2];
    R_CommandList list = {0};
    kinds[0] = kinds[1] = R_DrawStateFromMaterial(&flat);
    kinds[1].depth_write = false;
    kinds[1].blend_mode = R_BLEND_ALPHA;
    kinds[1].soft = soft;
    R_Begin(&list, black);
    if (scene == SOFT_OVER) {
        R_Pass clear;
        R_PassInit(&clear);
        clear.clear_flags = R_CLEAR_ALL;
        Test_Check(R_SubmitPass(&list, &clear), "a pass that only clears is valid");
    }
    for (int view = 0; view < 2; ++view) {
        R_Pass pass;
        R_PassInit(&pass);
        pass.clear_flags = scene == SOFT ? (view == 0 ? R_CLEAR_ALL : R_CLEAR_NONE) : R_CLEAR_DEPTH;
        pass.viewport = views[view];
        /* The eye looks along +z: near 10, far 1000, and half of 90 degrees to each side. */
        memcpy(pass.projection.matrix, (const float[16]){1, 0, 0, 0, 0, 1, 0, 0, 0, 0, bend, 1, 0, 0, -10.0f * bend, 0},
               sizeof pass.projection.matrix);
        pass.mesh = (R_Mesh){.vertices = corners, .vertex_count = 8, .indices = order, .index_count = 12, .textures = table,
                             .texture_count = TABLE, .materials = &flat, .material_count = 1, .batches = parts, .batch_count = 2};
        pass.has_mesh = true;
        pass.draw_states = kinds;
        pass.draw_state_count = 2;
        Test_Check(R_SubmitPass(&list, &pass), "the pass of the smoke is valid");
    }
    return list;
}

/** The hard smoke ends in a line at the wall and the soft one does not. Away from the wall both are the same. */
static void draw_soft(FILE *out) {
    enum { UPPER = HEIGHT / 2, LOWER = HEIGHT * 3 / 4 };
    /* The lists share their draw states, so each is drawn before the next is built. */
    R_CommandList hard = smoke_list(SOFT, 0.0f);
    unsigned char *cut = shoot(&hard);
    R_CommandList soft = smoke_list(SOFT, 25.0f);
    unsigned char *faded = shoot(&soft);
    const int rows[2] = {UPPER, LOWER};
    for (int view = 0; view < 2; ++view) {
        /* The edges of the smoke itself lie outside of these columns, and at three quarters the wall is 25 units behind it. */
        const int from = view * WIDTH / 2 + WIDTH * 3 / 16, to = view * WIDTH / 2 + WIDTH * 6 / 16;
        const int line = largest_step(cut, rows[view], from, to), left = largest_step(faded, rows[view], from, to);
        const size_t clear_at = ((size_t)rows[view] * WIDTH + (size_t)to) * 3u;
        (void)printf("view %d: the wall cuts hard smoke by %d levels a pixel and soft smoke by %d\n", view, line, left);
        Test_Check(line > 150 && left < 20, "no line where the wall cuts soft smoke");
        Test_Check(abs(cut[clear_at] - faded[clear_at]) <= STEP, "smoke away from the wall shows whole");
    }
    Test_Check(fwrite(faded, 1, BYTES, out) == BYTES, "the picture is written");
    Sys_FreeCapture(cut);
    R_Free(&hard);
    R_Free(&soft);
    R_CommandList apart = smoke_list(SOFT_APART, 25.0f);
    unsigned char *parted = shoot(&apart);
    Test_Check(memcmp(faded, parted, BYTES) == 0, "views that share no pixel draw the same with a depth clear each");
    Test_Check(fwrite(parted, 1, BYTES, out) == BYTES, "the picture is written");
    Sys_FreeCapture(faded);
    Sys_FreeCapture(parted);
    R_Free(&apart);
    R_CommandList over = smoke_list(SOFT_OVER, 25.0f);
    take(&over, out);
    R_Free(&over);
}

/**
 * The cells but the first row as a part of a mesh that the renderer keeps, in the colours that a change gave it after a first picture. It
 * has to show what the same cells show from arrays of their own.
 */
static void draw_still(FILE *out) {
    enum { FIRST = COLUMNS * 6, LEFT = (CELLS - COLUMNS) * 6 };
    static const float black[4] = {0, 0, 0, 1}, dark[4] = {0.2f, 0.1f, 0.3f, 1};
    static MoTechSceneVertex kept[CELLS * 4];
    static float painted[CELLS * 4][4];
    static R_Batch parts[CELLS - COLUMNS];
    uint32_t id = 0;
    for (int i = 0; i < CELLS * 4; ++i) {
        kept[i] = (MoTechSceneVertex){.position = {vertices[i].position[0], vertices[i].position[1], vertices[i].position[2]},
                                      .normal = {0, 0, 1}, .u = vertices[i].uv[0], .v = vertices[i].uv[1]};
        memcpy(kept[i].color, dark, sizeof dark);
        memcpy(painted[i], vertices[i].color, sizeof painted[i]);
    }
    for (int i = 0; i < CELLS - COLUMNS; ++i) {
        parts[i] = batches[COLUMNS + i];
        parts[i].first_index -= FIRST;
    }
    Test_Check(R_WorldMeshCreate(kept, (size_t)CELLS * 4, indices, (size_t)CELLS * 6, &id) == MOTECH_OK, "the mesh is kept");
    R_Pass pass = cells_pass(PLAIN);
    pass.model[0] = pass.model[5] = pass.model[10] = pass.model[15] = 1.0f;
    pass.mesh.batches = parts;
    pass.mesh.batch_count = CELLS - COLUMNS;
    pass.mesh.index_count = LEFT;
    R_Pass plain = pass;
    plain.mesh.indices = indices + FIRST;
    pass.mesh.vertices = nullptr;
    pass.mesh.indices = nullptr;
    pass.mesh.world_mesh = id;
    pass.mesh.first_index = FIRST;
    unsigned char *shown[3];
    for (int turn = 0; turn < 3; ++turn) {
        R_CommandList list = {0};
        R_Begin(&list, black);
        Test_Check(R_SubmitPass(&list, turn == 2 ? &plain : &pass), "the still pass is valid");
        shown[turn] = shoot(&list);
        R_Free(&list);
        if (turn == 0)
            Test_Check(R_WorldMeshRecolor(id, 0, painted[0], CELLS * 4) == MOTECH_OK, "the mesh takes new colours");
    }
    Test_Check(memcmp(shown[0], shown[1], BYTES) != 0, "the new colours show");
    Test_Check(memcmp(shown[1], shown[2], BYTES) == 0, "a kept mesh shows what its arrays show");
    Test_Check(fwrite(shown[1], 1, BYTES, out) == BYTES, "the picture is written");
    for (int turn = 0; turn < 3; ++turn)
        Sys_FreeCapture(shown[turn]);
    R_WorldMeshDestroy(id);
}

/* The lights of the lit scenes: two of the level, a lamp that the bake holds, the rest of the light, a shot, a light of the weapon
 * alone, and behind them the light of a preview. */
enum { SUN, LAMP, HELD, REST, SHOT, HAND, LIGHTS, PREVIEW = LIGHTS, LIT_ROWS };
enum { LIT_COLUMNS = 4, LIT_CELLS = LIT_COLUMNS * 2, FACES = 2 };

/** What a cell of a lit scene is. */
typedef struct LitCell {
    bool rig, baked, body, pickup, weapon, self_lit, relief, own_shadow, rimmed, program, plain, adds, fogged;
} LitCell;
/* The last row is that of both still light scenes. */
static const LitCell lit_cells[LIT_STILL + 1 - LIT_LEVEL][LIT_CELLS] = {
    {{.rig = true, .baked = true},
     {.rig = true, .baked = true, .program = true},
     {.rig = true, .body = true},
     {.rig = true, .weapon = true},
     {.rig = true, .body = true, .pickup = true},
     {.rig = true, .fogged = true},
     {.rig = true, .self_lit = true, .relief = true},
     {.rig = true, .body = true, .program = true}},
    {{.rig = true, .plain = true},
     {.rig = true, .weapon = true},
     {.rig = true, .body = true},
     {.rig = true, .body = true, .pickup = true},
     {.rig = true, .program = true},
     {.rig = true, .plain = true, .body = true, .fogged = true},
     {.weapon = true},
     {.plain = true}},
    {{.relief = true, .own_shadow = true},
     {.relief = true, .rimmed = true},
     {.relief = true, .own_shadow = true, .rimmed = true, .plain = true},
     {.weapon = true, .adds = true},
     {.relief = true},
     {.program = true},
     {.weapon = true, .program = true},
     {.fogged = true}},
    {{.rig = true, .baked = true},
     {.rig = true, .baked = true, .program = true},
     {.rig = true, .baked = true, .plain = true},
     {.rig = true, .baked = true, .fogged = true},
     {.rig = true, .baked = true, .plain = true, .fogged = true},
     {.rig = true, .baked = true, .program = true, .fogged = true},
     {.rig = true, .baked = true, .program = true, .plain = true},
     {.rig = true, .baked = true}}};

static R_Vertex lit_corners[FACES][4];
static const float lit_normals[FACES][4][3] = {{{-0.3f, 0.2f, 0.9f}, {0.4f, 0.3f, 0.85f}, {0.2f, -0.4f, 0.9f}, {-0.2f, -0.3f, 0.95f}},
                                               {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}}};
static const uint32_t lit_order[6] = {0, 1, 2, 0, 2, 3};
static const float lit_eye[3] = {0, 0, 200};
/* The eye looks along -z: near 10, far 1000. */
static const float lit_bend = 1000.0f / 990.0f;

/** A leaning wall, and the body before it that throws its shadow. */
static void make_lit_corners(void) {
    static const float x[4] = {-1, 1, 1, -1}, y[4] = {1, 1, -1, -1};
    for (int i = 0; i < 4; ++i) {
        const float across = x[i] * 0.5f + 0.5f, down = 0.5f - y[i] * 0.5f;
        const float uv[2] = {0.03f + 0.93f * across, 0.04f + 0.91f * down};
        lit_corners[0][i] = (R_Vertex){.position = {x[i] * 90, y[i] * 90, x[i] * 20 - y[i] * 10},
                                       .color = {0.1f + 0.8f * across, 0.15f + 0.7f * down, 0.5f, 1},
                                       .uv = {uv[0], uv[1]}};
        lit_corners[1][i] = (R_Vertex){.position = {x[i] * 14 - 20, y[i] * 18 + 10, 50}, .color = {0.9f, 0.7f, 0.5f, 1},
                                       .uv = {uv[0], uv[1]}};
    }
}

static MoTechLight lit_lamp(float x, float y, float z, float intensity, uint32_t flags) {
    return (MoTechLight){.type = MOTECH_LIGHT_POINT, .flags = flags, .position = {x, y, z}, .color = {1, 0.8f, 0.6f},
                         .intensity = intensity, .attenuation = motech_attenuation_inverse_square(400.0f), .source_radius = 2.0f};
}

/** Plans the shadows of the body and packs every light. */
static void make_lights(MoTechShadowPlan *plan, MoTechLightRow *rows) {
    const MoTechLight lights[LIT_ROWS] = {
        [SUN] = {.type = MOTECH_LIGHT_DIRECTIONAL, .direction = motech_vec3_normalize((MoTechVec3){0.5f, -0.2f, -1}),
                 .color = {1, 0.95f, 0.8f}, .intensity = 1.2f},
        /* High over the flat body, or its shadow on itself would hang on the last bits of the depth. */
        [LAMP] = lit_lamp(-70, 50, 170, 24000.0f, 0),
        [HELD] = lit_lamp(30, 50, 180, 16000.0f, 0),
        [REST] = {.type = MOTECH_LIGHT_DIRECTIONAL, .direction = {0, 0, -1}, .color = {1, 1, 1}, .intensity = 0.5f},
        [SHOT] = lit_lamp(50, -50, 60, 5000.0f, MOTECH_LIGHT_NO_SHADOW),
        [HAND] = lit_lamp(-50, -60, 80, 7000.0f, MOTECH_LIGHT_NO_SHADOW),
        [PREVIEW] = {.type = MOTECH_LIGHT_DIRECTIONAL, .direction = motech_vec3_normalize((MoTechVec3){0.3f, -0.4f, -1}),
                     .color = {1, 1, 1}, .intensity = 1.0f}};
    const MoTechShadowCaster caster = {.center = {-20, 10, 50}, .radius = 24.0f, .id = 1};
    const MoTechVec3 eye = {lit_eye[0], lit_eye[1], lit_eye[2]};
    const MoTechShadowRequest request = {.lights = lights, .casters = &caster, .eyes = &eye, .light_count = LIT_ROWS,
                                         .caster_count = 1, .eye_count = 1,
                                         .budget = {.atlas_side = 1024, .tile_side_max = 256, .tile_side_min = 256,
                                                    .tile_count = 8, .tiles_per_caster = 8, .throw_length = 300.0f}};
    Test_Check(motech_shadow_plan(&request, plan) == MOTECH_OK && plan->tile_count == 5, "each light with a shadow has a tile");
    for (uint32_t i = 0; i < LIT_ROWS; ++i)
        Test_Check(motech_light_pack(&lights[i], i, nullptr, plan, &rows[i]) == MOTECH_OK, "a light packs");
}

/** The pass of a cell: the lit wall, or the body that throws the shadow. */
static R_Pass lit_pass(const LitCell *cell, int face, int at, const R_LightSet *set, const float projection[16]) {
    static const uint32_t inputs[4] = {R_CI_TEXEL, R_CI_ZERO, R_CI_SHADE, R_CI_ZERO};
    static const R_BodyLight around = {.air = {{0.2f, 0.1f, 0.1f}, {0.1f, 0.2f, 0.1f}, {0.1f, 0.1f, 0.2f}, {0.2f, 0.2f, 0.1f},
                                               {0.1f, 0.2f, 0.2f}, {0.2f, 0.1f, 0.2f}},
                                       .share = {0.8f, 0.6f, 0.7f, 1.0f}, .level = 0.9f};
    static const R_Batch batch = {.index_count = 6};
    static R_Material kinds[LIT_CELLS][FACES];
    static R_DrawState drawn[LIT_CELLS][FACES];
    R_Material *material = &kinds[at][face];
    R_DrawState *state = &drawn[at][face];
    *material = (R_Material){.texture_index = PATTERN, .filter = R_FILTER_LINEAR, .normal_map = cell->plain || face ? 0 : BUMPS + 1};
    *state = R_DrawStateFromMaterial(material);
    state->depth_test = state->depth_write = true;
    if (cell->adds)
        state->blend_mode = R_BLEND_ADDITIVE;
    if (cell->program) {
        state->combiner_mode = R_COMBINER_GUEST;
        for (uint32_t slot = 0; slot < 4; ++slot)
            state->combine[R_COMBINE_SLOT(0, 0, slot)] = state->combine[R_COMBINE_SLOT(0, 1, slot)] = inputs[slot];
    }
    R_Pass pass;
    R_PassInit(&pass);
    pass.clear_flags = at == 0 && face == 0 ? R_CLEAR_ALL : R_CLEAR_NONE;
    pass.clear_color[1] = 0.3f;
    pass.viewport = (R_Viewport){.x = (float)(at % LIT_COLUMNS) * WIDTH / LIT_COLUMNS, .y = (float)(at / LIT_COLUMNS) * DOWN,
                                 .width = (float)WIDTH / LIT_COLUMNS, .height = DOWN, .max_depth = 1, .enabled = true};
    memcpy(pass.projection.matrix, projection, sizeof pass.projection.matrix);
    pass.model[0] = pass.model[5] = pass.model[10] = pass.model[15] = 1.0f;
    pass.mesh = (R_Mesh){.vertices = lit_corners[face], .vertex_count = 4, .indices = lit_order, .index_count = 6,
                         .normals = lit_normals[face], .textures = table, .texture_count = TABLE, .materials = material,
                         .material_count = 1, .batches = &batch, .batch_count = 1};
    pass.has_mesh = pass.lit = true;
    pass.draw_states = state;
    pass.draw_state_count = 1;
    pass.lights = set;
    pass.body_light = &around;
    pass.rig = cell->rig;
    if (cell->fogged)
        pass.fog = (R_FogState){.enabled = true, .color = {0.5f, 0.6f, 0.9f, 1}, .near_plane = 0.9f, .far_plane = 1.0f};
    if (face) {
        pass.body = true;
        pass.shadow_caster = 1;
        return pass;
    }
    pass.baked = cell->baked;
    pass.body = cell->body;
    pass.pickup = cell->pickup;
    pass.weapon_pass = cell->weapon;
    pass.self_lit = cell->self_lit;
    pass.relief = cell->relief;
    pass.own_shots = cell->body ? 1u : 0u;
    if (!cell->relief)
        return pass;
    pass.own_shadow = cell->own_shadow ? PREVIEW + 1u : 0u;
    pass.outline = cell->rimmed ? 1u : 0u;
    pass.lighting = (R_LightState){.enabled = true, .ambient = {0.3f, 0.35f, 0.4f}, .diffuse_color = {0.7f, 0.6f, 0.5f},
                                   .diffuse_direction = {-0.268f, 0.358f, 0.894f}, .rim = cell->rimmed ? 0.9f : 0.0f,
                                   .rim_direction = {0.6f, 0.64f, 0.48f}};
    memcpy(pass.eye, lit_eye, sizeof pass.eye);
    return pass;
}

/** Every way a lit surface takes its light, a cell each, with the shadow of the body that the first cell shows. A device without lights leaves the picture out. */
static void draw_lit(Scene scene, FILE *out) {
    static const float black[4] = {0, 0, 0, 1};
    const float shift = 190.0f * lit_bend;
    const float projection[16] = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, -lit_bend, -1, 0, 0, shift, 200};
    static MoTechShadowPlan plan;
    static MoTechLightRow rows[LIT_ROWS + R_OUTLINE_ROWS];
    if (!Sys_GpuBackend()->draws_lights())
        return;
    make_lit_corners();
    make_lights(&plan, rows);
    const R_OutlinePart part = {.vertices = lit_corners[1], .indices = lit_order, .index_count = 6};
    R_OutlineDraw(projection, &part, &rows[LIT_ROWS]);
    R_LightSet set = {.lights = rows, .light_count = LIGHTS, .world_light_count = HAND, .tiles = plan.tiles,
                      .tile_count = plan.tile_count, .atlas_side = 1024, .rig_count = 2, .room_count = 2, .preview_count = 1,
                      .outline_count = 1, .rig_sky = {0.35f, 0.4f, 0.5f}, .rig_ground = {0.3f, 0.2f, 0.15f},
                      .rig_shadow_tint = {0.1f, 0.12f, 0.2f}, .rig_rim = {0.6f, 0.7f, 0.9f}, .rig_rim_direction = {0.6f, 0, -0.8f},
                      .rig_ceiling = 0.95f, .rig_on = true, .linear = scene == LIT_LEVEL, .rig_bump = scene == LIT_RIG,
                      .shadow_quality = (uint32_t)(R_SHADOW_HIGH - (scene - LIT_LEVEL)), .exposure = 0.8f, .bake_scale = 0.6f,
                      .bake_light = BAKE, .bake_visibility = SEEN, .channels = {0, 1, 2, 3}, .weapon_lift = 0.2f};
    memcpy(set.camera, lit_eye, sizeof set.camera);
    if (!set.linear)
        set.room_count = 0;
    const bool still = scene >= LIT_STILL;
    if (still) { /* the sun and the lamp of the level alone, with no shadow, so the software device keeps the light of the walls */
        set.linear = true;
        set.shadow_quality = R_SHADOW_HIGH;
        set.light_count = set.world_light_count = HELD;
        set.room_count = set.tile_count = set.preview_count = set.outline_count = 0;
        for (int light = SUN; light < HELD; ++light)
            rows[light].tile_count = 0;
    }
    R_CommandList list = {0};
    R_Begin(&list, black);
    for (int at = 0; at < LIT_CELLS; ++at)
        for (int face = 0; face < (at == 0 && !still ? FACES : 1); ++face) {
            R_Pass pass = lit_pass(&lit_cells[(still ? LIT_STILL : scene) - LIT_LEVEL][at], face, at, &set, projection);
            if (scene == LIT_STILL_THREE)
                pass.texture_filter = R_TEXFILTER_THREE_POINT;
            Test_Check(R_SubmitPass(&list, &pass), "a lit pass is valid");
        }
    /* The software device keeps the light of a wall from the second picture on. */
    for (int turn = 0; still && turn < 2; ++turn)
        Sys_FreeCapture(shoot(&list));
    take(&list, out);
    R_Free(&list);
}

static void draw(const char *path) {
    const Sys_Config config = {.application_id = "rage-device-pictures-test", .window_title = "device pictures",
                               .width = WIDTH, .height = HEIGHT, .offscreen = true};
    static const float black[4] = {0, 0, 0, 1};
    FILE *out = fopen(path, "wb");
    Test_Check(out != nullptr, "the file of the pictures opens");
    Test_Check(Sys_Init(&config) && Sys_SetRenderSize(WIDTH, HEIGHT), "the device opens offscreen");
    paint();
    paint_light();
    make_cells();
    const R_Pass first = cells_pass(PLAIN);
    Test_Check(Sys_SetRenderResources(&first.mesh), "the textures upload");
    for (Scene scene = PLAIN; scene <= FOG_ENHANCED; ++scene) {
        const R_Pass pass = cells_pass(scene);
        R_CommandList list = {0};
        R_Begin(&list, black);
        Test_Check(R_SubmitPass(&list, &pass), "the pass is valid");
        take(&list, out);
        R_Free(&list);
    }
    draw_world(false, out);
    draw_world(true, out);
    draw_world_alone(out);
    draw_large(out);
    draw_fade(FADE, out);
    draw_fade(FADE_THREE_POINT, out);
    draw_soft(out);
    draw_still(out);
    for (Scene scene = LIT_LEVEL; scene < SCENES; ++scene)
        draw_lit(scene, out);
    Sys_SetCrt(Sys_ShowFiltersSupported());
    Test_Check(Sys_Present(), "the picture shows through the CRT filter");
    Sys_SetCrt(false);
    Sys_Shutdown();
    Test_Check(fclose(out) == 0, "the pictures are stored");
}

typedef struct {
    double c[3];
} Tone;

static double light_of(Tone tone) { return tone.c[0] * 0.299 + tone.c[1] * 0.587 + tone.c[2] * 0.114; }

/** Reads the world between its pixels, with no rounding. */
static Tone world_at(const unsigned char *world, double u, double v) {
    const double x = u * ACROSS - 0.5, y = v * DOWN - 0.5;
    const double left = floor(x), top = floor(y);
    Tone out = {0};
    for (int tap = 0; tap < 4; ++tap) {
        const int right = tap & 1, below = tap >> 1;
        const double column = fmin(fmax(left + right, 0.0), ACROSS - 1), row = fmin(fmax(top + below, 0.0), DOWN - 1);
        const double weight = (right ? x - left : 1.0 - (x - left)) * (below ? y - top : 1.0 - (y - top));
        const size_t at = ((size_t)row * ACROSS + (size_t)column) * 3u;
        for (size_t c = 0; c < 3; ++c)
            out.c[c] += weight * world[at + c] / 255.0;
    }
    return out;
}

static Tone half_way(Tone a, Tone b) {
    for (size_t c = 0; c < 3; ++c)
        a.c[c] = 0.5 * (a.c[c] + b.c[c]);
    return a;
}

/** The mean of the world on both sides of a place. */
static Tone pair_at(const unsigned char *world, const double at[2], double across, double down) {
    return half_way(world_at(world, at[0] - across, at[1] - down), world_at(world, at[0] + across, at[1] + down));
}

/** What fxaa_color of triangle.frag gives a pixel of the full picture. */
static Tone smoothed_at(const unsigned char *world, int x, int y) {
    const double at[2] = {(x + 0.5) / WIDTH, (y + 0.5) / HEIGHT}, texel[2] = {1.0 / ACROSS, 1.0 / DOWN};
    const Tone middle = world_at(world, at[0], at[1]);
    double corner[4], low = light_of(middle), high = low, sum = 0;
    for (int i = 0; i < 4; ++i) {
        corner[i] = light_of(world_at(world, at[0] + (i & 1 ? texel[0] : -texel[0]), at[1] + (i & 2 ? texel[1] : -texel[1])));
        low = fmin(low, corner[i]);
        high = fmax(high, corner[i]);
        sum += corner[i];
    }
    if (high - low < fmax(1.0 / 24.0, high * 0.125))
        return middle;
    double across = corner[2] + corner[3] - corner[0] - corner[1], down = corner[0] + corner[2] - corner[1] - corner[3];
    const double scale = 1.0 / (fmin(fabs(across), fabs(down)) + fmax(sum * 0.25 / 8.0, 1.0 / 128.0));
    across = fmin(fmax(across * scale, -8.0), 8.0) * texel[0];
    down = fmin(fmax(down * scale, -8.0), 8.0) * texel[1];
    const Tone tight = pair_at(world, at, across / 6.0, down / 6.0);
    const Tone wide = half_way(tight, pair_at(world, at, across * 0.5, down * 0.5));
    return light_of(wide) < low || light_of(wide) > high ? tight : wide;
}

/** Counts the pixels of a smoothed picture that lie past the rounding of the formula. */
static int off_formula(const unsigned char *shown, const unsigned char *world, int *most) {
    int off = 0;
    *most = 0;
    for (int y = BAR_END; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x) {
            const Tone wanted = smoothed_at(world, x, y);
            int apart = 0;
            for (size_t c = 0; c < 3; ++c)
                apart = larger(apart, abs((int)lround(wanted.c[c] * 255.0) - shown[((size_t)y * WIDTH + (size_t)x) * 3u + c]));
            *most = larger(*most, apart);
            off += apart > STEP;
        }
    return off;
}

static int compare(const char *const paths[2]) {
    static unsigned char pictures[2][BYTES];
    FILE *files[2];
    int failed = 0;
    for (int i = 0; i < 2; ++i) {
        files[i] = fopen(paths[i], "rb");
        Test_Check(files[i] != nullptr, "a file of pictures opens");
    }
    const Scene end = Sys_GpuBackend()->draws_lights() ? SCENES : LIT_LEVEL;
    for (Scene scene = PLAIN; scene < end; ++scene) {
        for (int i = 0; i < 2; ++i)
            Test_Check(fread(pictures[i], 1, BYTES, files[i]) == BYTES, "a file holds every picture");
        int most = 0, off = 0, colours = 0;
        for (size_t pixel = 0; pixel < BYTES; pixel += 3) {
            int apart = 0;
            for (size_t c = 0; c < 3; ++c)
                apart = larger(apart, abs(pictures[0][pixel + c] - pictures[1][pixel + c]));
            most = larger(most, apart);
            off += apart > STEP;
            colours += pixel && memcmp(&pictures[0][pixel], &pictures[0][pixel - 3], 3) != 0;
        }
        const int allowed = scene == WORLD_SMOOTHED ? OFF_SMOOTHED : OFF_MOST;
        bool alike = off <= allowed;
        if (scene == WORLD_SMOOTHED) {
            static unsigned char world[WORLD_BYTES];
            for (int i = 0; i < 2; ++i) {
                int farthest = 0;
                Test_Check(fread(world, 1, WORLD_BYTES, files[i]) == WORLD_BYTES, "a file holds the world");
                const int past = off_formula(pictures[i], world, &farthest);
                (void)printf("  picture %d by the formula of the shader: most %d, %d pixels past %d\n", i + 1, farthest, past, STEP);
                alike = alike || (i == 1 && past <= OFF_FORMULA);
            }
        }
        const bool ok = alike && colours > WIDTH;
        (void)printf("%-20s %s  most %3d, %d of %d pixels past %d\n", names[scene], ok ? "same" : "DIFFERS", most, off,
                     WIDTH * HEIGHT, STEP);
        failed += !ok;
    }
    for (int i = 0; i < 2; ++i)
        Test_Check(fclose(files[i]) == 0, "a file closes");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

/** An OpenGL ES device tells the player to get its own version, the software device asks for no driver, and Vulkan is the word of
 * the desktop device alone. */
static void check_needs(void) {
    const Sys_GpuDevice *device = Sys_GpuBackend();
    const bool gles = strstr(device->name(), "OpenGL ES") != nullptr;
    const bool soft = !strcmp(device->name(), "Software");
    Test_Check(soft || strstr(device->needs(), gles ? device->name() : "Vulkan"), "the device names the API it needs");
    Test_Check(!(gles || soft) || !strstr(device->needs(), "Vulkan"), "only the desktop device asks for Vulkan");
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "draw")) {
        check_needs();
        draw(argv[2]);
        return EXIT_SUCCESS;
    }
    if (argc == 4 && !strcmp(argv[1], "compare"))
        return compare((const char *const[2]){argv[2], argv[3]});
    (void)fprintf(stderr, "usage: %s draw <file> | compare <file> <file>\n", argv[0]);
    return EXIT_FAILURE;
}
