/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_list.h"
#include "gfx/n64c_dl.h"
#include "native_queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The F3DEX2 opcodes of the walk. A command's opcode is the top byte of its first word. */
enum { LIST_OP_NOOP = 0x00, LIST_OP_DL = 0xDE, LIST_OP_ENDDL = 0xDF, LIST_OP_SETZIMG = 0xFE, LIST_OP_SETCIMG = 0xFF };

/* The F3DEX2 and RDP commands that put pixels on the target: the triangle commands (05 to 07, 0a to 0c), the line, the
 * texture rectangles (e4, e5) and the fill rectangle (f6). Everything else a list holds is state. */
static bool is_raster_op(unsigned op) {
    return (op >= 0x05 && op <= 0x08) || (op >= 0x0a && op <= 0x0c) || op == 0xe4 || op == 0xe5 || op == 0xf6;
}

static bool item_push(N64cList *list, const N64cListItem *item) {
    if (list->count == list->capacity) {
        const size_t grown = list->capacity ? list->capacity * 2 : 64;
        if (grown < list->capacity || grown > SIZE_MAX / sizeof(*list->items))
            return false;
        N64cListItem *items = realloc(list->items, grown * sizeof(*items));
        if (!items)
            return false;
        list->items = items;
        list->capacity = grown;
    }
    list->items[list->count++] = *item;
    return true;
}

/* The state a walk carries across lists: the fill colour set by the latest colour tag and the packet being gathered. */
typedef struct {
    bool have_color;
    uint8_t r, g, b, a;
    uint64_t part[N64C_DL_TEXRECT_PARTS];
    unsigned parts; /* parts of the packet gathered so far, in order from 0 */
    N64cListPlace place; /* the placement spans open now */
    uintptr_t zimg;      /* the operand of the latest G_SETZIMG: the depth image */
    bool cimg_depth;     /* the colour image in force is the depth image, so a fill into it writes depth, not pixels */
} WalkState;

/* A host marker of the list: the payload names the span it opens or closes. The ones that carry placement change the
 * walk's placement state, the rest (world, weapon, menu cover and font) draw nothing and are passed over. */
static void take_span(WalkState *w, uint64_t payload, uint32_t data) {
    N64cListPlace *p = &w->place;
    if (payload >= N64C_MARK_PANEL_BEGIN_BASE && payload < N64C_MARK_PANEL_BEGIN_BASE + N64C_MARK_PANEL_SLOTS) {
        p->panel_slot = (int16_t)(payload - N64C_MARK_PANEL_BEGIN_BASE);
        if (data) { /* the game's own tag names the view's span: left and right in quarter pixels, 12 bits each */
            p->panel_known = true;
            p->panel_left = (float)(data & 0xfffu) / 4.0f;
            p->panel_right = (float)(data >> 12 & 0xfffu) / 4.0f;
        }
        return;
    }
    switch (payload) {
    case N64C_MARK_HUD_LEFT_BEGIN:
    case N64C_MARK_HUD_PANEL_LEFT_BEGIN:
        p->hud_anchor = N64C_PLACE_LEFT;
        p->hud_panel = payload == N64C_MARK_HUD_PANEL_LEFT_BEGIN;
        break;
    case N64C_MARK_HUD_RIGHT_BEGIN:
    case N64C_MARK_HUD_PANEL_RIGHT_BEGIN:
        p->hud_anchor = N64C_PLACE_RIGHT;
        p->hud_panel = payload == N64C_MARK_HUD_PANEL_RIGHT_BEGIN;
        break;
    case N64C_MARK_HUD_TOP_BEGIN:
        p->hud_anchor = N64C_PLACE_TOP;
        p->hud_panel = false;
        break;
    case N64C_MARK_HUD_BOTTOM_BEGIN:
        p->hud_anchor = N64C_PLACE_BOTTOM;
        p->hud_panel = false;
        break;
    case N64C_MARK_HUD_END:
        p->hud_anchor = N64C_PLACE_NONE;
        p->hud_panel = false;
        break;
    case N64C_MARK_BORDER_LEFT_BEGIN: p->border = N64C_PLACE_LEFT; break;
    case N64C_MARK_BORDER_RIGHT_BEGIN: p->border = N64C_PLACE_RIGHT; break;
    case N64C_MARK_BORDER_TOP_BEGIN: p->border = N64C_PLACE_TOP; break;
    case N64C_MARK_BORDER_BOTTOM_BEGIN: p->border = N64C_PLACE_BOTTOM; break;
    case N64C_MARK_BORDER_END: p->border = N64C_PLACE_NONE; break;
    case N64C_MARK_PANEL_END:
        p->panel_slot = -1;
        p->panel_known = false;
        p->panel_left = p->panel_right = 0.0f;
        break;
    case N64C_MARK_BACKDROP_BEGIN:
        p->backdrop = true;
        p->backdrop_top = (float)(data & 0xfffu);
        p->backdrop_bottom = (float)(data >> 12 & 0xfffu);
        break;
    case N64C_MARK_BACKDROP_END:
        p->backdrop = false;
        p->backdrop_top = p->backdrop_bottom = 0.0f;
        break;
    case N64C_MARK_FULL_WIDE_BEGIN: p->full_wide = true; break;
    case N64C_MARK_FULL_WIDE_END: p->full_wide = false; break;
    case N64C_MARK_MENU_ZOOM_BEGIN:
        p->menu_zoom = true;
        p->zoom = (float)data / 65536.0f; /* 16.16 fixed point, 0 when the section names none */
        break;
    case N64C_MARK_MENU_ZOOM_END:
        p->menu_zoom = false;
        p->zoom = 0.0f;
        break;
    default: break;
    }
}

/* The next native draw must not test against the depth the earlier draws wrote: the first person weapon after the world,
 * and each split screen panel after the one before it. A clear that follows the last one with no draw between is the same
 * clear. False when memory ran out. */
static bool push_depth_clear(N64cList *list, const WalkState *w) {
    const N64cListItem clear_item = {.kind = N64C_LIST_DEPTH_CLEAR, .place = w->place};
    if (list->count != 0 && list->items[list->count - 1].kind == clear_item.kind)
        return true;
    return item_push(list, &clear_item);
}

static bool take_marker(N64cList *list, WalkState *w, uint64_t marker) {
    N64cListItem item;
    memset(&item, 0, sizeof item);
    item.place = w->place;
    const unsigned top = (unsigned)(marker >> 61);
    if (top == 6u) { /* the top two bits and not the third: a draw by id (the third makes a texture rectangle part) */
        item.kind = N64C_LIST_DRAW;
        item.draw = n64c_dl_draw_marker_id(marker);
        list->tags++;
        return item_push(list, &item);
    }
    if (n64c_dl_marker_is_texrect(marker)) {
        const unsigned part = n64c_dl_texrect_marker_part(marker);
        if (part != w->parts) { /* the packet's parts come in order: a part out of place starts over or is dropped */
            list->malformed++;
            w->parts = 0;
            if (part != 0)
                return true;
        }
        w->part[part] = n64c_dl_texrect_marker_payload(marker);
        if (++w->parts < N64C_DL_TEXRECT_PARTS)
            return true;
        w->parts = 0;
        item.kind = N64C_LIST_TEXRECT;
        item.rect = n64c_dl_texrect_unpack(w->part);
        list->tags++;
        return item_push(list, &item);
    }
    if (top == 2u) { /* the colour of the next fill: red, green, blue and alpha in the low 32 bits */
        w->have_color = true;
        w->r = (uint8_t)(marker >> 24);
        w->g = (uint8_t)(marker >> 16);
        w->b = (uint8_t)(marker >> 8);
        w->a = (uint8_t)marker;
        return true;
    }
    if (top == 4u) { /* a fill rectangle: left, top, right and bottom, 10 bits each */
        if (!w->have_color) {
            list->malformed++;
            return true;
        }
        /* One colour tag serves one rectangle, as the interpreter takes it: a second rectangle with no colour of
         * its own is dropped there, and here. */
        w->have_color = false;
        item.kind = N64C_LIST_FILL;
        item.r = w->r;
        item.g = w->g;
        item.b = w->b;
        item.a = w->a;
        item.left = (int32_t)(marker >> 30 & 0x3ffu);
        item.top = (int32_t)(marker >> 20 & 0x3ffu);
        item.right = (int32_t)(marker >> 10 & 0x3ffu);
        item.bottom = (int32_t)(marker & 0x3ffu);
        list->tags++;
        return item_push(list, &item);
    }
    if (marker < 0x400u) /* a span marker: the placement ones change the state, the others draw nothing */
        take_span(w, marker, 0);
    return true;
}

bool n64c_native_list_walk(const uintptr_t *root, N64cList *out) {
    if (!out)
        return false;
    if (!root)
        return true;
    /* Lists called with G_DL return to the pair after the call, so the stack holds where each caller resumes. */
    const uintptr_t **stack = NULL;
    size_t depth = 0, stack_capacity = 0;
    WalkState w;
    memset(&w, 0, sizeof w);
    w.place.panel_slot = -1;
    const uintptr_t *at = root;
    bool ok = true;
    /* N64C_NATIVE_FOREIGN_TRACE=1 names, for the first walk and every 300th, how many guest commands of each opcode the
     * walk left to the interpreter, split into the ones that rasterize (triangles, lines, texture and fill rectangles:
     * the pixels the native renderer does not draw) and the state stream around them, and how many are the host's own
     * list markers (first word 0xfd000000). 2 also names the first rasterizing commands, whole. */
    static int trace_on = -1;
    static unsigned long walks;
    if (trace_on < 0) {
        const char *env = getenv("N64C_NATIVE_FOREIGN_TRACE");
        trace_on = env && env[0] >= '1' && env[0] <= '2' ? env[0] - '0' : 0;
    }
    unsigned long ops[256];
    unsigned long host_markers = 0, raster = 0, raster_named = 0, depth_fills = 0;
    const bool print_now = trace_on != 0 && (walks == 0 || (walks + 1) % 300 == 0);
    memset(ops, 0, sizeof ops);
    for (;;) {
        const uintptr_t w0 = at[0], w1 = at[1];
        const uint32_t word0 = (uint32_t)w0;
        const unsigned op = word0 >> 24;
        if (op == LIST_OP_ENDDL) {
            if (depth == 0)
                break;
            at = stack[--depth];
            continue;
        }
        if (op == LIST_OP_DL) {
            const uintptr_t *callee = (const uintptr_t *)w1;
            const bool branch = (word0 >> 16 & 0xffu) != 0; /* a branch does not return */
            if (!callee) {
                at += 2;
                continue;
            }
            if (!branch) {
                if (depth == stack_capacity) {
                    const size_t grown = stack_capacity ? stack_capacity * 2 : 16;
                    if (grown > SIZE_MAX / sizeof(*stack)) {
                        ok = false;
                        break;
                    }
                    const uintptr_t **bigger = realloc((void *)stack, grown * sizeof(*stack));
                    if (!bigger) {
                        ok = false;
                        break;
                    }
                    stack = bigger;
                    stack_capacity = grown;
                }
                stack[depth++] = at + 2;
            }
            at = callee;
            continue;
        }
        if (w0 == (uintptr_t)N64C_DL_MARKER) {
            /* the game's depth clear, queued natively (native_queue_depth_clear), or a marker of the walk */
            if (w1 == (uintptr_t)NATIVE_QUEUE_DEPTH_CLEAR_MARK ? !push_depth_clear(out, &w)
                                                               : !take_marker(out, &w, (uint64_t)w1)) {
                ok = false;
                break;
            }
        } else if (op == LIST_OP_NOOP) {
            /* The game's own placement span (n64c_dl_tags.h): the interpreter skips the no-op, the walker keeps it. */
            if (sizeof(uintptr_t) >= 8 && n64c_dl_is_span((uint32_t)w1)) {
                const uint64_t span = n64c_dl_span_decode(word0, (uint32_t)w1);
                take_span(&w, n64c_dl_span_kind(span), n64c_dl_span_data(span));
            }
        } else {
            out->foreign++;
            ops[op & 0xffu]++;
            if (word0 == 0xfd000000u)
                host_markers++;
            if (op == LIST_OP_SETZIMG) {
                w.zimg = w1;
            } else if (op == LIST_OP_SETCIMG) {
                /* The colour image the next fills are laid out on: its width is word 0's low 12 bits + 1. The game
                 * points the colour image at the depth image to clear depth, and a fill into it writes no pixel. */
                w.cimg_depth = w.zimg != 0 && w1 == w.zimg;
                if (!w.cimg_depth)
                    w.place.image_width = (uint16_t)((word0 & 0xfffu) + 1u);
            } else if (op == 0xf6 && w.cimg_depth) {
                ++depth_fills; /* a depth clear: state to the pixels, counted apart */
                if (!push_depth_clear(out, &w)) {
                    ok = false;
                    break;
                }
            } else if (is_raster_op(op)) {
                raster++;
                if (print_now && trace_on == 2 && raster_named < 12) {
                    raster_named++;
                    fprintf(stderr, "native-foreign: raster %02x %08x %08x\n", op, word0, (uint32_t)w1);
                }
            }
        }
        at += 2;
    }
    free((void *)stack);
    if (print_now) {
        fprintf(stderr, "native-foreign: walk %lu foreign %zu rasterizing %lu state %zu (depth fills %lu) host markers %lu ops:",
                walks + 1, out->foreign, raster, (size_t)(out->foreign - raster), depth_fills, host_markers);
        for (unsigned i = 0; i < 256; ++i)
            if (ops[i])
                fprintf(stderr, " %02x=%lu", i, ops[i]);
        fprintf(stderr, "\n");
    }
    walks++;
    return ok;
}

void n64c_native_list_free(N64cList *list) {
    if (!list)
        return;
    free(list->items);
    memset(list, 0, sizeof *list);
}
