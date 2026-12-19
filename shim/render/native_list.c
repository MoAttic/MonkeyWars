/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_list.h"
#include "gfx/n64c_dl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The F3DEX2 opcodes of the walk. A command's opcode is the top byte of its first word. */
enum { LIST_OP_NOOP = 0x00, LIST_OP_DL = 0xDE, LIST_OP_ENDDL = 0xDF };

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
} WalkState;

static bool take_marker(N64cList *list, WalkState *w, uint64_t marker) {
    N64cListItem item;
    memset(&item, 0, sizeof item);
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
    return true; /* the walker's own markers (menu and weapon spans) draw nothing */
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
    const uintptr_t *at = root;
    bool ok = true;
    /* N64C_NATIVE_FOREIGN_TRACE=1 names, for the first walk and every 300th, how many guest commands of each opcode the
     * walk left to the interpreter and how many of those are the host's own list markers (first word 0xfd000000). */
    static int trace_on = -1;
    static unsigned long walks;
    if (trace_on < 0) {
        const char *env = getenv("N64C_NATIVE_FOREIGN_TRACE");
        trace_on = env && env[0] == '1' ? 1 : 0;
    }
    unsigned long ops[256];
    unsigned long host_markers = 0;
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
            if (!take_marker(out, &w, (uint64_t)w1)) {
                ok = false;
                break;
            }
        } else if (op != LIST_OP_NOOP) {
            out->foreign++;
            ops[op & 0xffu]++;
            if (word0 == 0xfd000000u)
                host_markers++;
        }
        at += 2;
    }
    free((void *)stack);
    if (trace_on == 1 && (walks == 0 || (walks + 1) % 300 == 0)) {
        fprintf(stderr, "native-foreign: walk %lu foreign %zu host markers %lu ops:", walks + 1, out->foreign,
                host_markers);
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
