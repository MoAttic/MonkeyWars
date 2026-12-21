/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each visible border fill must carry its own edge placement. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/DISPLAY.H"
#include "CAMERA/CAMERA.H"
#include "ui/hud.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

#define LIST_BASE 0x80100000u
#define LIST_COMMANDS 64
static unsigned long long list[LIST_COMMANDS];
static Frame frame;
N64cGuestPtr g_displayListCursor;
N64cGuestPtr g_currentTaskFrame;

void *guest_pointer(unsigned int word) {
    if (!word) return NULL;
    if (word == LIST_BASE + 0x10000u) return &frame;
    return (char *)list + (word - LIST_BASE);
}
unsigned int n64c_guest_word(const void *host) {
    if (!host) return 0;
    if (host == &frame) return LIST_BASE + 0x10000u;
    return LIST_BASE + (unsigned)((const char *)host - (const char *)list);
}

void Geometry_InvalidateMaterialKeys(void) {}

enum { MAX_SPANS = 4 };
static struct { int side; unsigned left, top, right, bottom; } spans[MAX_SPANS];
static int span_count;
static int open_span = -1;
void R_MarkBorderBegin(int side, const void *root, const void *cursor) {
    assert(open_span < 0 && span_count < MAX_SPANS);
    assert(root == (const void *)list);
    spans[span_count].side = side;
    assert(cursor == (const void *)list);
    open_span = span_count++;
}
void R_MarkBorderEnd(const void *cursor) {
    assert(open_span >= 0);
    assert(cursor == (const void *)list);
    open_span = -1;
}
/* No native reader runs here, so the game writes no span tags beside the model's spans. */
_Bool UI_SpansWanted(void) { return 0; }
_Bool UI_ImagesActive(void) { return 0; }
_Bool UI_ImagesPart(const char *name) { (void)name; return 0; }
int UI_SpanPanelSkipped(void) { return 0; }
void R_QueueSpan(const void *at, unsigned int kind, unsigned int data) { (void)at; (void)kind; (void)data; }
void R_QueueFill(const void *at, unsigned int r, unsigned int g, unsigned int b, unsigned int a, unsigned int left,
                            unsigned int top, unsigned int right, unsigned int bottom) {
    assert(at == (const void *)list && open_span >= 0);
    assert(!r && !g && !b && a == 255);
    assert(!spans[open_span].bottom);
    spans[open_span].left = left;
    spans[open_span].top = top;
    spans[open_span].right = right;
    spans[open_span].bottom = bottom;
}
void R_QueueWeapon(const void *at, _Bool begin) { (void)at; (void)begin; }
void R_CaptureViewProjection(const void *record) { (void)record; }
int main(void) {
    /* A 480 wide full screen view at the screen's left edge: x 0, y 0, width 480, height 360 (the fields are named
       viewport[2], viewport[3], viewport[0] and viewport[1] by the cartridge). */
    static RacerViewport racer;

    memset(list, 0, sizeof list);
    frame.commands = n64c_guest_word(list);
    GUEST_SET(g_currentTaskFrame, &frame);
    GUEST_SET(g_displayListCursor, list);
    ((View *)&racer)->viewport[2] = 0.0f;
    ((View *)&racer)->viewport[3] = 0.0f;
    ((View *)&racer)->viewport[0] = 480.0f;
    ((View *)&racer)->viewport[1] = 360.0f;

    Camera_DrawViewportBorder(&racer);

    assert(open_span < 0);
    assert(span_count == 4);
    assert(spans[0].side == HUD_TOP && spans[1].side == HUD_BOTTOM);
    assert(spans[2].side == HUD_LEFT && spans[3].side == HUD_RIGHT);
    const unsigned expected[][4] = {{0,0,480,1}, {0,359,480,360}, {0,0,1,360}, {479,0,481,360}};
    for (int i = 0; i < span_count; ++i) {
        assert(spans[i].left == expected[i][0] && spans[i].top == expected[i][1]);
        assert(spans[i].right == expected[i][2] && spans[i].bottom == expected[i][3]);
    }
    assert(GUEST_GET(g_displayListCursor, const void *) == (const void *)list);
    return 0;
}
