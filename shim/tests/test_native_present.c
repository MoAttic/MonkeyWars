/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The standalone present (render/native_present.h) on a fake backend: a frame's tags become the passes of one command
 * list, in list order. The draws it cannot make yet and the guest commands are counted and not drawn. */
#include "gfx/n64c_dl.h"
#include "render/native_present.h"
#include "render/native_render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

enum { OP_ENDDL = 0xDF };

typedef struct {
    int updates, renders, captures;
    size_t last_keep, last_passes, last_table;
    uint32_t pass_flags[8]; /* the clear flags of the first passes of the last frame */
    int refuse_render;
} Fake;

static bool fake_update(void *user, const R_Mesh *resources, size_t keep) {
    Fake *fake = user;
    ++fake->updates;
    fake->last_keep = keep;
    fake->last_table = resources->texture_count;
    return true;
}

static bool fake_render(void *user, const R_CommandList *commands) {
    Fake *fake = user;
    ++fake->renders;
    fake->last_passes = commands->pass_count;
    for (size_t i = 0; i < commands->pass_count && i < 8; ++i)
        fake->pass_flags[i] = commands->passes[i].clear_flags;
    return !fake->refuse_render && R_Validate(commands);
}

static bool fake_capture(void *user, const char *path) {
    Fake *fake = user;
    ++fake->captures;
    return path && path[0];
}

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

static void put_draw(uintptr_t *list, size_t at, uint64_t id) {
    put(list, at, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)));
}

static int place_calls, place_fills;
static float place_target_w, place_target_h;

static bool test_place(const N64cListPlace *place, bool fill, float target_w, float target_h, float rect[4],
                       float uv[4]) {
    (void)place;
    (void)uv;
    ++place_calls;
    place_target_w = target_w;
    place_target_h = target_h;
    if (fill) {
        ++place_fills;
        return false;
    }
    for (int i = 0; i < 4; ++i)
        rect[i] += 10.0f;
    return true;
}

int main(void) {
    Fake fake;
    memset(&fake, 0, sizeof fake);
    const N64cPresentBackend backend = {fake_update, fake_render, fake_capture, &fake};
    check(n64c_native_present_open(NULL) == NULL, "no backend is refused");
    const N64cPresentBackend incomplete = {NULL, fake_render, NULL, NULL};
    check(n64c_native_present_open(&incomplete) == NULL, "a backend without resources is refused");
    N64cNativePresent *present = n64c_native_present_open(&backend);
    check(present != NULL, "the present opens");
    if (!present)
        return EXIT_FAILURE;

    /* The things a frame names: a registered texture for the rectangle, a stored quad draw, and a stored draw that names
     * the guest's matrices. */
    const uint8_t texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    const uint32_t texture = n64c_native_texture_register(2, 2, texels);
    check(texture != 0, "register a texture");
    const R_TextureHandle quad_texture = R_RegisterTexture(2, 2, texels);
    R_MaterialDef def = R_MaterialDefault(quad_texture);
    def.state.depth_test = def.state.depth_write = false;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_Quad quad = {.x = 10, .y = 10, .width = 20, .height = 20, .src_width = 2, .src_height = 2,
                         .color = {1, 1, 1, 1}};
    R_NativeDraw *built = R_NativeDrawFromQuads(&quad, 1, material, 320, 240, NULL);
    check(built != NULL, "build a quad draw");
    if (!built)
        return EXIT_FAILURE;
    const uint64_t quad_id = n64c_native_render_submit_draw(built);
    built->use_guest_matrices = true;
    const uint64_t guest_id = n64c_native_render_submit_draw(built);
    R_NativeDrawFree(built);
    check(quad_id != 0 && guest_id != 0 && quad_id != guest_id, "store a quad draw and a guest matrix draw");

    N64cDlTexRect rect = {.texture = texture, .left = 400, .top = 320, .right = 464, .bottom = 352, .s = 0, .t = 0,
                          .dsdx = 512, .dtdy = 512, .rgba = 0xffffffffu, .flags = 0};
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    n64c_dl_texrect_pack(&rect, part);

    uintptr_t list[32];
    memset(list, 0, sizeof list);
    size_t at = 0;
    put(list, at++, N64C_DL_MARKER,
        (uintptr_t)n64c_dl_fill_color_marker(n64c_dl_fill_color_w0(40, 90, 160), n64c_dl_fill_color_w1(255)));
    put(list, at++, N64C_DL_MARKER,
        (uintptr_t)n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0(0, 0), n64c_dl_fill_rect_w1(320, 240)));
    put(list, at++, (uintptr_t)0xE7000000u, 0); /* a guest command: counted, not drawn */
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i)
        put(list, at++, N64C_DL_MARKER,
            (uintptr_t)n64c_dl_texrect_marker(n64c_dl_texrect_w0(part[i]), n64c_dl_texrect_w1(i, part[i])));
    put_draw(list, at++, quad_id);
    put_draw(list, at++, guest_id);
    put_draw(list, at++, 0x7fffffffffull); /* a draw the store never held */
    put(list, at++, (uintptr_t)OP_ENDDL << 24, 0);

    N64cPresentStats stats;
    check(n64c_native_present_frame(present, list, 640, 480, NULL, &stats), "the frame is presented");
    check(stats.items == 5 && stats.fills == 1 && stats.texrects == 1 && stats.draws == 1,
          "a fill, a rectangle and a draw are made into draws");
    check(stats.skipped_unsupported == 1 && stats.skipped_missing == 1 && stats.foreign == 1,
          "the guest matrix draw, the missing draw and the guest command are counted");
    check(stats.passes == 3 && fake.last_passes == 3, "three draws are three passes");
    check(fake.renders == 1 && fake.updates == 1 && fake.last_keep == 0 && fake.last_table == 1,
          "the one texture (the quad and the rectangle share their bytes) uploads once with the first frame");
    check(n64c_native_present_capture(present, "frame.ppm") && fake.captures == 1, "the capture goes through the backend");
    check(!n64c_native_present_capture(present, ""), "an empty path is refused by the backend");

    /* The same frame again: drawn again, with the stored draws held and put back each time. */
    check(n64c_native_present_frame(present, list, 640, 480, NULL, &stats) && fake.renders == 2 && stats.passes == 3,
          "the same frame draws again");
    n64c_native_render_release_before(n64c_native_render_next_draw_id());
    check(n64c_native_present_frame(present, list, 640, 480, NULL, &stats) && stats.draws == 0 && stats.skipped_missing == 3 &&
              stats.passes == 2,
          "released draws are missing and the rest still draws");

    /* An empty frame is the clear colour: no passes, still drawn. */
    uintptr_t empty[2] = {(uintptr_t)OP_ENDDL << 24, 0};
    const float blue[4] = {0, 0, 1, 1};
    check(n64c_native_present_frame(present, empty, 640, 480, blue, &stats) && stats.passes == 0 && stats.items == 0,
          "an empty list draws the clear colour");
    check(n64c_native_present_frame(present, NULL, 640, 480, NULL, &stats) && stats.items == 0, "no list is an empty frame");

    /* A backend that refuses the frame, and a target with no size. */
    fake.refuse_render = 1;
    check(!n64c_native_present_frame(present, list, 640, 480, NULL, &stats), "a refused frame is reported");
    fake.refuse_render = 0;
    check(!n64c_native_present_frame(present, list, 0, 480, NULL, &stats), "an empty target is refused");
    check(!n64c_native_present_frame(NULL, list, 640, 480, NULL, &stats), "no present is refused");

    /* The placement hook: it is asked once for the fill and once for the rectangle with the target size, and what it
     * answers is what is drawn. A hook that moves everything by 10 pixels and refuses the fill. */
    place_calls = place_fills = 0;
    n64c_native_present_set_place(test_place);
    n64c_native_render_release_before(n64c_native_render_next_draw_id());
    check(n64c_native_present_frame(present, list, 1280, 720, NULL, &stats), "a frame with a placement hook is presented");
    check(place_calls == 2 && place_fills == 1 && place_target_w == 1280.0f && place_target_h == 720.0f,
          "the hook is asked for the fill and the rectangle with the target size");
    check(stats.fills == 0 && stats.texrects == 1 && stats.skipped_missing >= 1,
          "a fill the hook refuses is not drawn and a rectangle it places is");
    n64c_native_present_set_place(NULL);

    /* A mid frame depth fill (the first person weapon after the world, a split screen panel after the one before): the
     * pass of the draw after it clears the depth and keeps the colour, and the first pass is the only one that clears both. */
    {
        R_NativeDraw *again = R_NativeDrawFromQuads(&quad, 1, material, 320, 240, NULL);
        check(again != NULL, "build a second quad draw");
        if (again) {
            const uint64_t id = n64c_native_render_submit_draw(again);
            R_NativeDrawFree(again);
            uintptr_t zl[32];
            memset(zl, 0, sizeof zl);
            size_t zat = 0;
            put_draw(zl, zat++, id);
            put(zl, zat++, 0xFE000000u, 0x00300000u);      /* G_SETZIMG */
            put(zl, zat++, 0xFF000000u | 319u, 0x00300000u); /* G_SETCIMG on the depth image */
            put(zl, zat++, 0xF6000000u, 0);                /* G_FILLRECT: the depth clear */
            put(zl, zat++, 0xFF000000u | 319u, 0x00200000u);
            put_draw(zl, zat++, id);
            put_draw(zl, zat++, id);
            put(zl, zat++, (uintptr_t)OP_ENDDL << 24, 0);
            memset(fake.pass_flags, 0, sizeof fake.pass_flags);
            check(n64c_native_present_frame(present, zl, 640, 480, NULL, &stats), "a frame with a depth fill is presented");
            check(stats.depth_clears == 1 && stats.draws == 3 && stats.passes == 3, "one depth clear, three draws, three passes");
            check(fake.pass_flags[0] == R_CLEAR_ALL, "the first pass clears colour and depth");
            check(fake.pass_flags[1] == R_CLEAR_DEPTH, "the pass after the depth fill clears the depth and keeps the colour");
            check(fake.pass_flags[2] == R_CLEAR_NONE, "the next pass keeps both");
            /* A fill with no draw after it clears nothing, and one before the first draw leaves the first pass alone. */
            uintptr_t tail[16];
            memset(tail, 0, sizeof tail);
            size_t tat = 0;
            put(tail, tat++, 0xFE000000u, 0x00300000u);
            put(tail, tat++, 0xFF000000u | 319u, 0x00300000u);
            put(tail, tat++, 0xF6000000u, 0);
            put_draw(tail, tat++, id);
            put(tail, tat++, 0xF6000000u, 0);
            put(tail, tat++, (uintptr_t)OP_ENDDL << 24, 0);
            memset(fake.pass_flags, 0, sizeof fake.pass_flags);
            check(n64c_native_present_frame(present, tail, 640, 480, NULL, &stats) && stats.passes == 1 &&
                      fake.pass_flags[0] == R_CLEAR_ALL,
                  "a depth fill before the first draw or after the last adds no pass and no second clear");
        }
    }

    /* The menu previews draw after the wallpaper: stable, only among the draws up to the wallpaper, and a no-op for a list
     * with no wallpaper or no preview. */
    {
        R_NativeDraw d[6];
        memset(d, 0, sizeof d);
        const R_NativeDraw *order[6];
        for (size_t i = 0; i < 6; ++i)
            order[i] = &d[i];
        d[0].fit_frame = true; /* a preview before the wallpaper */
        d[2].fit_frame = true; /* another one */
        d[4].fit_frame = true; /* a preview after the wallpaper stays where it is */
        /* draws 0 and 2 are previews, 1 and 3 are not, and 3 is the wallpaper (4 draws up to it). */
        check(n64c_native_present_previews_after_backdrop(order, 6, 4), "the previews are moved");
        check(order[0] == &d[1] && order[1] == &d[3] && order[2] == &d[0] && order[3] == &d[2] && order[4] == &d[4] &&
                  order[5] == &d[5],
              "the previews follow the wallpaper in their own order and the rest keeps its order");
        for (size_t i = 0; i < 6; ++i)
            order[i] = &d[i];
        check(n64c_native_present_previews_after_backdrop(order, 6, 0) && order[0] == &d[0] && order[3] == &d[3],
              "no wallpaper changes nothing");
        check(n64c_native_present_previews_after_backdrop(order, 6, 7) && order[0] == &d[0], "a wallpaper past the end changes nothing");
        check(n64c_native_present_previews_after_backdrop(NULL, 6, 3), "no draws is accepted");
        d[0].fit_frame = d[2].fit_frame = false;
        check(n64c_native_present_previews_after_backdrop(order, 6, 4) && order[0] == &d[0] && order[2] == &d[2],
              "no previews before the wallpaper changes nothing");
        const float whole[4] = {0, 0, 640, 480}, near_whole[4] = {0.4f, 0.4f, 639.6f, 479.6f},
                    part[4] = {0, 0, 640, 400}, offset[4] = {10, 0, 640, 480};
        check(n64c_native_present_covers_target(whole, 640, 480) && n64c_native_present_covers_target(near_whole, 640, 480),
              "a rectangle over the whole target, to half a pixel, covers it");
        check(!n64c_native_present_covers_target(part, 640, 480) && !n64c_native_present_covers_target(offset, 640, 480),
              "a rectangle short of an edge does not");
    }

    /* A menu preview is a mesh clipped to its bay. The world of a one player match, through the whole view, is not. */
    {
        R_NativeDraw d;
        N64cListPlace place;
        memset(&d, 0, sizeof d);
        memset(&place, 0, sizeof place);
        place.panel_slot = -1;
        d.vertex_count = 12;
        d.ref_width = 1132.0f;
        d.ref_height = 884.0f;
        check(!n64c_native_present_is_preview(&d, &place), "a draw with no viewport and no scissor is no preview");
        d.viewport = (R_Viewport){.x = 0, .y = 0, .width = 1136, .height = 888, .enabled = true};
        check(!n64c_native_present_is_preview(&d, &place), "the world through the whole viewport is no preview");
        d.scissor = (R_Scissor){.x = 0, .y = 0, .width = 1132, .height = 884, .enabled = true};
        check(!n64c_native_present_is_preview(&d, &place), "the world through a whole viewport and scissor is no preview");
        d.scissor = (R_Scissor){.x = 72, .y = 60, .width = 136, .height = 316, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a bay scissor makes a preview");
        d.scissor.enabled = false;
        d.viewport = (R_Viewport){.x = 72, .y = 512, .width = 268, .height = 316, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a bay viewport makes a preview");
        d.viewport = (R_Viewport){.x = 0, .y = 0, .width = 1136, .height = 300, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a viewport short of the bottom edge makes a preview");
        d.viewport = (R_Viewport){.x = 20, .y = 0, .width = 1116, .height = 888, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a viewport short of the left edge makes a preview");
        d.viewport = (R_Viewport){.x = 0, .y = 0, .width = 1000, .height = 888, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a viewport short of the right edge makes a preview");
        d.viewport.enabled = false;
        d.scissor = (R_Scissor){.x = 0, .y = 20, .width = 1132, .height = 864, .enabled = true};
        check(n64c_native_present_is_preview(&d, &place), "a scissor short of the top edge makes a preview");
        d.scissor = (R_Scissor){.x = 72, .y = 60, .width = 136, .height = 316, .enabled = true};
        place.panel_slot = 2;
        check(!n64c_native_present_is_preview(&d, &place), "a draw in a split screen panel is no preview");
        place.panel_slot = -1;
        place.panel_known = true;
        check(!n64c_native_present_is_preview(&d, &place), "a draw in a declared panel span is no preview");
        place.panel_known = false;
        d.vertex_count = 0;
        check(!n64c_native_present_is_preview(&d, &place), "a draw with no vertices is no preview");
        d.vertex_count = 12;
        d.ref_width = 0.0f;
        check(n64c_native_present_is_preview(&d, &place), "a clipped draw in surface pixels is a preview");
        check(!n64c_native_present_is_preview(NULL, &place) && !n64c_native_present_is_preview(&d, NULL),
              "no draw or no place is no preview");
    }

    n64c_native_present_close(present);
    n64c_native_present_close(NULL);
    n64c_native_render_reset();
    if (failures) {
        fprintf(stderr, "native_present: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native_present: tags drawn as passes in list order, unsupported draws counted");
    return EXIT_SUCCESS;
}
