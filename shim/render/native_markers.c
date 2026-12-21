/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The spans the game's list writers declare (gfx/n64c_native_markers.h), recorded by byte offset from the task's root
 * list for the native list walker. Same rules as the interpreter's emitters had: one view span open at a time, a split
 * screen panel is a point in the list, a menu section holds its page, item, art, cursor and frame edge records, and a
 * section that starts before the last one ended drops the older ones (a new frame). */
#include "gfx/n64c_native_markers.h"
#include "native_item_place.h"
#include "renderer/r_interp.h"
#include "ui/pak_part.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MENU_WIDTH = 284 };

/* The placement payloads and the C copy's equality with native_markers.h are held in shim/tests. */
_Static_assert((int)N64C_NATIVE_EDGE_LEFT == (int)N64C_PLACE_LEFT && (int)N64C_NATIVE_EDGE_RIGHT == (int)N64C_PLACE_RIGHT &&
                   (int)N64C_NATIVE_EDGE_TOP == (int)N64C_PLACE_TOP && (int)N64C_NATIVE_EDGE_BOTTOM == (int)N64C_PLACE_BOTTOM,
               "the edges are the placement edges");

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static N64cMarkersStop stop_handler;
static atomic_int shown_cursor[2] = {-1, -1};

typedef struct {
    uintptr_t root;
    N64cMarkerSection *sections;
    size_t count, capacity;
} RootSections;
static struct {
    RootSections *roots;
    size_t count, capacity;
} sets[N64C_MARKERS_SETS];

void n64c_native_markers_set_stop(N64cMarkersStop handler) { stop_handler = handler; }

static void stop(const char *cause)
{
    if (stop_handler) {
        stop_handler(cause);
        return;
    }
    fprintf(stderr, "boot-hud: %s\n", cause);
    abort();
}

/* Grows a malloc'd array of items of size to hold one more. False (after a stop) when memory ran out. */
static bool grow(void **array, size_t *count, size_t *capacity, size_t size)
{
    if (*count < *capacity)
        return true;
    const size_t wanted = *capacity ? *capacity * 2 : 8;
    void *grown = realloc(*array, wanted * size);
    if (!grown) {
        stop("a marker record ran out of memory");
        return false;
    }
    *array = grown;
    *capacity = wanted;
    return true;
}

static void free_section(N64cMarkerSection *section)
{
    free(section->source);
    free(section->items);
    free(section->pak_spans);
    free(section->art);
    *section = (N64cMarkerSection){0};
}

void n64c_native_markers_free(N64cMarkerSection *sections, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        free_section(&sections[i]);
    free(sections);
}

static RootSections *find_root(N64cMarkerSet set, uintptr_t root, bool create)
{
    for (size_t i = 0; i < sets[set].count; ++i)
        if (sets[set].roots[i].root == root)
            return &sets[set].roots[i];
    if (!create || !grow((void **)&sets[set].roots, &sets[set].count, &sets[set].capacity, sizeof(RootSections)))
        return NULL;
    RootSections *added = &sets[set].roots[sets[set].count++];
    *added = (RootSections){.root = root};
    return added;
}

/* Takes ownership of the section. A section that starts before the last one ended is a new frame's: the older ones go. */
static void record(N64cMarkerSet set, uintptr_t root, N64cMarkerSection section)
{
    pthread_mutex_lock(&lock);
    RootSections *list = find_root(set, root, true);
    if (!list || !grow((void **)&list->sections, &list->count, &list->capacity, sizeof(N64cMarkerSection))) {
        pthread_mutex_unlock(&lock);
        free_section(&section);
        return;
    }
    if (list->count && section.begin < list->sections[list->count - 1].begin + list->sections[list->count - 1].source_size) {
        for (size_t i = 0; i < list->count; ++i)
            free_section(&list->sections[i]);
        list->count = 0;
    }
    list->sections[list->count++] = section;
    pthread_mutex_unlock(&lock);
}

size_t n64c_native_markers_take(N64cMarkerSet set, const void *root, N64cMarkerSection **out)
{
    *out = NULL;
    if ((unsigned)set >= N64C_MARKERS_SETS)
        return 0;
    pthread_mutex_lock(&lock);
    RootSections *list = find_root(set, (uintptr_t)root, false);
    size_t count = 0;
    if (list) {
        *out = list->sections;
        count = list->count;
        sets[set].roots[list - sets[set].roots] = sets[set].roots[--sets[set].count];
    }
    pthread_mutex_unlock(&lock);
    if (!count) {
        free(*out);
        *out = NULL;
    }
    return count;
}

/* The section of a range of whole commands [begin, end) of the root list, or false when it is no such range. */
static bool range_section(const void *root_list, const void *first, const void *last, N64cMarkerSection *section)
{
    const uintptr_t root = (uintptr_t)root_list, begin = (uintptr_t)first, end = (uintptr_t)last;
    if (!root || begin < root || end <= begin || (begin - root) % 8 || (end - begin) % 8)
        return false;
    unsigned char *source = malloc(end - begin);
    if (!source) {
        stop("a marker record ran out of memory");
        return false;
    }
    memcpy(source, first, end - begin);
    *section = (N64cMarkerSection){.begin = begin - root, .source = source, .source_size = end - begin, .panel_player = -1,
                                   .cursor_x = -1, .cursor_y = -1, .frame_edges = {-1, -1, 0, 0, 1.0f, 1.0f}};
    return true;
}

static void range(N64cMarkerSet set, const void *root, const void *first, const void *last)
{
    N64cMarkerSection section;
    if (range_section(root, first, last, &section))
        record(set, (uintptr_t)root, section);
}

void n64c_native_full_wide_range(const void *root, const void *begin, const void *end)
{
    range(N64C_MARKERS_FULL_WIDE, root, begin, end);
}
void n64c_native_menu_font_range(const void *root, const void *begin, const void *end)
{
    range(N64C_MARKERS_MENU_FONT, root, begin, end);
}
void n64c_native_world_range(const void *root, const void *begin, const void *end, const void *camera,
                             const void *projection)
{
    (void)camera;
    (void)projection;
    range(N64C_MARKERS_WORLD, root, begin, end);
}

/* The game placed this camera somewhere new: its next world range is a camera cut, not a glide. */
void n64c_native_camera_cut(const void *camera)
{
    if (!camera)
        return;
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)camera);
}

/* ---- view spans: a HUD element or a view border */

static _Thread_local struct {
    uintptr_t root, begin, begin_marker, end_marker;
    bool open;
} view_span;

static void view_span_begin(uintptr_t begin_marker, uintptr_t end_marker, const void *root, const void *cursor)
{
    if (view_span.open) {
        stop("a view span opened inside another view span");
        return;
    }
    view_span.root = (uintptr_t)root;
    view_span.begin = (uintptr_t)cursor;
    view_span.begin_marker = begin_marker;
    view_span.end_marker = end_marker;
    view_span.open = true;
}

static void view_span_end(const void *cursor)
{
    if (!view_span.open) {
        stop("a view span closed with none open");
        return;
    }
    view_span.open = false;
    const uintptr_t root = view_span.root, begin = view_span.begin, end = (uintptr_t)cursor;
    /* No root list: nothing drawn into a task's list. No commands: the element drew nothing. */
    if (!root || end == begin)
        return;
    if (begin < root || end < begin || (begin - root) % 8 || (end - begin) % 8) {
        stop("a view span does not lie on whole commands of its list");
        return;
    }
    N64cMarkerSection section;
    if (!range_section((const void *)root, (const void *)begin, cursor, &section))
        return;
    section.begin_marker = view_span.begin_marker;
    section.end_marker = view_span.end_marker;
    record(N64C_MARKERS_HUD, root, section);
}

/* A HUD element of the one whole-screen view moves into the screen's pillars; an element of a split screen view (more
 * than one view) moves to the edges of its own panel. */
void n64c_native_hud_begin(int anchor, const void *root, const void *cursor, int viewport_count)
{
    const bool split = viewport_count > 1;
    const uintptr_t marker = anchor == N64C_NATIVE_EDGE_LEFT    ? (split ? N64C_MARK_HUD_PANEL_LEFT_BEGIN : N64C_MARK_HUD_LEFT_BEGIN)
                             : anchor == N64C_NATIVE_EDGE_RIGHT ? (split ? N64C_MARK_HUD_PANEL_RIGHT_BEGIN : N64C_MARK_HUD_RIGHT_BEGIN)
                             : anchor == N64C_NATIVE_EDGE_TOP    ? N64C_MARK_HUD_TOP_BEGIN
                             : anchor == N64C_NATIVE_EDGE_BOTTOM ? N64C_MARK_HUD_BOTTOM_BEGIN
                                                                 : 0;
    if (!marker) {
        stop("a HUD span declared an anchor that is not one of the four view edges");
        return;
    }
    view_span_begin(marker, N64C_MARK_HUD_END, root, cursor);
}
void n64c_native_hud_end(const void *cursor) { view_span_end(cursor); }

void n64c_native_border_begin(int side, const void *root, const void *cursor)
{
    const uintptr_t marker = side == N64C_NATIVE_EDGE_LEFT     ? N64C_MARK_BORDER_LEFT_BEGIN
                             : side == N64C_NATIVE_EDGE_RIGHT  ? N64C_MARK_BORDER_RIGHT_BEGIN
                             : side == N64C_NATIVE_EDGE_TOP    ? N64C_MARK_BORDER_TOP_BEGIN
                             : side == N64C_NATIVE_EDGE_BOTTOM ? N64C_MARK_BORDER_BOTTOM_BEGIN
                                                               : 0;
    if (!marker) {
        stop("a view border span declared an unknown side");
        return;
    }
    view_span_begin(marker, N64C_MARK_BORDER_END, root, cursor);
}
void n64c_native_border_end(const void *cursor) { view_span_end(cursor); }

/* ---- split screen panels: points in the list with no commands of their own */

static _Thread_local bool panel_open;
static _Thread_local bool panel_skipped; /* the open panel was not declared: a pause page's window view */

static void panel_point(const void *root, const void *cursor, N64cMarkerPanel kind, float left, float right, int player)
{
    const uintptr_t base = (uintptr_t)root, at = (uintptr_t)cursor;
    if (!base)
        return;
    if (at < base || (at - base) % 8) {
        stop("a split screen panel does not lie on a whole command of its list");
        return;
    }
    N64cMarkerSection section = {.begin = at - base, .panel = kind, .panel_left = left, .panel_right = right,
                                 .panel_player = player, .cursor_x = -1, .cursor_y = -1,
                                 .frame_edges = {-1, -1, 0, 0, 1.0f, 1.0f}};
    section.begin_marker = section.end_marker = kind == N64C_MARKER_PANEL_END ? N64C_MARK_PANEL_END : N64C_MARK_PANEL_BEGIN_BASE;
    record(N64C_MARKERS_HUD, base, section);
}

void n64c_native_panel_begin_player(const void *root, const void *cursor, int viewport_count, int player, float left,
                                    float right)
{
    if (viewport_count <= 1)
        return;
    /* A pause page draws one world picture into its door window: that is no split screen panel. */
    if (native_span_panel_skipped()) {
        panel_skipped = true;
        return;
    }
    if (panel_open) {
        stop("a split screen panel opened inside another panel");
        return;
    }
    panel_open = true;
    panel_point(root, cursor, N64C_MARKER_PANEL_BEGIN, left, right, player);
    static unsigned long logged;
    if (viewport_count > 2 && logged < 64) { /* card xcNMc5gz-DPj: the 4P panels, each player's span as declared */
        logged++;
        fprintf(stderr, "native-panel: views %d player %d span %.2f..%.2f at %td\n", viewport_count, player, left, right,
                (const char *)cursor - (const char *)root);
    }
}

void n64c_native_panel_begin(const void *root, const void *cursor, int viewport_count, float left, float right)
{
    n64c_native_panel_begin_player(root, cursor, viewport_count, -1, left, right);
}

void n64c_native_panel_end(const void *root, const void *cursor, int viewport_count)
{
    if (viewport_count <= 1 && !panel_open)
        return;
    if (panel_skipped) {
        panel_skipped = false;
        return;
    }
    if (!panel_open) {
        stop("a split screen panel closed with none open");
        return;
    }
    panel_open = false;
    panel_point(root, cursor, N64C_MARKER_PANEL_END, 0.0f, 0.0f, -1);
}

/* ---- the menu section: the span of list the menu code writes between begin and end */

static _Thread_local struct {
    uintptr_t root, begin, next, page;
    bool open;
    N64cMarkerMenuSpan *items;
    size_t item_count, item_capacity;
    N64cMarkerFrameEdges frame_edges;
    N64cMarkerPakSpan *pak_spans;
    size_t pak_count, pak_capacity;
    int cursor_x, cursor_y;
    N64cMarkerArt *art;
    size_t art_count, art_capacity;
} menu_build;

static void menu_build_clear(void)
{
    free(menu_build.items);
    free(menu_build.pak_spans);
    free(menu_build.art);
    memset(&menu_build, 0, sizeof menu_build);
    menu_build.frame_edges = (N64cMarkerFrameEdges){-1, -1, 0, 0, 1.0f, 1.0f};
    menu_build.cursor_x = menu_build.cursor_y = -1;
}

static float alpha_of(int alpha)
{
    const float scaled = (float)alpha / 255.0f;
    return scaled < 0.0f ? 0.0f : scaled > 1.0f ? 1.0f : scaled;
}

static void menu_span(uintptr_t end, uintptr_t widget, unsigned part)
{
    if (menu_build.page && end > menu_build.next && (end - menu_build.begin) % 8 == 0 &&
        grow((void **)&menu_build.items, &menu_build.item_count, &menu_build.item_capacity, sizeof(N64cMarkerMenuSpan))) {
        menu_build.items[menu_build.item_count++] = (N64cMarkerMenuSpan){
            menu_build.next - menu_build.begin, end - menu_build.begin, menu_build.page, widget, part};
    }
    menu_build.next = end;
}

void n64c_native_menu_page(const void *page, const void *cursor)
{
    if (!menu_build.open)
        return;
    menu_span((uintptr_t)cursor, menu_build.page, UINT32_MAX);
    menu_build.page = (uintptr_t)page;
}

void n64c_native_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak_part)
{
    if (!menu_build.open || (uintptr_t)first < menu_build.next || (uintptr_t)last <= (uintptr_t)first)
        return;
    menu_span((uintptr_t)first, menu_build.page, UINT32_MAX);
    const unsigned base_part = pak_part & ~PAK_PART_BIASED_FLAG;
    if (base_part != PAK_NONE && base_part < N64C_PAK_COUNT && ((uintptr_t)last - menu_build.begin) % 8 == 0 &&
        grow((void **)&menu_build.pak_spans, &menu_build.pak_count, &menu_build.pak_capacity, sizeof(N64cMarkerPakSpan))) {
        menu_build.pak_spans[menu_build.pak_count++] = (N64cMarkerPakSpan){
            (size_t)((uintptr_t)first - menu_build.begin), (size_t)((uintptr_t)last - menu_build.begin), (uint8_t)pak_part};
    }
    menu_span((uintptr_t)last, (uintptr_t)widget, part);
}

void n64c_native_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                          int alpha)
{
    if (!menu_build.open || (image != N64C_NATIVE_MENU_ART_ROCK_IMAGE && image != N64C_NATIVE_MENU_ART_INSET_IMAGE) ||
        (uintptr_t)first < menu_build.begin || (uintptr_t)last <= (uintptr_t)first ||
        ((uintptr_t)first - menu_build.begin) % 8 || ((uintptr_t)last - menu_build.begin) % 8 || top < 0 || bottom <= top ||
        left < 0 || right <= left)
        return;
    if (!grow((void **)&menu_build.art, &menu_build.art_count, &menu_build.art_capacity, sizeof(N64cMarkerArt)))
        return;
    menu_build.art[menu_build.art_count++] = (N64cMarkerArt){(size_t)((uintptr_t)first - menu_build.begin),
                                                             (size_t)((uintptr_t)last - menu_build.begin),
                                                             image == N64C_NATIVE_MENU_ART_ROCK_IMAGE, (unsigned)top,
                                                             (unsigned)bottom, (unsigned)left, (unsigned)right,
                                                             alpha_of(alpha)};
}

/* The first choice drawn with the selection publishes its corner; later ones in the bracket are ignored. */
void n64c_native_menu_cursor(int x, int y)
{
    if (!menu_build.open || menu_build.cursor_x >= 0)
        return;
    menu_build.cursor_x = x;
    menu_build.cursor_y = y;
}

void n64c_native_menu_frame_edge(int right_side, int native_x, int alpha)
{
    if (!menu_build.open)
        return;
    const float clamped = alpha_of(alpha);
    const size_t offset = menu_build.next - menu_build.root;
    const int x = native_x < 0 ? 0 : native_x > MENU_WIDTH ? MENU_WIDTH : native_x;
    N64cMarkerFrameEdges *edges = &menu_build.frame_edges;
    if (!right_side) {
        edges->left = edges->left < 0 ? x : (x < edges->left ? x : edges->left);
        if (offset >= edges->left_offset) {
            edges->left_offset = offset;
            edges->left_alpha = clamped;
        }
    } else {
        edges->right = edges->right < 0 ? x : (x > edges->right ? x : edges->right);
        if (offset >= edges->right_offset) {
            edges->right_offset = offset;
            edges->right_alpha = clamped;
        }
    }
}

void n64c_native_menu_section(const void *root, const void *cursor, int begin)
{
    const uintptr_t list = (uintptr_t)root, at = (uintptr_t)cursor;
    if (begin) {
        /* Every frame records its section: the rock tags cover a Rock page in every mode. */
        menu_build_clear();
        menu_build.root = list;
        menu_build.begin = menu_build.next = at;
        menu_build.open = list && at >= list;
        return;
    }
    if (!menu_build.open || menu_build.root != list)
        return;
    menu_build.open = false;
    const uintptr_t first = menu_build.begin;
    if (at <= first || at < menu_build.next || (first - list) % 8 || (at - first) % 8)
        return;
    menu_span(at, menu_build.page, UINT32_MAX);
    N64cMarkerSection section;
    if (!range_section(root, (const void *)first, cursor, &section))
        return;
    section.items = menu_build.items;
    section.item_count = menu_build.item_count;
    section.pak_spans = menu_build.pak_spans;
    section.pak_count = menu_build.pak_count;
    section.art = menu_build.art;
    section.art_count = menu_build.art_count;
    section.frame_edges = menu_build.frame_edges;
    section.cursor_x = menu_build.cursor_x;
    section.cursor_y = menu_build.cursor_y;
    menu_build.items = NULL;
    menu_build.pak_spans = NULL;
    menu_build.art = NULL;
    record(N64C_MARKERS_MENU, list, section);
}

/* ---- the presented selection */

void n64c_native_markers_show_cursor(int x, int y)
{
    atomic_store(&shown_cursor[0], x);
    atomic_store(&shown_cursor[1], y);
}
void n64c_native_shown_cursor(int *x, int *y)
{
    *x = atomic_load(&shown_cursor[0]);
    *y = atomic_load(&shown_cursor[1]);
}

void n64c_native_markers_reset(void)
{
    pthread_mutex_lock(&lock);
    for (size_t set = 0; set < N64C_MARKERS_SETS; ++set) {
        for (size_t r = 0; r < sets[set].count; ++r) {
            for (size_t i = 0; i < sets[set].roots[r].count; ++i)
                free_section(&sets[set].roots[r].sections[i]);
            free(sets[set].roots[r].sections);
        }
        free(sets[set].roots);
        sets[set].roots = NULL;
        sets[set].count = sets[set].capacity = 0;
    }
    pthread_mutex_unlock(&lock);
    menu_build_clear();
    view_span.open = false;
    panel_open = panel_skipped = false;
    atomic_store(&shown_cursor[0], -1);
    atomic_store(&shown_cursor[1], -1);
}
