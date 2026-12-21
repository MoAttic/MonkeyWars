/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native submission queue (renderer/r_queue.h): what a frame keeps and drops, the marker words it hands out, and
 * that a list built with queued items walks to the same native items as the same list with the tags written into it. */
#include "renderer/r_queue.h"
#include "renderer/r_list.h"
#include "renderer/r_translate.h"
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
    R_TranslateMarker markers[MARKERS_MAX];
    size_t count;
    uint32_t root_phys;
} Taken;

/* The emit r_host uses: an item lands at the root's physical address plus its offset. */
static void emit(void *user, size_t offset, uintptr_t w0, uintptr_t w1) {
    Taken *t = user;
    if (t->count < MARKERS_MAX)
        t->markers[t->count++] = (R_TranslateMarker){t->root_phys + (uint32_t)offset, w0, w1};
}

static void test_frame_keeping(void) {
    static uint8_t a[256], b[256];
    Taken t = {0};
    R_QueueReset();
    R_QueueDraw(a + 8, 5);
    check(R_QueuePending() == 0 && R_QueueDropped() == 1, "no open frame drops a submission");
    R_QueueBegin(a);
    R_QueueDraw(a + 16, 7);
    R_QueueDraw(a + 16, 0);
    check(R_QueuePending() == 1, "a draw id of 0 is no draw");
    R_QueueBegin(b);
    R_QueueDraw(b + 24, 9);
    R_QueueDraw(a + 8, 11); /* before the open root: dropped */
    check(R_QueueDropped() == 2, "an address before the open root is dropped");
    check(R_QueueTake(a, emit, &t) == 1 && t.count == 1, "a frame built ahead keeps its own items");
    check(t.markers[0].phys == 16 && t.markers[0].w0 == R_TRANSLATE_MARKER &&
              t.markers[0].w1 == (uintptr_t)R_TagDrawMarker(R_TagDrawW0(7), R_TagDrawW1(7)),
          "a draw is the marker the translation makes of its tag");
    check(R_QueueTake(a, emit, &t) == 0, "a take forgets what it took");
    R_QueueBegin(b);
    check(R_QueueTake(b, emit, &t) == 0, "opening a root again drops what no take took");
    R_QueueFrameTarget(0x4560, 0x1234A);
    uint32_t tick = 0, surface = 0;
    check(!R_QueueTakeFrameTarget(a, &surface, &tick), "the tick belongs to the open root");
    check(R_QueueTakeFrameTarget(b, &surface, &tick) && surface == 0x4560 && tick == 0x234A, "the tick keeps its low 16 bits");
    check(!R_QueueTakeFrameTarget(b, &surface, &tick), "a tick is taken once");
    R_QueueReset();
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
static void build(bool tags, const uint64_t part[R_TAG_TEXRECT_PARTS]) {
    memset(ram, 0, sizeof ram);
    at = ROOT;
    R_QueueBegin(ram + ROOT);
    cmd(0xE7000000u, 0); /* pipe sync */
    if (tags) {
        cmd(R_TagFillColorW0(10, 20, 30), R_TagFillColorW1(255));
        cmd(R_TagFillRectW0(1, 2), R_TagFillRectW1(300, 200));
    } else {
        R_QueueFill(ram + at, 10, 20, 30, 255, 1, 2, 300, 200);
    }
    cmd(0xE7000000u, 0);
    if (tags)
        cmd(R_TagSpanW0(R_MARK_HUD_LEFT_BEGIN, 0), R_TagSpanW1(R_MARK_HUD_LEFT_BEGIN, 0));
    else
        R_QueueSpan(ram + at, R_MARK_HUD_LEFT_BEGIN, 0);
    if (tags)
        cmd(R_TagDrawW0(42), R_TagDrawW1(42));
    else
        R_QueueDraw(ram + at, 42);
    cmd(0xE7000000u, 0);
    if (tags) {
        for (unsigned i = 0; i < R_TAG_TEXRECT_PARTS; ++i)
            cmd(R_TagTexrectW0(part[i]), R_TagTexrectW1(i, part[i]));
    } else {
        R_QueueTexrect(ram + at, part);
    }
    cmd(0xFE000000u, 0x80003000u); /* the depth image */
    if (tags) {
        cmd(0xFF100000u | (320 - 1), 0x80003000u); /* the colour image on the depth image, then a fill: a depth clear */
        cmd(0xF6000000u, 0);
    } else {
        R_QueueDepthClear(ram + at);
    }
    if (tags)
        cmd(0, R_TAG_WEAPON_BEGIN);
    else
        R_QueueWeapon(ram + at, true);
    cmd(0xE7000000u, 0);
    if (tags)
        cmd(0, R_TAG_WEAPON_END);
    else
        R_QueueWeapon(ram + at, false);
    cmd(0xDF000000u, 0);
}

static bool walk(bool tags, const uint64_t part[R_TAG_TEXRECT_PARTS], R_List *out, R_TranslateArena *arena) {
    build(tags, part);
    Taken t = {.root_phys = ROOT};
    (void)R_QueueTake(ram + ROOT, emit, &t);
    const R_GuestMem mem = {ram, sizeof ram - 1, 0};
    const R_TranslateHooks hooks = {.markers = t.markers, .marker_count = t.count};
    R_TranslateStats stats;
    const uintptr_t *root = R_Translate(&mem, 0x80000000u + ROOT, arena, &stats, tags ? NULL : &hooks);
    return root && R_ListWalk(root, out);
}

static void test_queue_walks_like_tags(void) {
    R_TagTexRect rect = {.texture = 3, .left = 4, .top = 8, .right = 400, .bottom = 300, .s = 0, .t = 0,
                          .dsdx = 1024, .dtdy = 1024, .rgba = 0x11223344u, .flags = R_TAG_TEXRECT_FILTER_LINEAR};
    uint64_t part[R_TAG_TEXRECT_PARTS];
    R_TagTexrectPack(&rect, part);
    R_List tagged = {0}, queued = {0};
    R_TranslateArena tag_arena = {0}, queue_arena = {0};
    R_QueueReset();
    check(walk(true, part, &tagged, &tag_arena), "the tagged list walks");
    check(walk(false, part, &queued, &queue_arena), "the queued list walks");
    check(tagged.count == 4 && queued.count == tagged.count, "fill, draw, rectangle and depth clear each make one item");
    for (size_t i = 0; i < tagged.count && i < queued.count; ++i) {
        const R_ListItem *x = &tagged.items[i], *y = &queued.items[i];
        check(x->kind == y->kind && x->draw == y->draw && x->r == y->r && x->g == y->g && x->b == y->b && x->a == y->a &&
                  x->left == y->left && x->top == y->top && x->right == y->right && x->bottom == y->bottom &&
                  memcmp(&x->rect, &y->rect, sizeof x->rect) == 0 && memcmp(&x->place, &y->place, sizeof x->place) == 0,
              "a queued item is the item its tag made, in the same place");
    }
    check(queued.count == 4 && queued.items[0].kind == R_LIST_FILL && queued.items[1].kind == R_LIST_DRAW &&
              queued.items[2].kind == R_LIST_TEXRECT,
          "the items keep the order of the list");
    check(queued.malformed == 0 && tagged.malformed == 0, "no part is out of order");
    R_ListFree(&tagged);
    R_ListFree(&queued);
    R_TranslateArenaFree(&tag_arena);
    R_TranslateArenaFree(&queue_arena);
    R_QueueReset();
}

int main(void) {
    test_frame_keeping();
    test_queue_walks_like_tags();
    unsigned char frame[2];
    R_List scene = {0};
    R_QueueBegin(frame);
    R_QueueUIAnchor(R_PLACE_LEFT, true);
    R_QueueUI(11);
    R_QueueUIAnchor(R_PLACE_NONE, false);
    R_QueueUI(12);
    R_QueueBegin(frame + 1);
    R_QueueUI(13);
    check(R_QueueAppendUI(frame + 1, &scene) && R_QueueAppendUI(frame, &scene) &&
          R_QueueAppendUI(frame, &scene) && scene.count == 3 && scene.items[0].draw == 13 &&
          scene.items[1].draw == 11 && scene.items[2].draw == 12 && scene.items[1].place.hud_panel &&
          scene.items[1].place.hud_anchor == R_PLACE_LEFT && !scene.items[2].place.hud_panel, "each frame appends its UI once in order");
    R_ListFree(&scene);
    R_QueueReset();
    if (failures)
        return 1;
    puts("native queue: ok");
    return 0;
}
