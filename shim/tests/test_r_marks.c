/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native marker emitters (render/r_marks.c): each records its span by byte offset from the root list with the
 * markers it replays under, the named stops of a broken span leave nothing behind, and the sections are taken once. */
#include "../render/r_marks.h"
#include "../render/r_item_place.h"
#include "ui/pak_part.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition, what)                                  \
    do {                                                        \
        if (!(condition)) {                                     \
            fprintf(stderr, "FAIL: %s (line %d)\n", what, __LINE__); \
            ++failures;                                         \
        }                                                       \
    } while (0)

static int panel_skip;
int native_span_panel_skipped(void) { return panel_skip; }

static char stop_cause[160];
static int stops;
static void record_stop(const char *cause)
{
    ++stops;
    snprintf(stop_cause, sizeof stop_cause, "%s", cause);
}

/* A root list of 64 commands and the address of command n. */
static unsigned char list[64 * 8];
static const void *at(size_t n) { return list + n * 8; }

static size_t take(R_MarkerSet set, R_MarkerSection **sections) { return R_MarkersTake(set, list, sections); }

static void fresh(void)
{
    R_MarkersReset();
    stops = 0;
    stop_cause[0] = 0;
    panel_skip = 0;
    for (size_t i = 0; i < sizeof list; ++i)
        list[i] = (unsigned char)i;
}

static void test_ranges(void)
{
    fresh();
    R_MarkerSection *got = NULL;
    R_MarkWorldRange(NULL, at(2), at(4), NULL, NULL);
    R_MarkWorldRange(list, at(4), at(4), NULL, NULL);
    R_MarkWorldRange(list, at(5), at(4), NULL, NULL);
    R_MarkWorldRange(list, (const char *)at(2) + 4, at(4), NULL, NULL);
    R_MarkWorldRange(list, at(2), (const char *)at(4) + 4, NULL, NULL);
    CHECK(take(R_MARKERS_WORLD, &got) == 0 && !got, "a null root, an empty range, a reversed range and a misaligned range record nothing");
    R_MarkWorldRange(list, at(2), at(5), (const void *)1, (const void *)2);
    R_MarkFullWideRange(list, at(6), at(7));
    R_MarkMenuFontRange(list, at(8), at(10));
    CHECK(take(R_MARKERS_FULL_WIDE, &got) == 1 && got[0].begin == 48 && got[0].source_size == 8 &&
              got[0].source[0] == list[48],
          "a full wide range keeps its offset and a copy of its commands");
    R_MarkersFree(got, 1);
    CHECK(take(R_MARKERS_MENU_FONT, &got) == 1 && got[0].begin == 64 && got[0].source_size == 16, "a menu font range");
    R_MarkersFree(got, 1);
    CHECK(take(R_MARKERS_WORLD, &got) == 1 && got[0].begin == 16 && got[0].source_size == 24, "a world range");
    R_MarkersFree(got, 1);
    CHECK(take(R_MARKERS_WORLD, &got) == 0, "the sections are taken once");

    R_MarkWorldRange(list, at(2), at(5), NULL, NULL);
    R_MarkWorldRange(list, at(5), at(7), NULL, NULL);
    CHECK(take(R_MARKERS_WORLD, &got) == 2 && got[0].begin == 16 && got[1].begin == 40, "ranges after one another stay in order");
    R_MarkersFree(got, 2);
    R_MarkWorldRange(list, at(2), at(5), NULL, NULL);
    R_MarkWorldRange(list, at(3), at(4), NULL, NULL);
    CHECK(take(R_MARKERS_WORLD, &got) == 1 && got[0].begin == 24, "a range that starts inside the last one is a new frame");
    R_MarkersFree(got, 1);
    R_MarkWorldRange(list, at(2), at(5), NULL, NULL);
    CHECK(R_MarkersTake(R_MARKERS_WORLD, list + 8, &got) == 0, "another root has none");
    CHECK(R_MarkersTake((R_MarkerSet)99, list, &got) == 0, "no such set has none");
    R_MarkCameraCut(NULL);
    R_MarkCameraCut(list);
}

static void test_view_spans(void)
{
    fresh();
    R_MarkersSetStop(record_stop);
    R_MarkerSection *got = NULL;
    R_MarkHudBegin(R_EDGE_LEFT, list, at(2), 1);
    R_MarkHudEnd(at(4));
    R_MarkHudBegin(R_EDGE_RIGHT, list, at(6), 1);
    R_MarkHudEnd(at(7));
    R_MarkHudBegin(R_EDGE_LEFT, list, at(8), 2);
    R_MarkHudEnd(at(9));
    R_MarkHudBegin(R_EDGE_RIGHT, list, at(10), 4);
    R_MarkHudEnd(at(11));
    CHECK(take(R_MARKERS_HUD, &got) == 4 && stops == 0, "four HUD elements");
    CHECK(got[0].begin_marker == N64C_MARK_HUD_LEFT_BEGIN && got[0].end_marker == N64C_MARK_HUD_END && got[0].begin == 16 &&
              got[0].source_size == 16,
          "a whole screen left element");
    CHECK(got[1].begin_marker == N64C_MARK_HUD_RIGHT_BEGIN, "a whole screen right element");
    CHECK(got[2].begin_marker == N64C_MARK_HUD_PANEL_LEFT_BEGIN && got[3].begin_marker == N64C_MARK_HUD_PANEL_RIGHT_BEGIN,
          "a split screen element is placed in its panel");
    R_MarkersFree(got, 4);

    R_MarkHudBegin(R_EDGE_LEFT, list, at(2), 1);
    R_MarkHudEnd(at(2));
    R_MarkHudBegin(R_EDGE_LEFT, NULL, at(2), 1);
    R_MarkHudEnd(at(4));
    CHECK(take(R_MARKERS_HUD, &got) == 0 && stops == 0, "an element with no commands or no root list records nothing");

    const int sides[4] = {R_EDGE_LEFT, R_EDGE_RIGHT, R_EDGE_TOP, R_EDGE_BOTTOM};
    const uintptr_t markers[4] = {N64C_MARK_BORDER_LEFT_BEGIN, N64C_MARK_BORDER_RIGHT_BEGIN, N64C_MARK_BORDER_TOP_BEGIN,
                                  N64C_MARK_BORDER_BOTTOM_BEGIN};
    for (int i = 0; i < 4; ++i) {
        R_MarkBorderBegin(sides[i], list, at((size_t)i * 4 + 1));
        R_MarkBorderEnd(at((size_t)i * 4 + 3));
    }
    CHECK(take(R_MARKERS_HUD, &got) == 4, "four borders");
    for (int i = 0; i < 4; ++i)
        CHECK(got[i].begin_marker == markers[i] && got[i].end_marker == N64C_MARK_BORDER_END, "a border's own markers");
    R_MarkersFree(got, 4);

    R_MarkHudBegin(R_EDGE_TOP, list, at(1), 1);
    R_MarkHudEnd(at(3));
    R_MarkHudBegin(R_EDGE_BOTTOM, list, at(5), 1);
    R_MarkHudEnd(at(7));
    CHECK(take(R_MARKERS_HUD, &got) == 2 && stops == 0, "a top and a bottom HUD element record");
    CHECK(got[0].begin_marker == N64C_MARK_HUD_TOP_BEGIN && got[1].begin_marker == N64C_MARK_HUD_BOTTOM_BEGIN &&
              got[0].end_marker == N64C_MARK_HUD_END,
          "a top and a bottom HUD element have their own markers");
    R_MarkersFree(got, 2);

    R_MarkHudBegin(9, list, at(2), 1);
    CHECK(stops == 1 && strstr(stop_cause, "not one of the four view edges"), "an unknown HUD anchor is a named stop");
    R_MarkBorderBegin(0, list, at(2));
    CHECK(stops == 2 && strstr(stop_cause, "unknown side"), "an unknown border side is a named stop");
    R_MarkHudEnd(at(4));
    CHECK(stops == 3 && strstr(stop_cause, "none open"), "an end with none open is a named stop");
    R_MarkHudBegin(R_EDGE_LEFT, list, at(2), 1);
    R_MarkBorderBegin(R_EDGE_LEFT, list, at(3));
    CHECK(stops == 4 && strstr(stop_cause, "inside another"), "a nested span is a named stop");
    R_MarkHudEnd((const char *)at(4) + 3);
    CHECK(stops == 5 && strstr(stop_cause, "whole commands"), "a span off the command grid is a named stop");
    CHECK(take(R_MARKERS_HUD, &got) == 0, "a stop leaves nothing recorded");
    R_MarkersSetStop(NULL);
}

static void test_panels(void)
{
    fresh();
    R_MarkersSetStop(record_stop);
    R_MarkerSection *got = NULL;
    R_MarkPanelBegin(list, at(2), 1, 0.0f, 320.0f);
    R_MarkPanelEnd(list, at(9), 1);
    CHECK(take(R_MARKERS_HUD, &got) == 0 && stops == 0, "one view has no panel");
    R_MarkPanelBegin(list, at(2), 2, 10.0f, 150.0f);
    R_MarkPanelEnd(list, at(9), 2);
    R_MarkPanelBeginPlayer(list, at(12), 2, 3, 160.0f, 300.0f);
    R_MarkPanelEnd(list, at(19), 2);
    CHECK(take(R_MARKERS_HUD, &got) == 4 && stops == 0, "two panels are four points");
    CHECK(got[0].panel == R_MARKER_PANEL_BEGIN && got[0].begin == 16 && got[0].source_size == 0 && got[0].panel_left == 10.0f &&
              got[0].panel_right == 150.0f && got[0].panel_player == -1 && got[0].begin_marker == N64C_MARK_PANEL_BEGIN_BASE,
          "a panel begin carries its span");
    CHECK(got[1].panel == R_MARKER_PANEL_END && got[1].begin == 72 && got[1].begin_marker == N64C_MARK_PANEL_END &&
              got[1].panel_player == -1,
          "a panel end is a point");
    CHECK(got[2].panel_player == 3 && got[2].panel_left == 160.0f, "a panel begin names its player");
    R_MarkersFree(got, 4);

    R_MarkPanelEnd(list, at(2), 2);
    CHECK(stops == 1 && strstr(stop_cause, "none open"), "a panel closed with none open is a named stop");
    R_MarkPanelBegin(list, at(2), 2, 0.0f, 100.0f);
    R_MarkPanelBegin(list, at(3), 2, 0.0f, 100.0f);
    CHECK(stops == 2 && strstr(stop_cause, "inside another panel"), "a nested panel is a named stop");
    R_MarkersReset();
    R_MarkPanelBegin(list, (const char *)at(2) + 2, 2, 0.0f, 100.0f);
    CHECK(stops == 3 && strstr(stop_cause, "whole command"), "a panel off the command grid is a named stop");

    fresh();
    R_MarkersSetStop(record_stop);
    panel_skip = 1;
    R_MarkPanelBegin(list, at(2), 2, 0.0f, 100.0f);
    panel_skip = 0;
    R_MarkPanelEnd(list, at(9), 2);
    CHECK(take(R_MARKERS_HUD, &got) == 0 && stops == 0, "a pause page's window view opens no panel and its end is swallowed");
    R_MarkersSetStop(NULL);
}

static void test_menu(void)
{
    fresh();
    R_MarkerSection *got = NULL;
    R_MarkMenuPage(at(1), at(2));
    R_MarkMenuItem(at(2), at(3), at(3), 1, 0);
    R_MarkMenuCursor(5, 6);
    R_MarkMenuFrameEdge(0, 10, 255);
    CHECK(take(R_MARKERS_MENU, &got) == 0, "nothing records outside a menu section");

    R_MarkMenuSection(list, at(4), 1);
    R_MarkMenuPage((const void *)0x10, at(6));          /* [4,6) belongs to no page yet */
    R_MarkMenuItem(at(6), at(8), (const void *)0x20, 3, 0); /* page span [6,6) none, item [6,8) */
    R_MarkMenuItem(at(8), at(10), (const void *)0x30, 4, PAK_PANEL);
    R_MarkMenuItem(at(9), at(11), (const void *)0x40, 5, 0); /* starts before the last end: ignored */
    R_MarkMenuArt(at(10), at(12), R_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284, 255);
    R_MarkMenuArt(at(12), at(13), R_MENU_ART_INSET_IMAGE, 128, 201, 10, 77, 128);
    R_MarkMenuArt(at(13), at(14), 5, 128, 201, 10, 77, 128);   /* not an art image */
    R_MarkMenuArt(at(13), at(14), R_MENU_ART_ROCK_IMAGE, 10, 10, 0, 5, 1); /* empty rows */
    R_MarkMenuCursor(7, 8);
    R_MarkMenuCursor(9, 9);
    R_MarkMenuFrameEdge(0, 30, 255);
    R_MarkMenuFrameEdge(0, -5, 128);
    R_MarkMenuFrameEdge(1, 250, 255);
    R_MarkMenuFrameEdge(1, 900, 255);
    R_MarkMenuSection(list, at(14), 0);
    CHECK(take(R_MARKERS_MENU, &got) == 1, "one menu section");
    if (got) {
        const R_MarkerSection *s = &got[0];
        CHECK(s->begin == 32 && s->source_size == 80 && s->source[0] == list[32], "the section's range and copy");
        CHECK(s->item_count == 3 && s->items[0].begin == 16 && s->items[0].end == 32 && s->items[0].page == 0x10 &&
                  s->items[0].widget == 0x20 && s->items[0].part == 3 && s->items[1].begin == 32 && s->items[1].end == 48 &&
                  s->items[1].widget == 0x30 && s->items[1].part == 4 && s->items[2].begin == 48 && s->items[2].end == 80 &&
                  s->items[2].widget == 0x10 && s->items[2].part == UINT32_MAX,
              "the items by page and widget, the gap before the next one and the tail to the end");
        CHECK(s->pak_count == 1 && s->pak_spans[0].begin == 32 && s->pak_spans[0].end == 48 && s->pak_spans[0].part == PAK_PANEL,
              "a Controller Pak part span");
        CHECK(s->art_count == 2 && s->art[0].rock == 1 && s->art[0].first == 48 && s->art[0].end == 64 && s->art[0].top == 18 &&
                  s->art[0].bottom == 201 && s->art[0].alpha == 1.0f && s->art[1].rock == 0 && s->art[1].left == 10 &&
                  s->art[1].alpha > 0.49f && s->art[1].alpha < 0.51f,
              "the tagged rock and inset, and nothing that is no art");
        CHECK(s->cursor_x == 7 && s->cursor_y == 8, "the first cursor of the bracket counts");
        CHECK(s->frame_edges.left == 0 && s->frame_edges.right == 284, "frame edges clamp to the menu and widen");
        CHECK(s->frame_edges.left_alpha > 0.49f && s->frame_edges.left_alpha < 0.51f, "a later left edge at the same place keeps its alpha");
    }
    R_MarkersFree(got, 1);

    R_MarkMenuSection(list, at(4), 1);
    R_MarkMenuSection(list + 8, at(10), 0);
    R_MarkMenuSection(list, at(4), 0);
    CHECK(take(R_MARKERS_MENU, &got) == 0, "an end for another root, or for an empty section, records nothing");
    R_MarkMenuSection(NULL, at(4), 1);
    R_MarkMenuCursor(1, 1);
    R_MarkMenuSection(NULL, at(8), 0);
    CHECK(take(R_MARKERS_MENU, &got) == 0, "a begin with no root list opens nothing");
    R_MarkMenuSection(list, at(4), 1);
    R_MarkMenuSection(list, at(4), 1);
    R_MarkMenuCursor(2, 3);
    R_MarkMenuSection(list, at(6), 0);
    CHECK(take(R_MARKERS_MENU, &got) == 1 && got[0].cursor_x == 2, "a second begin starts the bracket again");
    R_MarkersFree(got, 1);
}

static void test_shown_cursor(void)
{
    fresh();
    int x = 0, y = 0;
    R_MarkShownCursor(&x, &y);
    CHECK(x == -1 && y == -1, "no selection is shown at the start");
    R_MarkersShowCursor(40, 52);
    R_MarkShownCursor(&x, &y);
    CHECK(x == 40 && y == 52, "the presented selection is read back");
}

int main(void)
{
    test_ranges();
    test_view_spans();
    test_panels();
    test_menu();
    test_shown_cursor();
    R_MarkersReset();
    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("native markers: all checks passed");
    return failures ? 1 : 0;
}
