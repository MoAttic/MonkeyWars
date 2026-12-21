/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_MARKS_H
#define R_MARKS_H
/* What the game's display list writers declare while they write (the spans of render/r_marks.c): a HUD element,
 * a view border, a split screen panel, a full wide quad, a menu section and its widgets, a world range, a menu font
 * range, and a camera cut. Each call records a section of the list by its byte offset from the task's root list. The
 * native list walker takes the sections of a root when the root is submitted (R_MarkersTake) and replays them
 * with the placement markers of r_marks.h around them. No interpreter and no Fast3D is in this: the module reads
 * only plain pointers and the game's own menu state.
 *
 * One span at a time. A span opened inside another, a span closed with none open, a span that does not lie on whole
 * commands, and an unknown HUD anchor or border side are named stops (R_MarkersSetStop): the default prints
 * the cause as "boot-hud: ..." and aborts. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The view edge a HUD element is placed from, or the side of a view border (the values of R_PLACE_*, r_item_place.h). */
enum { R_EDGE_LEFT = 1, R_EDGE_RIGHT = 2, R_EDGE_TOP = 3, R_EDGE_BOTTOM = 4 };
/* The menu archive texture ids of the front end's rock art and its inset (both CI8 image widgets). */
enum { R_MENU_ART_ROCK_IMAGE = 1, R_MENU_ART_INSET_IMAGE = 7 };
/* The edges of a menu image that fade to black (render/native_ui.h): the Machine Console Frame's rails. */
enum { R_FADE_LEFT = 1, R_FADE_RIGHT = 2, R_FADE_TOP = 4, R_FADE_BOTTOM = 8 };

void R_MarkHudBegin(int anchor, const void *root, const void *cursor, int viewport_count);
void R_MarkHudEnd(const void *cursor);
void R_MarkPanelBegin(const void *root, const void *cursor, int viewport_count, float left, float right);
void R_MarkPanelBeginPlayer(const void *root, const void *cursor, int viewport_count, int player, float left,
                                    float right);
void R_MarkPanelEnd(const void *root, const void *cursor, int viewport_count);
void R_MarkBorderBegin(int side, const void *root, const void *cursor);
void R_MarkBorderEnd(const void *cursor);
void R_MarkWorldRange(const void *root, const void *begin, const void *end, const void *camera,
                            const void *projection);
void R_MarkCameraCut(const void *camera);
void R_MarkFullWideRange(const void *root, const void *begin, const void *end);
void R_MarkMenuFontRange(const void *root, const void *begin, const void *end);
void R_MarkMenuSection(const void *root, const void *cursor, int begin);
void R_MarkMenuPage(const void *page, const void *cursor);
void R_MarkMenuItem(const void *first, const void *last, const void *widget, unsigned part, unsigned pak_part);
void R_MarkMenuArt(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                          int alpha);
void R_MarkMenuCursor(int x, int y);
void R_MarkMenuFrameEdge(int right_side, int native_x, int alpha);
/* The final screen command of the displayed selection in quarter pixels, negative when absent. The presenter publishes it
 * (R_MarkersShowCursor) when it shows a picture. */
void R_MarkShownCursor(int *x, int *y);
void R_MarkersShowCursor(int x, int y);

/* ---- the recorded sections, read by the list walker */
typedef enum {
    R_MARKERS_HUD,       /* HUD elements, view borders and split screen panel points */
    R_MARKERS_WORLD,     /* the world ranges */
    R_MARKERS_MENU,      /* menu sections */
    R_MARKERS_FULL_WIDE, /* full screen transition quads */
    R_MARKERS_MENU_FONT, /* menu text glyph ranges */
    R_MARKERS_SETS
} R_MarkerSet;

typedef struct {
    size_t begin, end; /* bytes from the section's start */
    uintptr_t page, widget;
    unsigned part;
} R_MarkerMenuSpan;
typedef struct {
    size_t begin, end; /* bytes from the section's start */
    uint8_t part;      /* MwuiPakPart, with PAK_PART_BIASED_FLAG when it is biased */
} R_MarkerPakSpan;
typedef struct {
    size_t first, end; /* bytes from the section's start */
    int rock;          /* 1 the rock, 0 the inset */
    unsigned top, bottom, left, right;
    float alpha;
} R_MarkerArt;
/* The outer x edges, in menu pixels [0..284], of the full height metallic frame bars the menu drew; -1 on a side none. */
typedef struct {
    int left, right;
    size_t left_offset, right_offset;
    float left_alpha, right_alpha;
} R_MarkerFrameEdges;
typedef enum { R_MARKER_PANEL_NONE = 0, R_MARKER_PANEL_BEGIN, R_MARKER_PANEL_END } R_MarkerPanel;

typedef struct {
    size_t begin;          /* bytes from the root list */
    unsigned char *source; /* the commands of the section, a copy; NULL for a panel point */
    size_t source_size;
    uintptr_t begin_marker, end_marker; /* a view span's own markers; zero where the caller names them */
    R_MarkerPanel panel;
    float panel_left, panel_right; /* a panel begin's x span in the colour image's pixels */
    int panel_player;              /* -1 for none */
    R_MarkerMenuSpan *items;
    size_t item_count;
    R_MarkerPakSpan *pak_spans;
    size_t pak_count;
    R_MarkerArt *art;
    size_t art_count;
    R_MarkerFrameEdges frame_edges;
    int cursor_x, cursor_y; /* the selected choice's published position, menu pixels, -1 when none */
} R_MarkerSection;

/* Detaches the sections recorded for root in the set, in the order they were recorded, and returns their count. The
 * caller owns *out and frees it with R_MarkersFree. Zero (and *out NULL) when none were recorded. */
size_t R_MarkersTake(R_MarkerSet set, const void *root, R_MarkerSection **out);
void R_MarkersFree(R_MarkerSection *sections, size_t count);
/* Drops every recorded section and open span (a run's end, and between unit tests). */
void R_MarkersReset(void);
/* The named stop of a broken span. The default prints "boot-hud: <cause>" and aborts. A handler that returns leaves the
 * call without effect. NULL restores the default. */
typedef void (*R_MarkersStopFn)(const char *cause);
void R_MarkersSetStop(R_MarkersStopFn stop);

/* Supplied by the menu (code/ui/menu_native.c): whether a pause page's window view is open, whose panel no split
 * screen owns, so its panel span is not recorded. */
int native_span_panel_skipped(void);

#ifdef __cplusplus
}
#endif
#endif
