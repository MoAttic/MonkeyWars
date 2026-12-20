/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_OPTIONS_ROWS_H
#define NATIVE_OPTIONS_ROWS_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/n64c_textmeasure.h"
#include "../game/include/PORT/NATIVE_OPTIONS.H"
extern s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length);

/* Every archive widget begins with this header. Coordinates are relative to the parent. */
typedef struct OptNode OptNode;
#if __SIZEOF_POINTER__ > 4 && !defined(N64C_OPT_HOST_PTRS)
#define OPT_GUEST_PTRS 1
extern void *n64c_guest_pointer(u32 word);
extern u32 n64c_guest_pin(void *host);
typedef u32 OptNodePtr;
typedef u32 OptTextPtr;
typedef u32 OptVoidPtr;
static inline OptNode *opt_node_get(OptNodePtr word) { return (OptNode *)n64c_guest_pointer(word); }
static inline OptNodePtr opt_node_set(const OptNode *ptr) { return n64c_guest_pin((void *)(uintptr_t)ptr); }
static inline const u8 *opt_text_get(OptTextPtr word) { return (const u8 *)n64c_guest_pointer(word); }
static inline OptTextPtr opt_text_set(const void *ptr) { return n64c_guest_pin((void *)(uintptr_t)ptr); }
#else
#define OPT_GUEST_PTRS 0
typedef OptNode *OptNodePtr;
typedef const u8 *OptTextPtr;
typedef void *OptVoidPtr;
static inline OptNode *opt_node_get(OptNodePtr ptr) { return ptr; }
static inline OptNodePtr opt_node_set(const OptNode *ptr) { return (OptNode *)(uintptr_t)ptr; }
static inline const u8 *opt_text_get(OptTextPtr ptr) { return ptr; }
static inline OptTextPtr opt_text_set(const void *ptr) { return (const u8 *)ptr; }
#endif
struct OptNode {
    OptNodePtr parent, next, child;
    s16 id;
    u16 kind;
    u8 alpha, pad11;
    u16 flags;
    s16 x, y, w, h;
    s16 offset_x, offset_y;
    float scale_x, scale_y;
    u32 reserved;
};
typedef struct { OptNode node; s32 image; } OptImage;
typedef struct {
    OptNode node;
    u8 font, style, focus_font, focus_style, off_font, off_style, align, pad33;
    s32 string_id;
    OptTextPtr text;
} OptText;
typedef struct { OptNode node; OptVoidPtr looks[3]; } OptChoice;
static inline OptNode *opt_choice_look_get(const OptChoice *choice, int index)
{
#if OPT_GUEST_PTRS
    return (OptNode *)n64c_guest_pointer(choice->looks[index]);
#else
    return (OptNode *)choice->looks[index];
#endif
}
static inline OptNode *opt_parent(const OptNode *node) { return opt_node_get(node->parent); }
static inline OptNode *opt_next(const OptNode *node) { return opt_node_get(node->next); }
static inline OptNode *opt_child(const OptNode *node) { return opt_node_get(node->child); }
static inline void opt_set_parent(OptNode *node, const OptNode *parent) { node->parent = opt_node_set(parent); }
static inline void opt_set_next(OptNode *node, const OptNode *next) { node->next = opt_node_set(next); }
static inline void opt_set_child(OptNode *node, const OptNode *child) { node->child = opt_node_set(child); }
static inline void opt_set_text(OptText *caption, const void *text) { caption->text = opt_text_set(text); }
enum { KIND_GROUP = 1, KIND_ROOT = 2, KIND_IMAGE = 3, KIND_TEXT = 4, KIND_GRADIENT = 6, KIND_CHOICE = 8, KIND_ELEMENT = 9 };
/* The game's button class (SmpButton_RegisterButtonClass). SmpButton_WrapButtonWidget gives a row's id to a record of
 * this kind whose one child is the row, so a row found by id after the game wrapped it is that record. */
enum { KIND_BUTTON = 2913 };
enum { NODE_VISIBLE = 0x08, NODE_LINKED = 0x10, NODE_DISABLED = 0x100, NODE_OVERLAY = 0x1000, NODE_SLIDER_TEXT = 0x2000 };
enum { ALIGN_MASK = 3, ALIGN_CENTRE = 1, ALIGN_RIGHT = 2, OPT_SLIDER_FONT = 1 };
enum {
    OPT_PANEL_PADDING = 8,
    OPT_MIN_PANEL_PADDING = 4,
    OPT_PANEL_VERTICAL_MARGIN = 22,
    OPT_ROW_SLOT = 12, /* archive page 4 button/list template height (ids 87, 81) */
    OPT_ROW_GAP = 3,
    OPT_STRIPE_HEIGHT = 8,
    OPT_EXTRA_STRIPES = 16
};
static const char options_back_caption[] = "GO BACK";
/* GO BACK while the settings differ from the saved ones (the Options session of n64c_menu.h). */
static const char options_back_dirty_caption[] = "GO BACK*";

/* Size panel height (and extend its background gradients + scanline stripes) to fit content with padding.
 * Background gradients are matched by identity: the anonymous backdrop (id -1) and the screen's fade_id. */
static inline void options_fit_panel_pad_bg(OptNode *panel, OptNode *pattern, OptImage *stripes, int content,
                                            int padding, int fade_id)
{
    if (pattern) {
        const int required = content + 2 * padding;
        const int height = required > panel->h ?
            (required + OPT_STRIPE_HEIGHT - 1) / OPT_STRIPE_HEIGHT * OPT_STRIPE_HEIGHT : panel->h;
        OptNode *panel_parent = opt_parent(panel);
        if (height > panel_parent->h) abort();
        panel->y = (s16)((panel_parent->h - height) / 2);
        panel->h = pattern->h = (s16)height;
        /* A panel with a scanline pattern is the page's floating box. The tag names it whatever the menus are: the
         * Main Menu is laid out while the Title still owns the screen, where Enhanced Menus read as off. The group
         * draws the shadow only while Enhanced Menus are on, and the cartridge never reads the bit. */
        panel->flags |= WIDGET_FLAG_PANEL_SHADOW;
        for (OptNode *child = opt_child(panel); child; child = opt_next(child)) {
            if (child->kind == KIND_GRADIENT && (child->id == -1 || (fade_id >= 0 && child->id == fade_id))) {
                child->h = child->y == 0 ? panel->h : (s16)(panel->h - 2 * child->y);
            }
        }

        /* The archive image list ends where the panel used to end. Reuse it and extend by whole stripes. */
        OptNodePtr *tail = &pattern->child;
        const OptImage *last = NULL;
        size_t used = 0; /* stripes of an earlier call are already in the list: the next ones follow them */
        while (opt_node_get(*tail) && opt_node_get(*tail)->kind == KIND_IMAGE && opt_node_get(*tail)->y < height) {
            OptNode *cur = opt_node_get(*tail);
            last = (const OptImage *)(void *)cur;
            tail = &cur->next;
            if (stripes && (uintptr_t)cur >= (uintptr_t)stripes &&
                (uintptr_t)cur < (uintptr_t)(stripes + OPT_EXTRA_STRIPES)) ++used;
        }
        if (!last) abort();
        OptNode *rest = opt_node_get(*tail);
        for (OptNode *node = rest; node && node->kind == KIND_IMAGE; node = opt_next(node))
            node->flags &= (u16)~NODE_VISIBLE;
        for (int y = last->node.y + OPT_STRIPE_HEIGHT; y < height; y += OPT_STRIPE_HEIGHT) {
            if (used == OPT_EXTRA_STRIPES) abort();
            OptImage *stripe = &stripes[used++];
            *stripe = *last;
            stripe->node.y = (s16)y;
            opt_set_next(&stripe->node, rest);
            *tail = opt_node_set(&stripe->node);
            tail = &stripe->node.next;
        }
    }
    if (content > panel->h) abort();
}

static inline void options_fit_panel_pad(OptNode *panel, OptNode *pattern, OptImage *stripes, int content, int padding)
{
    options_fit_panel_pad_bg(panel, pattern, stripes, content, padding, -1);
}

static inline void options_fit_panel(OptNode *panel, OptNode *pattern, OptImage *stripes, int content)
{
    options_fit_panel_pad_bg(panel, pattern, stripes, content, OPT_PANEL_PADDING, -1);
}

/* One slot per visible row, including standalone text. Center shorter nodes in each slot. */
static inline void options_layout_slots_pad_bg(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                               OptNode *const *rows, size_t count, int slot, int gap, int padding,
                                               int fade_id)
{
    for (size_t i = 0; i < count; ++i)
        if (rows[i]->h > slot) slot = rows[i]->h;
    const int content = (int)count * (slot + gap) - gap;
    options_fit_panel_pad_bg(panel, pattern, stripes, content, padding, fade_id);
    const int top = (panel->h - content) / 2;
    for (size_t i = 0; i < count; ++i)
        rows[i]->y = (s16)(top + (int)i * (slot + gap) + (slot - rows[i]->h) / 2);
}

static inline void options_layout_slots_pad(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                            OptNode *const *rows, size_t count, int slot, int gap, int padding)
{
    options_layout_slots_pad_bg(panel, pattern, stripes, rows, count, slot, gap, padding, -1);
}

static inline void options_layout_slots_gap(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                            OptNode *const *rows, size_t count, int slot, int gap)
{
    options_layout_slots_pad_bg(panel, pattern, stripes, rows, count, slot, gap, OPT_PANEL_PADDING, -1);
}

static inline void options_layout_slots(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                        OptNode *const *rows, size_t count, int slot)
{
    options_layout_slots_pad_bg(panel, pattern, stripes, rows, count, slot, OPT_ROW_GAP, OPT_PANEL_PADDING, -1);
}

/* Compute vertical padding and row step once from the parent height budget.
 * Never shrinks step below slot (rows never overlap); an over-budget page aborts at build time. */
static inline void options_vertical_budget(int parent_h, size_t total_slots, int slot, int *out_pad, int *out_step)
{
    int pad = OPT_PANEL_PADDING;
    int gap = OPT_ROW_GAP;
    if (parent_h > 0 && total_slots > 1) {
        const int max_h = ((parent_h - 2 * OPT_PANEL_VERTICAL_MARGIN) / OPT_STRIPE_HEIGHT) * OPT_STRIPE_HEIGHT;
        if (max_h > 0) {
            const int rows_h = (int)total_slots * slot;
            const int gaps = (int)(total_slots - 1);
            if (rows_h + gaps * gap + 2 * pad > max_h) {
                if (rows_h + 2 * pad <= max_h) {
                    gap = (max_h - 2 * pad - rows_h) / gaps;
                    if (gap > OPT_ROW_GAP) gap = OPT_ROW_GAP;
                } else {
                    gap = 0;
                    pad = (max_h - rows_h) / 2;
                    if (pad > OPT_PANEL_PADDING) pad = OPT_PANEL_PADDING;
                    if (pad < OPT_MIN_PANEL_PADDING) {
                        const int full_h = (parent_h / OPT_STRIPE_HEIGHT) * OPT_STRIPE_HEIGHT;
                        if (rows_h + 2 * OPT_MIN_PANEL_PADDING > full_h) abort();
                        pad = OPT_MIN_PANEL_PADDING;
                    }
                }
            }
        }
    }
    *out_pad = pad;
    *out_step = slot + gap;
}

/* Pin top_count selectors at top padding, pin bottom_row (GO BACK) at bottom padding,
 * and vertically center the middle option rows cleanly between them. */
static inline void options_layout_pinned_top_bg(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                                OptNode *const *top_rows, size_t top_count,
                                                OptNode *const *middle, size_t mid_count,
                                                OptNode *bottom_row, int slot, size_t min_mid_slots, int fade_id)
{
    for (size_t i = 0; i < top_count; ++i)
        if (top_rows[i]->h > slot) slot = top_rows[i]->h;
    for (size_t i = 0; i < mid_count; ++i)
        if (middle[i]->h > slot) slot = middle[i]->h;
    if (bottom_row && bottom_row->h > slot) slot = bottom_row->h;
    const size_t effective_mid = mid_count > min_mid_slots ? mid_count : min_mid_slots;
    const size_t total_slots = top_count + effective_mid + (bottom_row ? 1u : 0u);
    const OptNode *panel_parent = opt_parent(panel);
    int pad = OPT_PANEL_PADDING, step = slot + OPT_ROW_GAP;
    options_vertical_budget(panel_parent ? panel_parent->h : 0, total_slots, slot, &pad, &step);
    const int total_content = total_slots ? (int)(total_slots - 1) * step + slot : 0;
    options_fit_panel_pad_bg(panel, pattern, stripes, total_content, pad, fade_id);

    int band_top = pad;
    for (size_t i = 0; i < top_count; ++i) {
        top_rows[i]->y = (s16)(band_top + (slot - top_rows[i]->h) / 2);
        band_top += step;
    }
    int band_bottom = panel->h - pad;
    if (bottom_row) {
        const int back_slot_top = panel->h - pad - slot;
        bottom_row->y = (s16)(back_slot_top + (slot - bottom_row->h) / 2);
        band_bottom = back_slot_top - (step - slot);
    }
    if (mid_count > 0) {
        const int mid_content = (int)(mid_count - 1) * step + slot;
        if (band_top + mid_content > band_bottom) abort();
        const int mid_top = band_top + (band_bottom - band_top - mid_content) / 2;
        for (size_t i = 0; i < mid_count; ++i)
            middle[i]->y = (s16)(mid_top + (int)i * step + (slot - middle[i]->h) / 2);
    }
}

static inline void options_layout_pinned_top(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                             OptNode *const *top_rows, size_t top_count,
                                             OptNode *const *middle, size_t mid_count,
                                             OptNode *bottom_row, int slot, size_t min_mid_slots)
{
    options_layout_pinned_top_bg(panel, pattern, stripes, top_rows, top_count, middle, mid_count,
                                 bottom_row, slot, min_mid_slots, -1);
}

static inline void options_layout_pinned_bg(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                            OptNode *top_row, OptNode *const *middle, size_t mid_count,
                                            OptNode *bottom_row, int slot, size_t min_mid_slots, int fade_id)
{
    OptNode *tops[1] = {top_row};
    options_layout_pinned_top_bg(panel, pattern, stripes, tops, top_row ? 1u : 0u,
                                 middle, mid_count, bottom_row, slot, min_mid_slots, fade_id);
}

static inline void options_layout_pinned(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                         OptNode *top_row, OptNode *const *middle, size_t mid_count,
                                         OptNode *bottom_row, int slot, size_t min_mid_slots)
{
    options_layout_pinned_bg(panel, pattern, stripes, top_row, middle, mid_count, bottom_row, slot, min_mid_slots, -1);
}

static inline void options_layout_rows_bg(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                          OptNode *const *rows, size_t count, int fade_id)
{
    options_layout_slots_pad_bg(panel, pattern, stripes, rows, count, 12, OPT_ROW_GAP, OPT_PANEL_PADDING, fade_id);
}

static inline void options_layout_rows(OptNode *panel, OptNode *pattern, OptImage *stripes,
                                       OptNode *const *rows, size_t count)
{
    options_layout_rows_bg(panel, pattern, stripes, rows, count, -1);
}

/* The one place a panel is put in its page. Every page lays out in the cartridge's 4:3 root, whose rock the renderer maps
 * onto the target and extends to its edges at every aspect, so the panel's place in the root is its place on the target
 * at any aspect and needs no aspect of its own: the panel is centred in the root, which is the centre of the target. A
 * pause (compact) page is the same page, drawn in place of the pause tab page it was opened from. */
enum { OPT_PANEL_SCREEN_MARGIN = 8, OPT_MIN_MARGIN = 2, OPT_MIN_GAP = 2 };

static inline int options_panel_max_width(int root_w)
{
    return root_w - 2 * OPT_PANEL_SCREEN_MARGIN;
}

static inline int options_panel_x(int root_w, int panel_w)
{
    return (root_w - panel_w) / 2;
}

static inline void options_set_back_caption(OptText *caption, s16 width)
{
    opt_set_text(caption, options_back_caption);
    caption->node.offset_x = 0;
    caption->node.x = 0;
    caption->node.w = width;
    caption->node.scale_x = 1.0f;
    caption->align = (u8)((caption->align & ~ALIGN_MASK) | ALIGN_CENTRE);
}

/* Show GO BACK or GO BACK* without shifting "GO BACK" left when the asterisk toggles.
 * Expanding the centred text box width by (dirty_w - clean_w) leaves n64c_text_left at the exact same pixel. */
static inline void options_show_back_caption(OptText *caption, s16 button_w, int dirty)
{
    const char *text = dirty ? options_back_dirty_caption : options_back_caption;
    int dirty_pad = 0;
    const s8 base_font = (s8)caption->font;
    if (dirty && base_font >= 0) {
        const int clean_w = Node_MeasureTextPrefix(base_font, (u8 *)options_back_caption,
                                                   (s32)strlen(options_back_caption));
        const int dirty_w = Node_MeasureTextPrefix(base_font, (u8 *)options_back_dirty_caption,
                                                   (s32)strlen(options_back_dirty_caption));
        if (dirty_w > clean_w) dirty_pad = dirty_w - clean_w;
    }
    int needed = button_w;
    const s8 fonts[] = {(s8)caption->font, (s8)caption->focus_font, (s8)caption->off_font};
    for (size_t i = 0; i < sizeof fonts / sizeof *fonts; ++i) {
        if (fonts[i] < 0) continue;
        const int measured = Node_MeasureTextPrefix(fonts[i], (u8 *)text, (s32)strlen(text));
        if (measured + 2 > needed) needed = measured + 2;
    }
    options_set_back_caption(caption, (s16)(needed > button_w ? needed : button_w + dirty_pad));
    opt_set_text(caption, text);
    if (needed > button_w) {
        caption->node.x = (s16)((button_w - needed) / 2);
        caption->node.scale_x = (float)(button_w - 2) / (float)needed;
    }
}

typedef struct {
    int label_x;
    int label_w;
    int value_x;
    int value_w;
} OptColumnLayout;

/* Justify a two column label and value row inside [margin, panel_w - margin - 1]: label left, value right. */
static inline OptColumnLayout options_justify_columns(int panel_w, int max_label, int max_value, int gap, int margin)
{
    OptColumnLayout layout;
    int label_w = max_label > 0 ? max_label : (panel_w - 2 * margin - gap) / 2;
    if (max_label > 0 && max_label + gap + max_value + 2 * margin > panel_w) {
        /* The block is wider than the panel can be. Tighten the margin and the gap first, then take what is still
         * missing from the label column: the caller squeezes the captions wider than it. The label column never
         * falls below a third of the usable width, so a long value is squeezed by its caller instead of crushing it. */
        if (margin > OPT_MIN_MARGIN) margin = OPT_MIN_MARGIN;
        if (gap > OPT_MIN_GAP) gap = OPT_MIN_GAP;
        const int usable = panel_w - 2 * margin;
        const int room = usable - gap - max_value;
        int floor_w = usable / 3;
        if (floor_w > max_label) floor_w = max_label;
        if (room < label_w) label_w = room > floor_w ? room : floor_w;
        if (label_w < 1) label_w = 1;
    }
    layout.label_x = margin;
    layout.label_w = label_w;
    layout.value_x = layout.label_x + layout.label_w + gap;
    /* The value column ends at the panel's right margin, never past it. A value wider than the column is squeezed by
     * the caller to fit. */
    layout.value_w = panel_w - margin - layout.value_x;
    if (layout.value_w < 1) layout.value_w = 1;
    return layout;
}

/* The port's node ids for the two arrowheads of a selector row. The archive gives its arrowheads no id, so the port
 * names them when it takes the row in and finds them by these ids from then on. They sit above every archive id and
 * above every row, value and slider id of a page. */
enum { OPT_ARROW_LEFT_ID = 3602, OPT_ARROW_RIGHT_ID = 3603 };

/* The element that holds a selector row's arrowheads: the wrapper's inner element after the create event, else the row. */
static inline OptNode *opt_selector_inner(OptNode *selector)
{
    OptNode *sel_child = opt_child(selector);
    return sel_child && sel_child->kind == KIND_ELEMENT ? sel_child : selector;
}

static inline OptNode *opt_selector_arrow(OptNode *selector, int id)
{
    for (OptNode *child = opt_child(opt_selector_inner(selector)); child; child = opt_next(child))
        if (child->id == id) return child;
    return NULL;
}

/* A selector row with no such arrowhead is a stop that names the row and the arrowhead. */
static inline OptNode *opt_selector_arrow_need(OptNode *selector, int id)
{
    OptNode *arrow = opt_selector_arrow(selector, id);
    if (!arrow) {
        fprintf(stderr, "boot-options: selector refused: row %d has no arrow node %d\n", selector->id, id);
        abort();
    }
    return arrow;
}

/* Keep both pagination arrows symmetrically centered on panel->w / 2 and always visible. */
static inline void options_center_selector(OptNode *panel, OptNode *selector, OptText *caption)
{
    OptNode *left = opt_selector_arrow_need(selector, OPT_ARROW_LEFT_ID);
    OptNode *right = opt_selector_arrow_need(selector, OPT_ARROW_RIGHT_ID);
    const int margin = 4;
    selector->x = (s16)((panel->w - selector->w) / 2);
    selector->offset_x = 0;
    const int left_x = margin;
    const int right_x = selector->w - margin - right->w;
    left->x = (s16)left_x;
    right->x = (s16)(right_x > left_x + left->w + 4 ? right_x : left_x + left->w + 4);
    /* The drawer adds offset_x to x. Clear it so the stored box is the drawn box. */
    left->offset_x = right->offset_x = 0;
    left->flags |= NODE_VISIBLE;
    right->flags |= NODE_VISIBLE;
    if (caption) {
        caption->node.offset_x = 0;
        caption->node.x = (s16)(left->x + left->w + 2);
        caption->node.w = (s16)(right->x - caption->node.x - 2);
        caption->node.scale_x = 1.0f;
        caption->align = (u8)((caption->align & ~ALIGN_MASK) | ALIGN_CENTRE);
    }
}

/* Show or hide the left and right arrows of a selector row without moving its centered caption. */
static inline void options_set_selector_arrows(OptNode *selector, int visible)
{
    static const int ids[2] = {OPT_ARROW_LEFT_ID, OPT_ARROW_RIGHT_ID};
    if (!selector) return;
    for (int i = 0; i < 2; ++i) {
        OptNode *arrow = opt_selector_arrow_need(selector, ids[i]);
        if (visible) arrow->flags |= NODE_VISIBLE;
        else arrow->flags &= (u16)~NODE_VISIBLE;
    }
}

#ifdef N64C_MENU_H
/* The values of every on and off row, named once for the pages and the configure rows. */
static const char *const k_toggles[] = {"OFF", "ON", NULL};

/* A row. Captions and values are drawn in the look's font: capitals, digits and punctuation. */
enum { ROW_OPEN, ROW_LIST, ROW_BACK, ROW_RESOLUTION, ROW_SLIDER, ROW_LONG_LIST, ROW_MSAA, ROW_BINDING_VALUE, ROW_BINDING_BUTTON, ROW_FS_GAME, ROW_PAK, ROW_ASSIGN };
typedef struct OptRow {
    int kind;
    u8 section;                /* Paginated tab index (0..N-1) for sectioned pages */
    const char *caption;
    s32 opens;                 /* ROW_OPEN: the screen it opens */
    const char *const *values; /* ROW_LIST: its values in the setting's own order, ended by NULL */
    unsigned what;            /* N64C_DO_* for settings rows, N64cPak for ROW_PAK */
    int (*read)(const N64cOptions *options);
    void (*write)(N64cOptions *options, int value);
    unsigned requires;        /* N64C_VIDEO_* capability required, or 0 */
    int cycle_count;          /* If set, later values are readable without being selectable. */
    /* ROW_LIST: when the setting in force is none of the values, read returns the index just past the last one and this
     * names that setting for the one extra entry the list then shows. It is the setting as it is, never the nearest value. */
    void (*other_label)(const N64cOptions *options, char *text, size_t capacity);
    void (*activate)(void);   /* ROW_OPEN: optional action before a switch, or the entire action if opens is 0 */
    s32 (*choose_opens)(void); /* ROW_OPEN: dynamic target screen chosen at accept time */
    void (*launch)(void);      /* ROW_OPEN: runs once the closing fade has ended, in place of a switch */
    /* ROW_SLIDER with level_write: a bar of the game's own state, from 0 to level_max, read and written directly and live.
     * With `what` N64C_DO_GAME_SETTINGS the host also archives the level as the game setting `game` (N64C_GAME_*). */
    int level_max;
    int (*level_read)(void);
    void (*level_write)(int level);
    int game;
    /* ROW_SLIDER of a host setting held in the options request (not the brightness): its level, 0 to level_max, is read
     * from and written into the request, and asked of the host as `what`. */
    int (*options_read)(const N64cOptions *options);
    void (*options_write)(N64cOptions *options, int level);
    /* The text on the bar for a level, in place of its percent. NULL keeps the percent. */
    void (*level_label)(int level, char *text, size_t capacity);
} OptRow;
/* Nonzero when value is what the game's own record held as the Options session started, for a setting the player had
 * not chosen then: choosing it again is no choice (native_options.c). */
int options_session_unchosen(int setting, int value);
/* A game setting the player chose on a row: its value in the request, with its chosen bit. Going back to the value of a
 * setting that was not chosen when the session started clears the bit again, so the settings are the saved ones. */
static inline void options_game_choose(N64cOptions *options, int setting, int value)
{
    options->game.value[setting] = value;
    if (options_session_unchosen(setting, value)) options->game.chosen &= ~(1u << setting);
    else options->game.chosen |= 1u << setting;
}
enum { OPT_VIDEO_DISPLAY_FIRST = 0, OPT_VIDEO_ASPECT = 2, OPT_VIDEO_MONITOR = 5, OPT_VIDEO_GRAPHICS_FIRST = 6,
       OPT_VIDEO_FOV = 15, OPT_VIDEO_INTERFACE_FIRST = 16, OPT_VIDEO_ROWS = 20 };
extern const OptRow k_video_rows[OPT_VIDEO_ROWS];
/* Player Settings: HUD Layout and Go Back under the PLAYER 1..4 top selector. Field of View is one shared setting on
 * the Video page (OPT_VIDEO_FOV): settings.json keeps a field per player, and the menu writes them all alike. */
enum { OPT_PLAYER_HUD = 0, OPT_PLAYER_SETTINGS_ROWS = 2 };
extern const OptRow k_player_settings_rows[OPT_PLAYER_SETTINGS_ROWS];
/* Sound Options: the music and sound bars, the way into Audio Output, Back. Audio Output: device, layout, spatial, Back. */
enum { OPT_SOUND_MUSIC = 0, OPT_SOUND_EFFECTS = 1, OPT_SOUND_OUTPUT_OPEN = 2, OPT_SOUND_ROWS = 4 };
enum { OPT_SOUND_DEVICE = 0, OPT_SOUND_OUTPUT_ROWS = 4 };
extern const OptRow k_sound_rows[OPT_SOUND_ROWS];
extern const OptRow k_sound_output_rows[OPT_SOUND_OUTPUT_ROWS];
/* The capitals a list row shows for a name the machine gave: a number and the name, cut to this many characters. */
enum { OPT_OUTPUT_LABEL = N64C_TOPOLOGY_NAME + 8, OPT_OUTPUT_SHOWN = 28 };
/* The renderer, adapter and monitor lists, filled from the host's topology each time the page opens. */
void options_output_prepare(void);
/* The playback device list, filled from the host's topology when Sound Options opens and refreshed live on hotplug. */
void options_sound_prepare(void);
int options_sound_refresh(void);
/* True while the Monitor row is greyed: windowed, one monitor, or a host that cannot move windows. */
int options_output_monitor_greyed(const N64cOptions *options, const N64cOutputTopology *topology);
void options_output_label(char *out, size_t capacity, const char *prefix, const char *name);
#endif

#endif
