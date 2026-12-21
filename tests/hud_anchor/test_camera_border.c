/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge blacks a view's border with eight fill rectangles. The widescreen
 * renderer moves the left and right ones out to the target edges when they lie on a native side edge. It used to find
 * them by their width (a fill on a side edge at most 4 pixels wide). Now the game declares them: this runs the real
 * Camera_DrawViewportBorder against a model of the border spans and checks that exactly the four side rectangles are
 * declared, two left and two right, each span holding exactly one fill, whatever their width. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/DISPLAY.H"
#include "CAMERA/CAMERA.H"
#include "ui/hud.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

#define LIST_BASE 0x80100000u
#define LIST_COMMANDS 64
static Gfx list[LIST_COMMANDS];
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

/* The model of the border spans: each records the side declared and the commands written inside it. */
enum { MAX_SPANS = 16 };
static struct { int side; const Gfx *begin, *end; } spans[MAX_SPANS];
static int span_count;
static int open_span = -1;
void n64c_native_border_begin(int side, const void *root, const void *cursor) {
    assert(open_span < 0 && span_count < MAX_SPANS);
    assert(root == (const void *)list);
    spans[span_count].side = side;
    spans[span_count].begin = cursor;
    open_span = span_count++;
}
void n64c_native_border_end(const void *cursor) {
    assert(open_span >= 0);
    spans[open_span].end = cursor;
    open_span = -1;
}
/* No native reader runs here, so the game writes no span tags beside the model's spans. */
_Bool n64c_native_spans_wanted(void) { return 0; }
_Bool n64c_native_ui_active(void) { return 0; }
_Bool n64c_native_ui_part(const char *name) { (void)name; return 0; }
int native_span_panel_skipped(void) { return 0; }
_Bool n64c_native_fill_wanted(int left, int top, int right, int bottom) { (void)left; (void)top; (void)right; (void)bottom; return 0; }
/* The native submission queue (render/native_queue.h) has no reader here either. */
void native_queue_span(const void *at, unsigned int kind, unsigned int data) { (void)at; (void)kind; (void)data; }
void native_queue_fill(const void *at, unsigned int r, unsigned int g, unsigned int b, unsigned int a, unsigned int left,
                            unsigned int top, unsigned int right, unsigned int bottom) {
    (void)at; (void)r; (void)g; (void)b; (void)a; (void)left; (void)top; (void)right; (void)bottom;
}
void native_queue_weapon(const void *at, _Bool begin) { (void)at; (void)begin; }
void native_view_projection(const void *record) { (void)record; }

/* The view capture of the gbi.h macros (render/native_model.h), modelled: each call keeps the record it was handed. */
static const void *captured_matrix, *captured_viewport;
static int matrix_calls, viewport_calls;
void native_gbi_matrix(const void *record, unsigned int param) { (void)param; captured_matrix = record; matrix_calls++; }
void native_gbi_viewport(const void *record) { captured_viewport = record; viewport_calls++; }

/* A matrix or viewport command that names a segment address (an expanded model's list names segment 1 for its matrices)
 * is list data: the capture never reads it. One that names memory reports that memory. */
static void test_capture_skips_segments(void) {
    Gfx *cmd = list + 40;
    matrix_calls = viewport_calls = 0;
    gSPMatrix(cmd, 0x01000240u, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPViewport(cmd + 1, 0x0F000010u);
    assert(matrix_calls == 0 && viewport_calls == 0);
    assert(cmd->words.w1 == 0x01000240u); /* the command itself still names the segment address */
    gSPMatrix(cmd, &list[48], G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPViewport(cmd + 1, &list[56]);
    assert(matrix_calls == 1 && captured_matrix == (const void *)&list[48]);
    assert(viewport_calls == 1 && captured_viewport == (const void *)&list[56]);
    gSPMatrix(cmd, n64c_guest_word(&list[48]), G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    assert(matrix_calls == 2 && captured_matrix == (const void *)&list[48]);
}

static unsigned fill_ulx(const Gfx *g) { return (g->words.w1 >> 14) & 0x3FF; }
static unsigned fill_uly(const Gfx *g) { return (g->words.w1 >> 2) & 0x3FF; }
static unsigned fill_lrx(const Gfx *g) { return (g->words.w0 >> 14) & 0x3FF; }
static unsigned fill_lry(const Gfx *g) { return (g->words.w0 >> 2) & 0x3FF; }

int main(void) {
    /* A 480 wide full screen view at the screen's left edge: x 0, y 0, width 480, height 360 (the fields are named
       viewport[2], viewport[3], viewport[0] and viewport[1] by the cartridge). */
    static RacerViewport racer;
    float *viewport = (float *)&racer;
    int i, filled = 0;
    const Gfx *end;

    memset(list, 0, sizeof list);
    frame.commands = n64c_guest_word(list);
    GUEST_SET(g_currentTaskFrame, &frame);
    GUEST_SET(g_displayListCursor, list);
    (void)viewport;
    ((View *)&racer)->viewport[2] = 0.0f;
    ((View *)&racer)->viewport[3] = 0.0f;
    ((View *)&racer)->viewport[0] = 480.0f;
    ((View *)&racer)->viewport[1] = 360.0f;

    Camera_DrawViewportBorder(&racer);

    assert(open_span < 0);
    /* Two top, two bottom, two left and two right rectangles, each declared on its edge. */
    assert(span_count == 8);
    assert(spans[0].side == HUD_TOP && spans[1].side == HUD_BOTTOM);
    assert(spans[2].side == HUD_LEFT && spans[3].side == HUD_RIGHT);
    assert(spans[4].side == HUD_TOP && spans[5].side == HUD_BOTTOM);
    assert(spans[6].side == HUD_LEFT && spans[7].side == HUD_RIGHT);
    for (i = 0; i < span_count; ++i) {
        const Gfx *at = spans[i].begin;
        /* Each span holds exactly one fill rectangle. */
        assert(spans[i].end == at + 1);
        assert((at->words.w0 >> 24) == G_FILLRECT);
        ++filled;
    }
    assert(filled == 8);
    /* Each border rectangle lies on the declared edge of the view, however wide or tall it is. */
    assert(fill_uly(spans[0].begin) == 0 && fill_lry(spans[1].begin) == 359);
    assert(fill_ulx(spans[2].begin) == 0 && fill_lrx(spans[3].begin) == 479);
    assert(fill_uly(spans[4].begin) == 0 && fill_lry(spans[5].begin) == 359);
    assert(fill_ulx(spans[6].begin) == 0 && fill_lrx(spans[7].begin) == 480);
    /* Both passes are bracketed by RDP setup commands before the first span and between the two groups. */
    end = GUEST_GET(g_displayListCursor, Gfx *);
    assert(end == spans[7].end);
    assert(spans[4].begin > spans[3].end);
    assert(spans[0].begin > list);
    test_capture_skips_segments();
    printf("camera_border: the view border declares all eight edge rectangles, and view capture skips segment addresses\n");
    return 0;
}
