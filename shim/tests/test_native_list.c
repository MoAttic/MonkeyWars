/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native list walker (render/native_list.h) on translated lists built by hand: the tags it keeps and their order, the
 * calls and branches it follows, the guest commands it counts and does not draw, and the tags that make no whole item. */
#include "render/native_list.h"
#include "gfx/n64c_dl.h"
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

enum { OP_DL = 0xDE, OP_ENDDL = 0xDF };

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

static void put_color(uintptr_t *list, size_t at, uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    put(list, at, N64C_DL_MARKER, (uintptr_t)n64c_dl_fill_color_marker(n64c_dl_fill_color_w0(r, g, b), n64c_dl_fill_color_w1(a)));
}

static void put_rect(uintptr_t *list, size_t at, uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
    put(list, at, N64C_DL_MARKER, (uintptr_t)n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0(l, t), n64c_dl_fill_rect_w1(r, b)));
}

static void put_draw(uintptr_t *list, size_t at, uint64_t id) {
    put(list, at, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(id), n64c_dl_draw_w1(id)));
}

static void put_texrect_part(uintptr_t *list, size_t at, const uint64_t part[N64C_DL_TEXRECT_PARTS], unsigned index) {
    put(list, at, N64C_DL_MARKER,
        (uintptr_t)n64c_dl_texrect_marker(n64c_dl_texrect_w0(part[index]), n64c_dl_texrect_w1(index, part[index])));
}

int main(void) {
    N64cDlTexRect rect = {.texture = 0x123456, .left = 400, .top = 320, .right = 464, .bottom = 352, .s = -32, .t = 64,
                          .dsdx = 1024, .dtdy = 256, .rgba = 0xc8a028ffu, .flags = N64C_DL_TEXRECT_FILTER_LINEAR};
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    n64c_dl_texrect_pack(&rect, part);

    /* A list that calls another: a colour and a fill, a call whose list holds a guest command and a textured rectangle,
     * and a draw after the call returns. */
    uintptr_t sub[16], root[16];
    memset(sub, 0, sizeof sub);
    memset(root, 0, sizeof root);
    put(sub, 0, (uintptr_t)0xE7000000u, 0); /* G_RDPPIPESYNC: a guest command */
    for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i)
        put_texrect_part(sub, 1 + i, part, i);
    put(sub, 5, (uintptr_t)0xFC000000u, 0x1234); /* G_SETCOMBINE: another guest command */
    put(sub, 6, (uintptr_t)OP_ENDDL << 24, 0);
    put_color(root, 0, 200, 100, 50, 128);
    put_rect(root, 1, 10, 20, 30, 40);
    put(root, 2, (uintptr_t)OP_DL << 24, (uintptr_t)sub);
    put_draw(root, 3, 0xABCDE12345ull);
    put(root, 4, (uintptr_t)OP_ENDDL << 24, 0);
    N64cList list;
    memset(&list, 0, sizeof list);
    check(n64c_native_list_walk(root, &list), "the list walks");
    check(list.count == 3, "a fill, a textured rectangle and a draw are kept");
    if (list.count == 3) {
        check(list.items[0].kind == N64C_LIST_FILL && list.items[0].r == 200 && list.items[0].g == 100 &&
                  list.items[0].b == 50 && list.items[0].a == 128 && list.items[0].left == 10 && list.items[0].top == 20 &&
                  list.items[0].right == 30 && list.items[0].bottom == 40,
              "the fill takes its colour and its edges");
        check(list.items[1].kind == N64C_LIST_TEXRECT && list.items[1].rect.texture == 0x123456 &&
                  list.items[1].rect.left == 400 && list.items[1].rect.bottom == 352 && list.items[1].rect.s == -32 &&
                  list.items[1].rect.dsdx == 1024 && list.items[1].rect.dtdy == 256 && list.items[1].rect.rgba == 0xc8a028ffu &&
                  list.items[1].rect.flags == N64C_DL_TEXRECT_FILTER_LINEAR,
              "the textured rectangle is the packet that was packed");
        check(list.items[2].kind == N64C_LIST_DRAW && list.items[2].draw == 0xABCDE12345ull,
              "a draw keeps its 44 bit id, after the call returned");
    }
    check(list.foreign == 2 && list.malformed == 0 && list.tags == 3, "two guest commands are counted and no tag is malformed");
    n64c_native_list_free(&list);
    check(list.items == NULL && list.count == 0, "free leaves the list empty");

    /* A branch does not return: the draw after it is never read. A second fill reuses the colour of the first. */
    uintptr_t branched[8], target[12];
    memset(branched, 0, sizeof branched);
    memset(target, 0, sizeof target);
    put_color(target, 0, 1, 2, 3, 4);
    put_rect(target, 1, 1, 1, 2, 2);
    put_rect(target, 2, 3, 3, 4, 4); /* no colour of its own: dropped, as the interpreter drops it */
    put_color(target, 3, 5, 6, 7, 8);
    put_rect(target, 4, 5, 5, 6, 6);
    put(target, 5, (uintptr_t)OP_ENDDL << 24, 0);
    put(branched, 0, (uintptr_t)OP_DL << 24 | 1u << 16, (uintptr_t)target);
    put_draw(branched, 1, 9);
    put(branched, 2, (uintptr_t)OP_ENDDL << 24, 0);
    memset(&list, 0, sizeof list);
    check(n64c_native_list_walk(branched, &list) && list.count == 2 && list.items[0].r == 1 && list.items[1].r == 5 &&
              list.items[1].left == 5 && list.malformed == 1,
          "a branch does not return and a colour serves one rectangle");
    n64c_native_list_free(&list);

    /* A rectangle with no colour before it, a part out of order, and a packet cut short make no item. */
    uintptr_t bad[16];
    memset(bad, 0, sizeof bad);
    put_rect(bad, 0, 5, 5, 6, 6);
    put_texrect_part(bad, 1, part, 2);
    put_texrect_part(bad, 2, part, 0);
    put_texrect_part(bad, 3, part, 1);
    put_draw(bad, 4, 7);
    put(bad, 5, (uintptr_t)OP_ENDDL << 24, 0);
    memset(&list, 0, sizeof list);
    check(n64c_native_list_walk(bad, &list) && list.count == 1 && list.items[0].kind == N64C_LIST_DRAW && list.malformed >= 2,
          "tags that make no whole item are counted and dropped");
    n64c_native_list_free(&list);

    /* No list, and a list with nothing for the native renderer. */
    memset(&list, 0, sizeof list);
    check(n64c_native_list_walk(NULL, &list) && list.count == 0, "no list is an empty walk");
    check(!n64c_native_list_walk(root, NULL), "no destination is refused");
    uintptr_t plain[4];
    memset(plain, 0, sizeof plain);
    put(plain, 0, (uintptr_t)0xFB000000u, 0);
    put(plain, 1, (uintptr_t)OP_ENDDL << 24, 0);
    check(n64c_native_list_walk(plain, &list) && list.count == 0 && list.foreign == 1, "a guest only list keeps nothing");
    n64c_native_list_free(&list);

    /* A long list grows the items and the call stack with no fixed count. */
    enum { CALLS = 5000, DRAWS = 20000 };
    uintptr_t *deep = calloc((size_t)CALLS * 3 * 2, sizeof *deep);
    uintptr_t *wide = calloc((size_t)(DRAWS + 1) * 2, sizeof *wide);
    check(deep != NULL && wide != NULL, "memory for the long lists");
    if (deep && wide) {
        for (size_t i = 0; i < DRAWS; ++i)
            put_draw(wide, i, i + 1);
        put(wide, DRAWS, (uintptr_t)OP_ENDDL << 24, 0);
        memset(&list, 0, sizeof list);
        check(n64c_native_list_walk(wide, &list) && list.count == DRAWS && list.items[DRAWS - 1].draw == DRAWS,
              "twenty thousand draws are all kept in order");
        n64c_native_list_free(&list);
        /* Each list calls the next, holds one draw, and ends: the draws come back in the order of the returns, the last
         * list's first, so the walk keeps a call stack as deep as the chain. The last list calls the wide one. */
        for (size_t i = 0; i < CALLS; ++i) {
            uintptr_t *entry = deep + i * 6;
            put(entry, 0, (uintptr_t)OP_DL << 24, i + 1 < CALLS ? (uintptr_t)(deep + (i + 1) * 6) : (uintptr_t)wide);
            put_draw(entry, 1, 100000 + i);
            put(entry, 2, (uintptr_t)OP_ENDDL << 24, 0);
        }
        memset(&list, 0, sizeof list);
        check(n64c_native_list_walk(deep, &list) && list.count == DRAWS + CALLS && list.items[0].draw == 1 &&
                  list.items[DRAWS].draw == 100000 + CALLS - 1 && list.items[DRAWS + CALLS - 1].draw == 100000,
              "a chain of five thousand calls returns through all of them");
        n64c_native_list_free(&list);
    }
    free(deep);
    free(wide);

    /* The placement spans: each item carries the HUD, border, panel and zoom spans it sits in. */
    {
        uintptr_t spans[48];
        memset(spans, 0, sizeof spans);
        size_t at = 0;
        put_color(spans, at++, 1, 2, 3, 255);
        put_rect(spans, at++, 0, 0, 10, 10); /* outside every span */
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_HUD_RIGHT_BEGIN);
        put_color(spans, at++, 1, 2, 3, 255);
        put_rect(spans, at++, 0, 0, 10, 10); /* a HUD element anchored right */
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_HUD_END);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_HUD_PANEL_LEFT_BEGIN);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_PANEL_BEGIN_BASE + 5);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_BORDER_TOP_BEGIN);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_MENU_ZOOM_BEGIN);
        put_color(spans, at++, 1, 2, 3, 255);
        put_rect(spans, at++, 0, 0, 10, 10); /* a panel HUD element, under a top border and a zoom */
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_MENU_ZOOM_END);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_BORDER_END);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_PANEL_END);
        put(spans, at++, N64C_DL_MARKER, N64C_MARK_HUD_END);
        put_color(spans, at++, 1, 2, 3, 255);
        put_rect(spans, at++, 0, 0, 10, 10); /* every span closed again */
        put(spans, at++, (uintptr_t)OP_ENDDL << 24, 0);
        N64cList placed;
        memset(&placed, 0, sizeof placed);
        check(n64c_native_list_walk(spans, &placed) && placed.count == 4, "the span list walks to four fills");
        if (placed.count == 4) {
            check(placed.items[0].place.hud_anchor == N64C_PLACE_NONE && placed.items[0].place.panel_slot == -1 &&
                      placed.items[0].place.border == N64C_PLACE_NONE && !placed.items[0].place.menu_zoom,
                  "an item outside every span has no placement");
            check(placed.items[1].place.hud_anchor == N64C_PLACE_RIGHT && !placed.items[1].place.hud_panel,
                  "a HUD span names its edge");
            check(placed.items[2].place.hud_anchor == N64C_PLACE_LEFT && placed.items[2].place.hud_panel &&
                      placed.items[2].place.panel_slot == 5 && placed.items[2].place.border == N64C_PLACE_TOP &&
                      placed.items[2].place.menu_zoom,
                  "a panel HUD span, the panel slot, the border and the zoom are all carried");
            check(placed.items[3].place.hud_anchor == N64C_PLACE_NONE && placed.items[3].place.panel_slot == -1 &&
                      placed.items[3].place.border == N64C_PLACE_NONE && !placed.items[3].place.menu_zoom &&
                      !placed.items[3].place.hud_panel,
                  "closing the spans clears the placement");
        }
        n64c_native_list_free(&placed);
    }

    /* The game's own span tags (no-ops in its list): a panel with its span and a zoom section with its factor. */
    {
        uintptr_t tagged[32];
        memset(tagged, 0, sizeof tagged);
        size_t at = 0;
        const uint32_t panel_data = 80u * 4u | 400u * 4u << 12; /* left 80, right 400, in quarter pixels */
        put(tagged, at++, n64c_dl_span_w0(N64C_MARK_PANEL_BEGIN_BASE, panel_data),
            n64c_dl_span_w1(N64C_MARK_PANEL_BEGIN_BASE, panel_data));
        put(tagged, at++, n64c_dl_span_w0(N64C_MARK_MENU_ZOOM_BEGIN, 0x1c000u), /* 1.75 in 16.16 */
            n64c_dl_span_w1(N64C_MARK_MENU_ZOOM_BEGIN, 0x1c000u));
        put_color(tagged, at++, 9, 9, 9, 255);
        put_rect(tagged, at++, 1, 2, 3, 4);
        put(tagged, at++, n64c_dl_span_w0(N64C_MARK_MENU_ZOOM_END, 0), n64c_dl_span_w1(N64C_MARK_MENU_ZOOM_END, 0));
        put(tagged, at++, n64c_dl_span_w0(N64C_MARK_PANEL_END, 0), n64c_dl_span_w1(N64C_MARK_PANEL_END, 0));
        put_color(tagged, at++, 9, 9, 9, 255);
        put_rect(tagged, at++, 1, 2, 3, 4);
        put(tagged, at++, (uintptr_t)OP_ENDDL << 24, 0);
        N64cList spans2;
        memset(&spans2, 0, sizeof spans2);
        check(n64c_native_list_walk(tagged, &spans2) && spans2.count == 2 && spans2.foreign == 0,
              "span tags are read and are not guest commands");
        if (spans2.count == 2) {
            const N64cListPlace *in = &spans2.items[0].place, *out = &spans2.items[1].place;
            check(in->panel_known && in->panel_left == 80.0f && in->panel_right == 400.0f,
                  "a panel tag carries the view's span");
            check(in->menu_zoom && in->zoom == 1.75f, "a zoom tag carries its factor");
            check(!out->panel_known && !out->menu_zoom && out->zoom == 0.0f, "closing them clears both");
        }
        n64c_native_list_free(&spans2);
    }

    /* A mid frame depth clear: the game points the colour image at the depth image and fills it, before the first person
     * weapon and between split screen panels. The walker keeps it in order between the draws, once for two fills in a row,
     * and a fill into the real colour image is no depth clear. The fills stay counted as guest commands. */
    {
        enum { SETZIMG = 0xFE, SETCIMG = 0xFF, FILLRECT = 0xF6 };
        uintptr_t zl[32];
        memset(zl, 0, sizeof zl);
        size_t at = 0;
        put(zl, at++, (uintptr_t)SETZIMG << 24, 0x00300000u);
        put(zl, at++, (uintptr_t)SETCIMG << 24 | 319u, 0x00200000u); /* the colour image */
        put(zl, at++, (uintptr_t)FILLRECT << 24, 0);                  /* a colour fill: not a depth clear */
        put_draw(zl, at++, 1);
        put(zl, at++, (uintptr_t)SETCIMG << 24 | 319u, 0x00300000u);  /* the depth image */
        put(zl, at++, (uintptr_t)FILLRECT << 24, 0);
        put(zl, at++, (uintptr_t)FILLRECT << 24, 0);
        put(zl, at++, (uintptr_t)SETCIMG << 24 | 319u, 0x00200000u);
        put_draw(zl, at++, 2);
        put(zl, at++, (uintptr_t)SETCIMG << 24 | 319u, 0x00300000u);
        put(zl, at++, (uintptr_t)FILLRECT << 24, 0);
        put_draw(zl, at++, 3);
        put(zl, at++, (uintptr_t)OP_ENDDL << 24, 0);
        N64cList depth;
        memset(&depth, 0, sizeof depth);
        check(n64c_native_list_walk(zl, &depth), "the depth clear list walks");
        check(depth.count == 5, "three draws and two depth clears are kept");
        if (depth.count == 5) {
            check(depth.items[0].kind == N64C_LIST_DRAW && depth.items[1].kind == N64C_LIST_DEPTH_CLEAR &&
                      depth.items[2].kind == N64C_LIST_DRAW && depth.items[3].kind == N64C_LIST_DEPTH_CLEAR &&
                      depth.items[4].kind == N64C_LIST_DRAW,
                  "each depth clear sits between the draws it separates, two fills in a row make one");
        }
        n64c_native_list_free(&depth);
    }

    if (failures) {
        fprintf(stderr, "native_list: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native_list: tags kept in list order, calls and branches followed, guest commands counted");
    return EXIT_SUCCESS;
}
