/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A steady frame through the standalone present allocates nothing: the frame's arrays, its draw memory, its pass array
 * and the handle of every texture rectangle are kept from frame to frame. The test counts every malloc, calloc and
 * realloc (the link wraps them) over a run of frames after a warm up, and prints the time a frame takes. The same file
 * builds against the present before the reuse, where the count is not zero, which is the before number of the card. */
#include "gfx/n64c_dl.h"
#include "render/native_list.h"
#include "render/native_present.h"
#include "render/native_render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void *__real_malloc(size_t bytes);
void *__real_calloc(size_t count, size_t bytes);
void *__real_realloc(void *old, size_t bytes);

static unsigned long g_allocations;

void *__wrap_malloc(size_t bytes) {
    ++g_allocations;
    return __real_malloc(bytes);
}

void *__wrap_calloc(size_t count, size_t bytes) {
    ++g_allocations;
    return __real_calloc(count, bytes);
}

void *__wrap_realloc(void *old, size_t bytes) {
    ++g_allocations;
    return __real_realloc(old, bytes);
}

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

enum { OP_ENDDL = 0xDF, TEXTURES = 4, TEXRECTS = 64, FILLS = 16, DRAWS = 16, WARM = 5, FRAMES = 200 };

static bool fake_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)user;
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(void *user, const R_CommandList *commands) {
    (void)user;
    return R_Validate(commands);
}

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec * 1e-6;
}

int main(void) {
    const N64cPresentBackend backend = {fake_update, fake_render, NULL, NULL};
    N64cNativePresent *present = n64c_native_present_open(&backend);
    check(present != NULL, "the present opens");
    if (!present)
        return EXIT_FAILURE;

    /* A menu sized frame: rectangles over a few 64 by 64 textures, fills, and stored quad draws. */
    static uint8_t texels[TEXTURES][64 * 64 * 4];
    uint32_t texture[TEXTURES];
    for (int t = 0; t < TEXTURES; ++t) {
        for (size_t i = 0; i < sizeof(texels[t]); ++i)
            texels[t][i] = (uint8_t)(i * 7u + (size_t)t * 31u);
        texture[t] = n64c_native_texture_register(64, 64, texels[t]);
        check(texture[t] != 0, "register a texture");
    }
    const R_TextureHandle quad_texture = R_RegisterTexture(64, 64, texels[0]);
    R_MaterialDef def = R_MaterialDefault(quad_texture);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_Quad quad = {.x = 10, .y = 10, .width = 20, .height = 20, .src_width = 64, .src_height = 64,
                         .color = {1, 1, 1, 1}};
    uint64_t draw_ids[DRAWS];
    for (int i = 0; i < DRAWS; ++i) {
        R_NativeDraw *built = R_NativeDrawFromQuads(&quad, 1, material, 320, 240, NULL);
        check(built != NULL, "build a quad draw");
        if (!built)
            return EXIT_FAILURE;
        draw_ids[i] = n64c_native_render_submit_draw(built);
        R_NativeDrawFree(built);
    }

    const size_t words = (size_t)FILLS * 2u + (size_t)TEXRECTS * N64C_DL_TEXRECT_PARTS + DRAWS + 1u;
    uintptr_t *dl = calloc(words * 2u, sizeof *dl);
    if (!dl)
        return EXIT_FAILURE;
    size_t at = 0;
    for (int i = 0; i < FILLS; ++i) {
        put(dl, at++, N64C_DL_MARKER,
            (uintptr_t)n64c_dl_fill_color_marker(n64c_dl_fill_color_w0((uint8_t)(i * 9), 90, 160),
                                                 n64c_dl_fill_color_w1(255)));
        put(dl, at++, N64C_DL_MARKER,
            (uintptr_t)n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0((uint16_t)(i * 4), 0), n64c_dl_fill_rect_w1(320, 240)));
    }
    for (int i = 0; i < TEXRECTS; ++i) {
        N64cDlTexRect rect = {.texture = texture[i % TEXTURES], .left = 400 + i * 8, .top = 320, .right = 464 + i * 8,
                              .bottom = 352, .s = 0, .t = 0, .dsdx = 512, .dtdy = 512, .rgba = 0xffffffffu, .flags = 0};
        uint64_t part[N64C_DL_TEXRECT_PARTS];
        n64c_dl_texrect_pack(&rect, part);
        for (unsigned p = 0; p < N64C_DL_TEXRECT_PARTS; ++p)
            put(dl, at++, N64C_DL_MARKER,
                (uintptr_t)n64c_dl_texrect_marker(n64c_dl_texrect_w0(part[p]), n64c_dl_texrect_w1(p, part[p])));
    }
    for (int i = 0; i < DRAWS; ++i) {
        const uint64_t id = draw_ids[i];
        put(dl, at++, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)));
    }
    put(dl, at++, (uintptr_t)OP_ENDDL << 24, 0);

    N64cList list;
    memset(&list, 0, sizeof list);
    check(n64c_native_list_walk(dl, &list), "the list is read");
    check(list.count == (size_t)FILLS + TEXRECTS + DRAWS, "the list holds every fill, rectangle and draw");

    N64cPresentStats stats;
    float clear[4] = {0, 0, 0, 1};
    for (int f = 0; f < WARM; ++f)
        check(n64c_native_present_list(present, &list, true, 1280, 720, clear, &stats), "a warm up frame draws");
    printf("passes a frame: %zu\n", stats.passes); /* also settles stdio's own buffer before the count */
    fflush(stdout);

    g_allocations = 0;
    const double start = now_ms();
    for (int f = 0; f < FRAMES; ++f)
        if (!n64c_native_present_list(present, &list, true, 1280, 720, clear, &stats))
            check(0, "a steady frame draws");
    const double elapsed = now_ms() - start;
    const unsigned long allocations = g_allocations;

    check(stats.fills == FILLS && stats.texrects == TEXRECTS && stats.draws == DRAWS, "every item is drawn");
    printf("steady frames: %d, allocations: %lu, mean frame: %.4f ms\n", FRAMES, allocations, elapsed / FRAMES);
    check(allocations == 0, "a steady frame allocates nothing");
    check(elapsed / FRAMES < 20.0, "a menu frame builds in well under a frame at 60 Hz");

    n64c_native_list_free(&list);
    free(dl);
    n64c_native_present_close(present);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
