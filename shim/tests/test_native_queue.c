/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native submission queue (render/native_queue.h): what a frame keeps and drops, the marker words it hands out, and
 * that a list built with queued items walks to the same native items as the same list with the tags written into it. */
#include "render/native_queue.h"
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

enum { MARKERS_MAX = 64 };

typedef struct {
    N64cDlMarker markers[MARKERS_MAX];
    size_t count;
    uint32_t root_phys;
} Taken;

/* The emit native_host uses: an item lands at the root's physical address plus its offset. */
static void emit(void *user, size_t offset, uintptr_t w0, uintptr_t w1) {
    Taken *t = user;
    if (t->count < MARKERS_MAX)
        t->markers[t->count++] = (N64cDlMarker){t->root_phys + (uint32_t)offset, w0, w1};
}

static void test_frame_keeping(void) {
    static uint8_t a[256], b[256];
    Taken t = {0};
    native_queue_reset();
    native_queue_draw(a + 8, 5);
    check(native_queue_pending() == 0 && native_queue_dropped() == 1, "no open frame drops a submission");
    native_queue_begin(a);
    native_queue_draw(a + 16, 7);
    native_queue_draw(a + 16, 0);
    check(native_queue_pending() == 1, "a draw id of 0 is no draw");
    native_queue_begin(b);
    native_queue_draw(b + 24, 9);
    native_queue_draw(a + 8, 11); /* before the open root: dropped */
    check(native_queue_dropped() == 2, "an address before the open root is dropped");
    check(native_queue_take(a, emit, &t) == 1 && t.count == 1, "a frame built ahead keeps its own items");
    check(t.markers[0].phys == 16 && t.markers[0].w0 == N64C_DL_MARKER &&
              t.markers[0].w1 == (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(7), n64c_dl_draw_w1(7)),
          "a draw is the marker the translation makes of its tag");
    check(native_queue_take(a, emit, &t) == 0, "a take forgets what it took");
    native_queue_begin(b);
    check(native_queue_take(b, emit, &t) == 0, "opening a root again drops what no take took");
    native_queue_build_tick(0x1234A);
    uint32_t tick = 0;
    check(!native_queue_take_build_tick(a, &tick), "the tick belongs to the open root");
    check(native_queue_take_build_tick(b, &tick) && tick == 0x234A, "the tick keeps its low 16 bits");
    check(!native_queue_take_build_tick(b, &tick), "a tick is taken once");
    native_queue_reset();
}

static uint8_t ram[1 << 14];
static uint32_t at;
static void put32(uint32_t addr, uint32_t v) { memcpy(ram + addr, &v, 4); }
static void cmd(uint32_t w0, uint32_t w1) {
    put32(at, w0);
    put32(at + 4, w1);
    at += 8;
}

enum { ROOT = 0x1000 };

/* The guest commands of the list, with a native fill, draw, texture rectangle, span and weapon bounds between them. With
 * tags set they are written into the list as the game wrote them before. Without, they are queued at the same cursor. */
static void build(bool tags, const uint64_t part[N64C_DL_TEXRECT_PARTS]) {
    memset(ram, 0, sizeof ram);
    at = ROOT;
    native_queue_begin(ram + ROOT);
    cmd(0xE7000000u, 0); /* pipe sync */
    if (tags) {
        cmd(n64c_dl_fill_color_w0(10, 20, 30), n64c_dl_fill_color_w1(255));
        cmd(n64c_dl_fill_rect_w0(1, 2), n64c_dl_fill_rect_w1(300, 200));
    } else {
        native_queue_fill(ram + at, 10, 20, 30, 255, 1, 2, 300, 200);
    }
    cmd(0xE7000000u, 0);
    if (tags)
        cmd(n64c_dl_span_w0(N64C_MARK_HUD_LEFT_BEGIN, 0), n64c_dl_span_w1(N64C_MARK_HUD_LEFT_BEGIN, 0));
    else
        native_queue_span(ram + at, N64C_MARK_HUD_LEFT_BEGIN, 0);
    if (tags)
        cmd(n64c_dl_draw_w0(42), n64c_dl_draw_w1(42));
    else
        native_queue_draw(ram + at, 42);
    cmd(0xE7000000u, 0);
    if (tags) {
        for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i)
            cmd(n64c_dl_texrect_w0(part[i]), n64c_dl_texrect_w1(i, part[i]));
    } else {
        native_queue_texrect(ram + at, part);
    }
    cmd(0xFE000000u, 0x80003000u); /* the depth image */
    if (tags) {
        cmd(0xFF100000u | (320 - 1), 0x80003000u); /* the colour image on the depth image, then a fill: a depth clear */
        cmd(0xF6000000u, 0);
    } else {
        native_queue_depth_clear(ram + at);
    }
    if (tags)
        cmd(0, N64C_DL_TAG_WEAPON_BEGIN);
    else
        native_queue_weapon(ram + at, true);
    cmd(0xE7000000u, 0);
    if (tags)
        cmd(0, N64C_DL_TAG_WEAPON_END);
    else
        native_queue_weapon(ram + at, false);
    cmd(0xDF000000u, 0);
}

static bool walk(bool tags, const uint64_t part[N64C_DL_TEXRECT_PARTS], N64cList *out, N64cDlArena *arena) {
    build(tags, part);
    Taken t = {.root_phys = ROOT};
    (void)native_queue_take(ram + ROOT, emit, &t);
    const N64cGfxMem mem = {ram, sizeof ram - 1, 0};
    const N64cDlHooks hooks = {.markers = t.markers, .marker_count = t.count};
    N64cDlStats stats;
    const uintptr_t *root = n64c_dl_translate(&mem, 0x80000000u + ROOT, arena, &stats, tags ? NULL : &hooks);
    return root && n64c_native_list_walk(root, out);
}

static void test_queue_walks_like_tags(void) {
    N64cDlTexRect rect = {.texture = 3, .left = 4, .top = 8, .right = 400, .bottom = 300, .s = 0, .t = 0,
                          .dsdx = 1024, .dtdy = 1024, .rgba = 0x11223344u, .flags = N64C_DL_TEXRECT_FILTER_LINEAR};
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    n64c_dl_texrect_pack(&rect, part);
    N64cList tagged = {0}, queued = {0};
    N64cDlArena tag_arena = {0}, queue_arena = {0};
    native_queue_reset();
    check(walk(true, part, &tagged, &tag_arena), "the tagged list walks");
    check(walk(false, part, &queued, &queue_arena), "the queued list walks");
    check(tagged.count == 4 && queued.count == tagged.count, "fill, draw, rectangle and depth clear each make one item");
    for (size_t i = 0; i < tagged.count && i < queued.count; ++i) {
        const N64cListItem *x = &tagged.items[i], *y = &queued.items[i];
        check(x->kind == y->kind && x->draw == y->draw && x->r == y->r && x->g == y->g && x->b == y->b && x->a == y->a &&
                  x->left == y->left && x->top == y->top && x->right == y->right && x->bottom == y->bottom &&
                  memcmp(&x->rect, &y->rect, sizeof x->rect) == 0 && memcmp(&x->place, &y->place, sizeof x->place) == 0,
              "a queued item is the item its tag made, in the same place");
    }
    check(queued.count == 4 && queued.items[0].kind == N64C_LIST_FILL && queued.items[1].kind == N64C_LIST_DRAW &&
              queued.items[2].kind == N64C_LIST_TEXRECT,
          "the items keep the order of the list");
    check(queued.malformed == 0 && tagged.malformed == 0, "no part is out of order");
    n64c_native_list_free(&tagged);
    n64c_native_list_free(&queued);
    n64c_dl_arena_free(&tag_arena);
    n64c_dl_arena_free(&queue_arena);
    native_queue_reset();
}

int main(void) {
    test_frame_keeping();
    test_queue_walks_like_tags();
    if (failures)
        return 1;
    puts("native queue: ok");
    return 0;
}
