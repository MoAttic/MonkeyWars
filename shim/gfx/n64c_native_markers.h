/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_MARKERS_H
#define N64C_NATIVE_MARKERS_H
/* What the game's display list writers declare while they write (the spans of render/native_markers.c): a HUD element,
 * a view border, a split screen panel, a full wide quad, a menu section and its widgets, a world range, a menu font
 * range, and a camera cut. Each call records a section of the list by its byte offset from the task's root list. The
 * native list walker takes the sections of a root when the root is submitted (n64c_native_markers_take) and replays them
 * with the placement markers of native_markers.h around them. No interpreter and no Fast3D is in this: the module reads
 * only plain pointers and the game's own menu state.
 *
 * One span at a time. A span opened inside another, a span closed with none open, a span that does not lie on whole
 * commands, and an unknown HUD anchor or border side are named stops (n64c_native_markers_set_stop): the default prints
 * the cause as "boot-hud: ..." and aborts. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the side of a view border (the values of N64C_PLACE_*, native_item_place.h). */
enum { N64C_NATIVE_EDGE_LEFT = 1, N64C_NATIVE_EDGE_RIGHT = 2, N64C_NATIVE_EDGE_TOP = 3, N64C_NATIVE_EDGE_BOTTOM = 4 };
/* The menu archive texture ids of the front end's rock art and its inset (both CI8 image widgets). */
enum { N64C_NATIVE_MENU_ART_ROCK_IMAGE = 1, N64C_NATIVE_MENU_ART_INSET_IMAGE = 7 };
/* The edges of a menu image that fade to black (render/native_ui.h): the Machine Console Frame's rails. */
enum { N64C_NATIVE_FADE_LEFT = 1, N64C_NATIVE_FADE_RIGHT = 2, N64C_NATIVE_FADE_TOP = 4, N64C_NATIVE_FADE_BOTTOM = 8 };

void n64c_native_hud_begin(int anchor, const void *root, const void *cursor, int viewport_count);
void n64c_native_hud_end(const void *cursor);
void n64c_native_panel_begin(const void *root, const void *cursor, int viewport_count, float left, float right);
void n64c_native_panel_begin_player(const void *root, const void *cursor, int viewport_count, int player, float left,
                                    float right);
void n64c_native_panel_end(const void *root, const void *cursor, int viewport_count);
void n64c_native_border_begin(int side, const void *root, const void *cursor);
void n64c_native_border_end(const void *cursor);
void n64c_native_world_range(const void *root, const void *begin, const void *end, const void *camera,
                            const void *projection);
void n64c_native_camera_cut(const void *camera);
void n64c_native_full_wide_range(const void *root, const void *begin, const void *end);
void n64c_native_menu_font_range(const void *root, const void *begin, const void *end);
void n64c_native_menu_section(const void *root, const void *cursor, int begin);
void n64c_native_menu_page(const void *page, const void *cursor);
void n64c_native_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak_part);
void n64c_native_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                          int alpha);
void n64c_native_menu_cursor(int x, int y);
void n64c_native_menu_frame_edge(int right_side, int native_x, int alpha);
/* The final screen command of the displayed selection in quarter pixels, negative when absent. The presenter publishes it
 * (n64c_native_markers_show_cursor) when it shows a picture. */
void n64c_native_shown_cursor(int *x, int *y);
void n64c_native_markers_show_cursor(int x, int y);

/* ---- the recorded sections, read by the list walker */
typedef enum {
    N64C_MARKERS_HUD,       /* HUD elements, view borders and split screen panel points */
    N64C_MARKERS_WORLD,     /* the world ranges */
    N64C_MARKERS_MENU,      /* menu sections */
    N64C_MARKERS_FULL_WIDE, /* full screen transition quads */
    N64C_MARKERS_MENU_FONT, /* menu text glyph ranges */
    N64C_MARKERS_SETS
} N64cMarkerSet;

typedef struct {
    size_t begin, end; /* bytes from the section's start */
    uintptr_t page, widget;
    unsigned part;
} N64cMarkerMenuSpan;
typedef struct {
    size_t begin, end; /* bytes from the section's start */
    uint8_t part;      /* N64cPakPart, with N64C_PAK_PART_BIASED_FLAG when it is biased */
} N64cMarkerPakSpan;
typedef struct {
    size_t first, end; /* bytes from the section's start */
    int rock;          /* 1 the rock, 0 the inset */
    unsigned top, bottom, left, right;
    float alpha;
} N64cMarkerArt;
/* The outer x edges, in menu pixels [0..284], of the full height metallic frame bars the menu drew; -1 on a side none. */
typedef struct {
    int left, right;
    size_t left_offset, right_offset;
    float left_alpha, right_alpha;
} N64cMarkerFrameEdges;
typedef enum { N64C_MARKER_PANEL_NONE = 0, N64C_MARKER_PANEL_BEGIN, N64C_MARKER_PANEL_END } N64cMarkerPanel;

typedef struct {
    size_t begin;          /* bytes from the root list */
    unsigned char *source; /* the commands of the section, a copy; NULL for a panel point */
    size_t source_size;
    uintptr_t begin_marker, end_marker; /* a view span's own markers; zero where the caller names them */
    N64cMarkerPanel panel;
    float panel_left, panel_right; /* a panel begin's x span in the colour image's pixels */
    int panel_player;              /* -1 for none */
    N64cMarkerMenuSpan *items;
    size_t item_count;
    N64cMarkerPakSpan *pak_spans;
    size_t pak_count;
    N64cMarkerArt *art;
    size_t art_count;
    N64cMarkerFrameEdges frame_edges;
    int cursor_x, cursor_y; /* the selected choice's published position, menu pixels, -1 when none */
} N64cMarkerSection;

/* Detaches the sections recorded for root in the set, in the order they were recorded, and returns their count. The
 * caller owns *out and frees it with n64c_native_markers_free. Zero (and *out NULL) when none were recorded. */
size_t n64c_native_markers_take(N64cMarkerSet set, const void *root, N64cMarkerSection **out);
void n64c_native_markers_free(N64cMarkerSection *sections, size_t count);
/* Drops every recorded section and open span (a run's end, and between unit tests). */
void n64c_native_markers_reset(void);
/* The named stop of a broken span. The default prints "boot-hud: <cause>" and aborts. A handler that returns leaves the
 * call without effect. NULL restores the default. */
typedef void (*N64cMarkersStop)(const char *cause);
void n64c_native_markers_set_stop(N64cMarkersStop stop);

/* Supplied by the menu (code/ui/n64c_menu_native.c): whether a pause page's window view is open, whose panel no split
 * screen owns, so its panel span is not recorded. */
int n64c_native_span_panel_skipped(void);

#ifdef __cplusplus
}
#endif
#endif
