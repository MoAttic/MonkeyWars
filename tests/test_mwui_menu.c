/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The declarative menu framework and the shared theme table (code/ui/mwui_menu.c, code/ui/mwui_theme.c). */
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "motech/ui.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/* A panel with a title, three buttons, a flexible spacer and a slider. */
static const MwuiNode k_rows[] = {
    {.kind = MWUI_LABEL, .id = 0, .text_key = "menu.title"},
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "menu.play"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "menu.options"},
    {.kind = MWUI_SPACER, .weight = 1.0f},
    {.kind = MWUI_SLIDER, .id = 3, .text_key = "menu.volume"},
    {.kind = MWUI_BUTTON, .id = 4, .text_key = "menu.quit"},
};
static const MwuiNode k_screen = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_rows)};

static const MwuiNode k_buttons[] = {
    {.kind = MWUI_BUTTON, .id = 10, .weight = 1.0f},
    {.kind = MWUI_BUTTON, .id = 11, .weight = 1.0f},
};
static const MwuiNode k_tabs[] = {
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_buttons)},
    {.kind = MWUI_BUTTON, .id = 12},
};
static const MwuiNode k_two_rows = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_tabs)};

static void theme_is_clean(void)
{
    char report[512];
    const MwuiTheme *t = mwui_theme_shared();
    Test_Check(t != NULL && strcmp(t->name, "monkeywars") == 0, "the shared theme table exists and is named");
    Test_Check(mwui_theme_audit(t, report, (int)sizeof report) == 0, "the shared theme passes the Artist audit");
    Test_Check(report[0] == '\0', "a clean audit writes no report");
    Test_Check(mwui_theme_skin(t, MWUI_SKIN_NONE) == NULL && mwui_theme_skin(t, MWUI_SKIN_COUNT) == NULL &&
                   mwui_theme_skin(NULL, MWUI_SKIN_SIDEBAR) == NULL,
               "a skin lookup refuses none, out of range and a missing theme");
    Test_Check(mwui_theme_skin(t, MWUI_SKIN_SIDEBAR) == &t->skin[MWUI_SKIN_SIDEBAR], "a skin lookup finds its entry");
}

static void audit_finds_defects(void)
{
    char report[512];
    MwuiTheme t = *mwui_theme_shared();
    t.skin[MWUI_SKIN_BUTTON].pack_path = NULL;
    Test_Check(mwui_theme_audit(&t, report, (int)sizeof report) == 1 && strstr(report, "button: no pack path"),
               "a skin with no pack path is a defect");
    t = *mwui_theme_shared();
    t.skin[MWUI_SKIN_SIDEBAR].inset_left = 50;
    t.skin[MWUI_SKIN_SIDEBAR].inset_right = 30;
    Test_Check(mwui_theme_audit(&t, report, (int)sizeof report) == 1 && strstr(report, "no centre"),
               "insets that leave no centre are a defect");
    t = *mwui_theme_shared();
    t.skin[MWUI_SKIN_SOCKET].inset_top = -1;
    Test_Check(mwui_theme_audit(&t, NULL, 0) == 1, "a negative inset is a defect and a NULL report is allowed");
    t = *mwui_theme_shared();
    t.skin[MWUI_SKIN_SOCKET].width = 0;
    Test_Check(mwui_theme_audit(&t, NULL, 0) >= 1, "a skin with no size is a defect");
    t = *mwui_theme_shared();
    t.skin[MWUI_SKIN_SOCKET].pack_path = t.skin[MWUI_SKIN_SIDEBAR].pack_path;
    Test_Check(mwui_theme_audit(&t, report, (int)sizeof report) == 1 && strstr(report, "shares a pack path"),
               "two skins on one pack path are a defect");
    t = *mwui_theme_shared();
    t.color[MWUI_COLOR_RIM] = 0x00FFFFFFu;
    t.color[MWUI_COLOR_TEXT_FOCUS] = t.color[MWUI_COLOR_TEXT];
    Test_Check(mwui_theme_audit(&t, report, (int)sizeof report) == 2, "a clear color and a focus color equal to text are defects");
    t = *mwui_theme_shared();
    t.spacing.gap = 0.0f;
    t.spacing.row_h = -2.0f;
    t.spacing.caption_h = 0.0f;
    Test_Check(mwui_theme_audit(&t, NULL, 0) == 3, "spacing at or below zero is a defect");
    Test_Check(mwui_theme_audit(NULL, report, (int)sizeof report) == 1, "a missing theme is one defect");
    t = *mwui_theme_shared();
    t.name = "";
    t.skin[MWUI_SKIN_SIDEBAR].pack_path = "";
    t.skin[MWUI_SKIN_BUTTON].pack_path = "";
    char small[16];
    Test_Check(mwui_theme_audit(&t, small, (int)sizeof small) == 3 && strlen(small) < sizeof small,
               "a short report buffer is cut and still ends in NUL while every defect is counted");
}

static void layout_stacks_rows(void)
{
    MwuiBox boxes[16];
    const MwuiTheme *t = mwui_theme_shared();
    const MwuiRect view = {0, 0, 400, 300};
    const int n = mwui_layout(&k_screen, t, view, 1.0f, boxes, 16);
    Test_Check(n == 7, "a panel and its six children are seven boxes");
    Test_Check(boxes[0].node == &k_screen && boxes[0].depth == 0 && boxes[1].depth == 1, "boxes come in tree order with depth");
    Test_Check(near(boxes[1].rect.x0, t->spacing.pad) && near(boxes[1].rect.x1, 400 - t->spacing.pad),
               "children stretch across the pane inside its padding");
    Test_Check(near(boxes[1].rect.y0, t->spacing.pad), "the first child starts under the padding");
    Test_Check(near(boxes[2].rect.y0, boxes[1].rect.y1 + t->spacing.gap), "siblings keep the theme gap");
    Test_Check(near(boxes[6].rect.y1, 300 - t->spacing.pad), "the spacer pushes the last row to the panel's bottom");
    Test_Check(boxes[0].glass && boxes[1].glass && boxes[6].glass, "a pane and every box in it are glass");
    Test_Check(boxes[1].focusable == 0 && boxes[2].focusable == 1 && boxes[4].focusable == 0 && boxes[5].focusable == 1,
               "buttons and sliders are focusable and labels and spacers are not");
    Test_Check(near(boxes[2].rect.y1 - boxes[2].rect.y0, t->spacing.row_h), "a button takes the theme row height");
}

static void layout_scales_and_places(void)
{
    MwuiBox a[16], b[16];
    const MwuiTheme *t = mwui_theme_shared();
    mwui_layout(&k_screen, t, (MwuiRect){0, 0, 400, 300}, 1.0f, a, 16);
    mwui_layout(&k_screen, t, (MwuiRect){0, 0, 800, 600}, 2.0f, b, 16);
    Test_Check(near(b[2].rect.y1 - b[2].rect.y0, 2.0f * (a[2].rect.y1 - a[2].rect.y0)), "rows grow with the scale");
    Test_Check(near(b[1].rect.x0, 2.0f * a[1].rect.x0), "the border and padding grow with the scale");
    mwui_layout(&k_screen, t, (MwuiRect){100, 50, 500, 350}, 1.0f, b, 16);
    Test_Check(near(b[1].rect.x0, 100.0f + a[1].rect.x0) && near(b[1].rect.y0, 50.0f + a[1].rect.y0),
               "the view origin offsets every box");
    MwuiBox wide[16], tall[16];
    Test_Check(mwui_layout(&k_screen, t, (MwuiRect){0, 0, 3200, 900}, 1.0f, wide, 16) == 7, "a 32 by 9 window lays out");
    Test_Check(mwui_layout(&k_screen, t, (MwuiRect){0, 0, 450, 1600}, 1.0f, tall, 16) == 7, "a 9 by 32 window lays out");
    Test_Check(near(wide[0].rect.x1 - wide[0].rect.x0, 3200) && near(tall[0].rect.y1 - tall[0].rect.y0, 1600),
               "the root fills any aspect");
}

static void layout_weights_and_squeeze(void)
{
    MwuiBox boxes[8];
    const MwuiTheme *t = mwui_theme_shared();
    Test_Check(mwui_layout(&k_two_rows, t, (MwuiRect){0, 0, 200, 100}, 1.0f, boxes, 8) == 5, "a box of a row box and a button");
    const float w0 = boxes[2].rect.x1 - boxes[2].rect.x0, w1 = boxes[3].rect.x1 - boxes[3].rect.x0;
    Test_Check(near(w0, w1) && near(w0 + w1 + t->spacing.gap, 200), "equal weights share the width after the gap");
    Test_Check(near(boxes[1].rect.x0, 0) && near(boxes[2].rect.x1 + t->spacing.gap, boxes[3].rect.x0),
               "weighted children sit side by side");
    Test_Check(mwui_layout(&k_two_rows, t, (MwuiRect){0, 0, 200, 20}, 1.0f, boxes, 8) == 5, "a squeezed window still lays out");
    int inside = 1;
    for (int i = 1; i < 5; i++)
        if (boxes[i].rect.y1 > 20.001f || boxes[i].rect.y0 < -0.001f || boxes[i].rect.y1 < boxes[i].rect.y0)
            inside = 0;
    Test_Check(inside, "a box never leaves its parent and never has a negative height");
    Test_Check(mwui_layout(&k_two_rows, t, (MwuiRect){0, 0, 200, 1}, 1.0f, boxes, 8) == 5, "a one row window lays out");
    for (int i = 1; i < 5; i++)
        if (boxes[i].rect.y1 > 1.001f || boxes[i].rect.y1 < boxes[i].rect.y0)
            inside = 0;
    Test_Check(inside, "a tree far larger than the view still stays inside it");
}

static void layout_refuses(void)
{
    MwuiBox boxes[16];
    const MwuiTheme *t = mwui_theme_shared();
    const MwuiRect view = {0, 0, 400, 300};
    Test_Check(mwui_layout(&k_screen, t, view, 1.0f, boxes, 6) == -1, "a capacity too small answers -1 and not a cut tree");
    Test_Check(mwui_layout(NULL, t, view, 1.0f, boxes, 16) == -1, "no root answers -1");
    Test_Check(mwui_layout(&k_screen, NULL, view, 1.0f, boxes, 16) == -1, "no theme answers -1");
    Test_Check(mwui_layout(&k_screen, t, view, 1.0f, NULL, 16) == -1, "no output answers -1");
    Test_Check(mwui_layout(&k_screen, t, view, 0.0f, boxes, 16) == -1, "a scale of zero answers -1");
    Test_Check(mwui_layout(&k_screen, t, view, NAN, boxes, 16) == -1, "a scale that is not a number answers -1");
    Test_Check(mwui_layout(&k_screen, t, (MwuiRect){10, 10, 10, 50}, 1.0f, boxes, 16) == -1, "an empty view answers -1");
    Test_Check(mwui_layout(&k_screen, t, (MwuiRect){0, 0, INFINITY, 50}, 1.0f, boxes, 16) == -1, "an infinite view answers -1");
}

/* The borders a skinned box draws with, in pixels: the skin's insets times the texel the layout scales to. */
static MoTechInsets border_of(const MwuiTheme *t, MwuiSkin skin, float scale)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(t, skin);
    const float cell = mwui_skin_texel(spec) * scale;
    return (MoTechInsets){(float)spec->inset_left * cell, (float)spec->inset_top * cell, (float)spec->inset_right * cell,
                          (float)spec->inset_bottom * cell};
}

static void skins_cut_into_nine(void)
{
    MwuiBox boxes[16];
    MoTechRect cells[9];
    const MwuiTheme *t = mwui_theme_shared();
    static const MwuiNode framed = {.kind = MWUI_PANEL, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(k_rows)};
    mwui_layout(&framed, t, (MwuiRect){0, 0, 400, 300}, 1.0f, boxes, 16);
    const MoTechRect panel = {boxes[0].rect.x0, boxes[0].rect.y0, boxes[0].rect.x1 - boxes[0].rect.x0,
                              boxes[0].rect.y1 - boxes[0].rect.y0};
    Test_Check(mwui_node_skin(&k_screen) == MWUI_SKIN_NONE && mwui_node_is_glass(&k_screen), "a panel with no skin is glass");
    Test_Check(mwui_node_skin(boxes[0].node) == MWUI_SKIN_SIDEBAR && !mwui_node_is_glass(boxes[0].node) && !boxes[2].glass,
               "a panel with a skin of its own wears it and is no glass");
    motech_ui_nine_slice(panel, border_of(t, MWUI_SKIN_SIDEBAR, 1.0f), cells);
    const float texel = mwui_skin_texel(&t->skin[MWUI_SKIN_SIDEBAR]);
    Test_Check(near(cells[0].w, (float)t->skin[MWUI_SKIN_SIDEBAR].inset_left * texel), "the corner keeps its source size");
    Test_Check(near(cells[4].x + cells[4].w, 400.0f - (float)t->skin[MWUI_SKIN_SIDEBAR].inset_right * texel),
               "the centre takes the rest");
    /* A frame's corner scales with the window height. */
    for (int rows = 720; rows <= 1080; rows += 360) {
        MwuiBox big[16];
        const float s = (float)rows / 240.0f;
        mwui_layout(&framed, t, (MwuiRect){0, 0, (float)rows * 4.0f / 3.0f, (float)rows}, s, big, 16);
        const MoTechRect outer = {big[0].rect.x0, big[0].rect.y0, big[0].rect.x1 - big[0].rect.x0,
                                  big[0].rect.y1 - big[0].rect.y0};
        motech_ui_nine_slice(outer, border_of(t, MWUI_SKIN_SIDEBAR, s), cells);
        Test_Check(near(cells[0].w, (float)rows * (float)t->skin[MWUI_SKIN_SIDEBAR].inset_left * texel / 240.0f),
                   "the frame corner scales proportionally with the window height");
    }
    Test_Check(mwui_node_skin(boxes[2].node) == MWUI_SKIN_BUTTON, "a button wears the button skin");
    Test_Check(mwui_node_skin(boxes[4].node) == MWUI_SKIN_NONE, "the spacer wears no skin");
    Test_Check(mwui_node_skin(boxes[1].node) == MWUI_SKIN_NONE, "a label wears no skin");
    Test_Check(mwui_node_skin(boxes[5].node) == MWUI_SKIN_BUTTON, "a slider row is a button row: its track is the engine's");
    Test_Check(mwui_node_skin(NULL) == MWUI_SKIN_NONE, "no node wears no skin");
    const MwuiNode own = {.kind = MWUI_LABEL, .skin = MWUI_SKIN_SOCKET};
    Test_Check(mwui_node_skin(&own) == MWUI_SKIN_SOCKET, "a node's own skin wins over its kind's default");
}

static void hit_and_focus(void)
{
    MwuiBox boxes[16];
    const MwuiTheme *t = mwui_theme_shared();
    const int n = mwui_layout(&k_screen, t, (MwuiRect){0, 0, 400, 300}, 1.0f, boxes, 16);
    const MwuiRect r2 = boxes[3].rect;
    Test_Check(mwui_hit(boxes, n, (r2.x0 + r2.x1) * 0.5f, (r2.y0 + r2.y1) * 0.5f) == 2, "a point in a button hits its id");
    Test_Check(mwui_hit(boxes, n, r2.x0, r2.y0) == 2, "the top left edge is inside");
    Test_Check(mwui_hit(boxes, n, r2.x1, r2.y1) != 2, "the bottom right edge is outside");
    Test_Check(mwui_hit(boxes, n, 1.0f, 1.0f) == 0, "a point on the panel border hits nothing");
    Test_Check(mwui_hit(NULL, 0, 1.0f, 1.0f) == 0, "no boxes hit nothing");
    Test_Check(mwui_focus_first(boxes, n) == 1, "the first focusable box in tree order is focused first");
    Test_Check(mwui_focus_first(NULL, 0) == 0, "no boxes focus nothing");
    Test_Check(mwui_focus_step(boxes, n, 1, MWUI_DIR_DOWN) == 2, "down moves to the next row");
    Test_Check(mwui_focus_step(boxes, n, 2, MWUI_DIR_DOWN) == 3, "down skips the spacer");
    Test_Check(mwui_focus_step(boxes, n, 4, MWUI_DIR_DOWN) == 4, "down from the last row stays");
    Test_Check(mwui_focus_step(boxes, n, 4, MWUI_DIR_UP) == 3, "up moves to the row above");
    Test_Check(mwui_focus_step(boxes, n, 1, MWUI_DIR_UP) == 1, "up from the first row stays");
    Test_Check(mwui_focus_step(boxes, n, 1, MWUI_DIR_LEFT) == 1, "left in a column stays");
    Test_Check(mwui_focus_step(boxes, n, 99, MWUI_DIR_DOWN) == 1, "an unknown current id starts from the first focusable box");
    Test_Check(mwui_focus_step(boxes, n, 0, MWUI_DIR_DOWN) == 1, "id zero starts from the first focusable box");
}

static const MwuiNode k_choice_rows[] = {
    {.kind = MWUI_CHOICE, .id = 21, .text_key = "mode", .value_key = "mode.value"},
    {.kind = MWUI_SLIDER, .id = 22, .text_key = "volume", .value_key = "volume.value"},
    {.kind = MWUI_BUTTON, .id = 23, .text_key = "back"},
};
static const MwuiNode k_choice_page = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_choice_rows)};

static void choice_and_slider_rows(void)
{
    MwuiBox boxes[8];
    const MwuiTheme *t = mwui_theme_shared();
    const int n = mwui_layout(&k_choice_page, t, (MwuiRect){0, 0, 320, 240}, 1.0f, boxes, 8);
    Test_Check(n == 4, "a panel of a choice, a slider and a button is four boxes");
    Test_Check(boxes[1].focusable && boxes[2].focusable && boxes[3].focusable, "choice, slider and button rows are focusable");
    Test_Check(mwui_node_skin(&k_choice_rows[0]) == MWUI_SKIN_BUTTON && mwui_node_skin(&k_choice_rows[1]) == MWUI_SKIN_BUTTON,
               "a choice and a slider row wear the button skin");
    Test_Check(near(boxes[1].rect.y1 - boxes[1].rect.y0, t->spacing.row_h), "a choice row takes the theme's row height");
    Test_Check(near(boxes[1].rect.x1 - boxes[1].rect.x0, boxes[3].rect.x1 - boxes[3].rect.x0), "rows are as wide as each other");
    Test_Check(mwui_hit(boxes, n, (boxes[1].rect.x0 + boxes[1].rect.x1) * 0.5f, (boxes[1].rect.y0 + boxes[1].rect.y1) * 0.5f) == 21,
               "a point in a choice row hits its id");
    Test_Check(mwui_focus_step(boxes, n, 21, MWUI_DIR_DOWN) == 22 && mwui_focus_step(boxes, n, 22, MWUI_DIR_DOWN) == 23,
               "down goes through the choice, the slider and the button");
}

static void focus_in_a_row(void)
{
    MwuiBox boxes[8];
    const int n = mwui_layout(&k_two_rows, mwui_theme_shared(), (MwuiRect){0, 0, 200, 100}, 1.0f, boxes, 8);
    Test_Check(mwui_focus_step(boxes, n, 10, MWUI_DIR_RIGHT) == 11, "right moves along a row");
    Test_Check(mwui_focus_step(boxes, n, 11, MWUI_DIR_LEFT) == 10, "left moves back along a row");
    Test_Check(mwui_focus_step(boxes, n, 11, MWUI_DIR_RIGHT) == 11, "right from the last button stays");
    Test_Check(mwui_focus_step(boxes, n, 10, MWUI_DIR_DOWN) == 12, "down leaves the row for the button under it");
    Test_Check(mwui_focus_step(boxes, n, 12, MWUI_DIR_UP) == 10, "up from the lower button picks the nearest above it");
}

/* A bindings page: a full width tab, two rows of a caption and two cells, and a full width button under them. */
static const MwuiNode k_bind_first[] = {
    {.kind = MWUI_LABEL, .text_key = "a", .min_w = 112, .caption = 1, .lead = 1},
    {.kind = MWUI_BUTTON, .id = 61, .min_w = 78},
    {.kind = MWUI_BUTTON, .id = 62, .min_w = 112},
};
static const MwuiNode k_bind_second[] = {
    {.kind = MWUI_LABEL, .text_key = "b", .min_w = 112, .caption = 1, .lead = 1},
    {.kind = MWUI_BUTTON, .id = 63, .min_w = 78},
    {.kind = MWUI_BUTTON, .id = 64, .min_w = 112},
};
static const MwuiNode k_bind_rows[] = {
    {.kind = MWUI_TABS, .id = 60, .text_key = "tab"},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_bind_first)},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_bind_second)},
    {.kind = MWUI_BUTTON, .id = 65, .text_key = "reset"},
};
static const MwuiNode k_bind_page = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_bind_rows)};

/** Up and down keep the column of a cell and never jump over a row, left and right stay in the row. */
static void focus_in_two_columns(void)
{
    static const float scales[] = {1.0f, 1.37f, 2.5f, 4.5f};
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        const float s = scales[i];
        MwuiBox boxes[16];
        const int n = mwui_layout(&k_bind_page, mwui_theme_shared(), (MwuiRect){3.3f, 1.7f, 3.3f + 330 * s, 1.7f + 200 * s}, s,
                                  boxes, 16);
        Test_Check(n == 11, "a tab, two rows of three and a button is eleven boxes");
        Test_Check(mwui_focus_step(boxes, n, 60, MWUI_DIR_DOWN) == 61, "down from the tab takes the first cell of the first row");
        Test_Check(mwui_focus_step(boxes, n, 61, MWUI_DIR_DOWN) == 63 && mwui_focus_step(boxes, n, 62, MWUI_DIR_DOWN) == 64,
                   "down keeps the column");
        Test_Check(mwui_focus_step(boxes, n, 63, MWUI_DIR_DOWN) == 65 && mwui_focus_step(boxes, n, 64, MWUI_DIR_DOWN) == 65,
                   "down from the last row takes the button");
        Test_Check(mwui_focus_step(boxes, n, 65, MWUI_DIR_UP) == 63, "up from the button takes the last row");
        Test_Check(mwui_focus_step(boxes, n, 61, MWUI_DIR_UP) == 60 && mwui_focus_step(boxes, n, 62, MWUI_DIR_UP) == 60,
                   "up from the first row takes the tab");
        Test_Check(mwui_focus_step(boxes, n, 63, MWUI_DIR_RIGHT) == 64 && mwui_focus_step(boxes, n, 64, MWUI_DIR_LEFT) == 63,
                   "left and right change the column in the row");
        Test_Check(mwui_focus_step(boxes, n, 63, MWUI_DIR_LEFT) == 63 && mwui_focus_step(boxes, n, 64, MWUI_DIR_RIGHT) == 64,
                   "left from the first cell and right from the last stay");
    }
}

static const MwuiNode k_cells[] = {
    {.kind = MWUI_BUTTON, .id = 41}, {.kind = MWUI_BUTTON, .id = 42}, {.kind = MWUI_BUTTON, .id = 43},
    {.kind = MWUI_BUTTON, .id = 44}, {.kind = MWUI_BUTTON, .id = 45},
};
static const MwuiNode k_kind_rows[] = {
    {.kind = MWUI_IMAGE, .id = 50, .text_key = "portrait", .min_w = 40, .min_h = 20},
    {.kind = MWUI_GRID, .id = 51, .columns = 3, MWUI_CHILDREN(k_cells)},
    {.kind = MWUI_TEXT_ENTRY, .id = 52, .text_key = "name", .value_key = "name.value"},
    {.kind = MWUI_VIEWPORT, .id = 53, .weight = 1.0f},
    {.kind = MWUI_BAR, .id = 54, .text_key = "health", .value_key = "health.value"},
};
static const MwuiNode k_kind_page = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_kind_rows)};

static void new_node_kinds(void)
{
    MwuiBox boxes[16];
    const MwuiTheme *t = mwui_theme_shared();
    const int n = mwui_layout(&k_kind_page, t, (MwuiRect){0, 0, 426, 240}, 1.0f, boxes, 16);
    Test_Check(n == 11, "a panel of an image, a grid of five cells, an entry, a viewport and a bar is eleven boxes");
    const MwuiBox *by_id[64] = {0};
    for (int i = 0; i < n; i++)
        if (boxes[i].node->id > 0 && boxes[i].node->id < 64)
            by_id[boxes[i].node->id] = &boxes[i];
    Test_Check(!by_id[50]->focusable && !by_id[51]->focusable && !by_id[53]->focusable && !by_id[54]->focusable,
               "an image, a grid, a viewport and a bar take no focus");
    Test_Check(by_id[52]->focusable && mwui_node_skin(by_id[52]->node) == MWUI_SKIN_BUTTON,
               "a text entry row is focusable and wears the button skin");
    Test_Check(near(by_id[50]->rect.x1 - by_id[50]->rect.x0, by_id[52]->rect.x1 - by_id[52]->rect.x0) ||
                   by_id[50]->rect.x1 - by_id[50]->rect.x0 >= 40.0f,
               "an image keeps at least its minimum width");
    Test_Check(by_id[53]->rect.y1 - by_id[53]->rect.y0 > t->spacing.row_h, "a weighted viewport takes the free height");
    Test_Check(near(by_id[54]->rect.y1 - by_id[54]->rect.y0, t->spacing.row_h), "a bar takes the theme's row height");
    Test_Check(near(by_id[41]->rect.x1 - by_id[41]->rect.x0, by_id[43]->rect.x1 - by_id[43]->rect.x0) &&
                   near(by_id[41]->rect.y0, by_id[43]->rect.y0) && by_id[44]->rect.y0 > by_id[41]->rect.y1 &&
                   near(by_id[44]->rect.x0, by_id[41]->rect.x0),
               "a grid fills equal cells three to a row and wraps the fourth under the first");
    Test_Check(by_id[45]->rect.y0 == by_id[44]->rect.y0 && by_id[45]->rect.x0 > by_id[44]->rect.x0,
               "the fifth cell sits right of the fourth");
    Test_Check(mwui_focus_step(boxes, n, 41, MWUI_DIR_DOWN) == 44 && mwui_focus_step(boxes, n, 44, MWUI_DIR_RIGHT) == 45,
               "focus walks a grid by its cells");
    Test_Check(mwui_hit(boxes, n, (by_id[52]->rect.x0 + by_id[52]->rect.x1) * 0.5f,
                        (by_id[52]->rect.y0 + by_id[52]->rect.y1) * 0.5f) == 52,
               "a point in the text entry hits its id");
    Test_Check(mwui_hit(boxes, n, (by_id[53]->rect.x0 + by_id[53]->rect.x1) * 0.5f,
                        (by_id[53]->rect.y0 + by_id[53]->rect.y1) * 0.5f) == 0,
               "a point in a viewport hits no row");

    static const MwuiNode loose = {.kind = MWUI_GRID, .id = 60, .columns = 0, MWUI_CHILDREN(k_cells)};
    Test_Check(mwui_layout(&loose, t, (MwuiRect){0, 0, 100, 100}, 1.0f, boxes, 16) == -1,
               "a grid with no columns is refused and not guessed");
    static const MwuiNode stray = {.kind = MWUI_PANEL, .id = 61, .columns = 2, MWUI_CHILDREN(k_cells)};
    Test_Check(mwui_layout(&stray, t, (MwuiRect){0, 0, 100, 100}, 1.0f, boxes, 16) == -1,
               "columns on a node that is no grid are refused");
}

static void backdrop_skins(void)
{
    const MwuiTheme *t = mwui_theme_shared();
    Test_Check(t->design_w > 0.0f && t->design_h > 0.0f, "the theme names the design size the screens are laid for");
    Test_Check(mwui_theme_skin(t, MWUI_SKIN_FOCUS_BAR) != NULL, "the theme holds the focus bar skin");
    Test_Check(t->spacing.panel_min_w > 0.0f && t->spacing.panel_max_w > t->spacing.panel_min_w,
               "the theme holds a panel width band");
}

static const MwuiNode k_pair[] = {
    {.kind = MWUI_BUTTON, .id = 71, .text_key = "a"},
    {.kind = MWUI_BUTTON, .id = 72, .text_key = "b"},
};
static const MwuiNode k_narrow_stack[] = {{.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(k_pair)}};
static const MwuiNode k_wide_stack[] = {{.kind = MWUI_PANEL, .id = 80, .min_w = 400, MWUI_CHILDREN(k_pair)}};
static const MwuiNode k_stretch_stack[] = {{.kind = MWUI_PANEL, .id = 81, .stretch = 1, MWUI_CHILDREN(k_pair)}};
static const MwuiNode k_row_stack[] = {{.kind = MWUI_PANEL, .id = 82, .min_h = 60, MWUI_CHILDREN(k_pair)}};
static const MwuiNode k_narrow_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_narrow_stack)};
static const MwuiNode k_wide_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_wide_stack)};
static const MwuiNode k_stretch_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_stretch_stack)};
static const MwuiNode k_row_root = {.kind = MWUI_HBOX, MWUI_CHILDREN(k_row_stack)};

static void panels_centre_in_boxes(void)
{
    MwuiBox boxes[8];
    const MwuiTheme *t = mwui_theme_shared();
    const MwuiRect view = {0, 0, 600, 400};
    Test_Check(mwui_layout(&k_narrow_root, t, view, 1.0f, boxes, 8) == 4, "a box of one panel of two buttons is four boxes");
    float w = boxes[1].rect.x1 - boxes[1].rect.x0;
    Test_Check(near(w, t->spacing.panel_min_w), "a narrow panel takes the panel minimum width");
    Test_Check(near((boxes[1].rect.x0 + boxes[1].rect.x1) * 0.5f, 300.0f), "a panel without stretch is centred across a VBOX");
    Test_Check(near(boxes[0].rect.x1 - boxes[0].rect.x0, 600.0f), "the box itself keeps its whole width");
    Test_Check(mwui_layout(&k_narrow_root, t, view, 2.0f, boxes, 8) == 4 &&
                   near(boxes[1].rect.x1 - boxes[1].rect.x0, 2.0f * t->spacing.panel_min_w),
               "the panel width band scales with the window");

    Test_Check(mwui_layout(&k_wide_root, t, view, 1.0f, boxes, 8) == 4, "a box of a wide panel lays out");
    w = boxes[1].rect.x1 - boxes[1].rect.x0;
    Test_Check(near(w, t->spacing.panel_max_w), "a panel asking for more than the maximum is held at the maximum");
    Test_Check(mwui_layout(&k_wide_root, t, (MwuiRect){0, 0, 200, 400}, 1.0f, boxes, 8) == 4 &&
                   near(boxes[1].rect.x1 - boxes[1].rect.x0, 200.0f),
               "a panel never leaves its box");

    Test_Check(mwui_layout(&k_stretch_root, t, view, 1.0f, boxes, 8) == 4 && near(boxes[1].rect.x0, 0.0f) &&
                   near(boxes[1].rect.x1, 600.0f),
               "a panel with stretch keeps the full cross size");

    Test_Check(mwui_layout(&k_row_root, t, view, 1.0f, boxes, 8) == 4, "a row of one panel lays out");
    const float h = boxes[1].rect.y1 - boxes[1].rect.y0;
    Test_Check(h >= 60.0f - 1e-3f && h < 400.0f && near((boxes[1].rect.y0 + boxes[1].rect.y1) * 0.5f, 200.0f),
               "a panel without stretch is centred down the cross axis of an HBOX at its own height");

    float mw = 0.0f, mh = 0.0f;
    Test_Check(mwui_measure(&k_wide_root, t, 1.0f, &mw, &mh) && near(mw, t->spacing.panel_max_w),
               "a box measures the clamped width of its free panel");
    Test_Check(mwui_measure(&k_stretch_root, t, 1.0f, &mw, &mh) && mw < t->spacing.panel_max_w + 1.0f,
               "a box measures a stretched panel at its own size");
}

static void panel_cross_rules(void)
{
    const MwuiTheme *t = mwui_theme_shared();
    const MwuiNode free_panel = {.kind = MWUI_PANEL};
    const MwuiNode stretched = {.kind = MWUI_PANEL, .stretch = 1};
    const float lo = t->spacing.panel_min_w, hi = t->spacing.panel_max_w;
    Test_Check(near(mwui_panel_cross(&free_panel, t, 1.0f, lo - 40.0f, 1000.0f), lo), "a measure below the band is raised to it");
    Test_Check(near(mwui_panel_cross(&free_panel, t, 1.0f, (lo + hi) * 0.5f, 1000.0f), (lo + hi) * 0.5f),
               "a measure inside the band is kept");
    Test_Check(near(mwui_panel_cross(&free_panel, t, 1.0f, hi + 90.0f, 1000.0f), hi), "a measure above the band is lowered to it");
    Test_Check(near(mwui_panel_cross(&free_panel, t, 1.0f, hi, lo - 10.0f), lo - 10.0f), "the room of the box wins over the band");
    Test_Check(near(mwui_panel_cross(&free_panel, t, 3.0f, 10.0f, 5000.0f), 3.0f * lo), "the band scales");
    Test_Check(near(mwui_panel_cross(&stretched, t, 1.0f, 10.0f, 777.0f), 777.0f), "a stretched panel takes the whole box");
    Test_Check(mwui_panel_cross(NULL, t, 1.0f, 10.0f, 100.0f) == 0.0f && mwui_panel_cross(&free_panel, NULL, 1.0f, 10.0f, 100.0f) == 0.0f &&
                   mwui_panel_cross(&free_panel, t, 0.0f, 10.0f, 100.0f) == 0.0f,
               "a missing panel, theme or scale answers zero");
}

static void cap_and_fit_nodes(void)
{
    MwuiBox boxes[4];
    const MwuiTheme *t = mwui_theme_shared();
    static const MwuiNode rows[] = {
        {.kind = MWUI_CAP, .id = 5, .value_key = "menu.accept", .min_w = 20, .min_h = 14},
        {.kind = MWUI_IMAGE, .id = 6, .text_key = "wipe", .fit = MWUI_FIT_COVER},
    };
    static const MwuiNode page = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    Test_Check(mwui_layout(&page, t, (MwuiRect){0, 0, 300, 200}, 1.0f, boxes, 4) == 3, "a panel of a cap and an image is three boxes");
    Test_Check(!boxes[1].focusable && mwui_node_skin(&rows[0]) == MWUI_SKIN_NONE, "a keycap takes no focus and wears no skin");
    static const MwuiNode fill = {.kind = MWUI_FILL, .id = 9};
    MwuiBox filled[1];
    Test_Check(mwui_layout(&fill, t, (MwuiRect){0, 0, 30, 20}, 1.0f, filled, 1) == 1 && !filled[0].focusable &&
                   mwui_node_skin(&fill) == MWUI_SKIN_NONE,
               "a fill takes no focus and wears no skin");
    Test_Check(boxes[1].rect.y1 - boxes[1].rect.y0 >= 14.0f - 1e-3f, "a keycap keeps its minimum height");
    Test_Check(rows[0].fit == MWUI_FIT_CONTAIN && rows[1].fit == MWUI_FIT_COVER && rows[0].stretch == 0,
               "an image fits by containing unless it asks to cover and a node stretches only when it asks");
}

/** A caption is a low line with no skin that still takes the focus as a button, and a panel may set its own pad across. */
static void caption_lines_and_pad(void)
{
    MwuiBox boxes[3];
    const MwuiTheme *t = mwui_theme_shared();
    static const MwuiNode rows[] = {{.kind = MWUI_LABEL, .text_key = "a", .caption = 1},
                                    {.kind = MWUI_BUTTON, .id = 7, .text_key = "b", .caption = 1}};
    static const MwuiNode page = {.kind = MWUI_PANEL, .pad_x = 3.0f, MWUI_CHILDREN(rows)};
    Test_Check(mwui_layout(&page, t, (MwuiRect){0, 0, 300, 200}, 1.0f, boxes, 3) == 3, "a panel of two captions is three boxes");
    Test_Check(near(boxes[1].rect.y1 - boxes[1].rect.y0, t->spacing.caption_h) &&
                   near(boxes[2].rect.y0 - boxes[1].rect.y0, t->spacing.caption_h + t->spacing.gap),
               "captions stack at the notice line pitch");
    Test_Check(mwui_node_skin(&rows[1]) == MWUI_SKIN_NONE && boxes[2].focusable && !boxes[1].focusable,
               "a caption button wears no skin and keeps its focus");
    Test_Check(near(boxes[1].rect.x0, 3.0f) && near(boxes[1].rect.y0, t->spacing.pad),
               "a panel's own pad holds across and leaves the theme's pad down");
    static const MwuiNode deep = {.kind = MWUI_PANEL, .pad_y = 5.0f, MWUI_CHILDREN(rows)};
    Test_Check(mwui_layout(&deep, t, (MwuiRect){0, 0, 300, 200}, 1.0f, boxes, 3) == 3 && near(boxes[1].rect.y0, 5.0f) &&
                   near(boxes[1].rect.x0, t->spacing.pad),
               "a panel's own pad holds down and leaves the theme's pad across");
}

/** A page stretches the menu grid over the whole of its box, at any shape, and a page inside it shares that grid. */
static void page_cells(void)
{
    static const MwuiNode inner[] = {{.kind = MWUI_BUTTON, .id = 21, .bare = 1, .cells = {142, 111, 142, 111}}};
    static const MwuiNode nodes[] = {{.kind = MWUI_IMAGE, .id = 20, .text_key = "a", .cells = {0, 0, 142, 222}},
                                     {.kind = MWUI_PAGE, MWUI_CHILDREN(inner)},
                                     {.kind = MWUI_LABEL, .id = 22, .text_key = "b", .bare = 1, .cells = {142, 0, 142, 111}}};
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
    static const float sizes[][2] = {{1920, 1080}, {1024, 768}, {20000, 10984}, {419, 1999}, {1337, 777}, {3, 2}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        const float w = sizes[i][0], h = sizes[i][1];
        MwuiBox b[5];
        Test_Check(mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, w, h}, 1.0f, b, 5) == 5, "a page is its nodes");
        Test_Check(near(b[1].rect.x1, b[4].rect.x0) && near(b[3].rect.x0, b[1].rect.x1) && near(b[3].rect.y0, b[4].rect.y1),
                   "boxes that share a cell edge share the pixel edge, across a page inside the page");
        Test_Check(near(b[1].rect.x0, 0.0f) && near(b[1].rect.y0, 0.0f) && near(b[3].rect.x1, w) && near(b[1].rect.y1, h),
                   "the grid fills the whole page, with no 4:3 clamp");
        Test_Check(b[3].focusable && mwui_node_skin(&inner[0]) == MWUI_SKIN_NONE && !b[0].focusable,
                   "a bare button wears no skin and keeps its focus");
    }
}

/** A square page keeps its cells square at every window shape, takes the whole width up to its most, holds each child to its
 * side, gives a spare child no area while it does not fit and cuts a cut one at its two edges. */
static void square_page(void)
{
    static const MwuiWiden held = {.most = 442, .left = 102, .right = 102};
    static const MwuiWiden any = {.left = 102, .right = 20};
    static const MwuiNode inner[] = {{.kind = MWUI_IMAGE, .cells = {2, 2, 100, 217}}};
    static const MwuiNode nodes[] = {
        {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(inner)},
        {.kind = MWUI_IMAGE, .hold = MWUI_HOLD_RIGHT, .cells = {182, 2, 100, 217}},
        {.kind = MWUI_IMAGE, .cells = {91, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .spare = 1, .cells = {57, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .spare = 1, .cells = {23, 8, 34, 34}},
        {.kind = MWUI_FILL, .hold = MWUI_HOLD_SPAN, .cells = {90, 8, 105, 204}},
        {.kind = MWUI_FILL, .hold = MWUI_HOLD_LEFT_CENTRE, .cells = {85, 19, 23, 4}},
        {.kind = MWUI_FILL, .hold = MWUI_HOLD_CENTRE_RIGHT, .cells = {177, 19, 22, 4}},
        {.kind = MWUI_IMAGE, .fit = MWUI_FIT_TILE_DOWN, .cut = 1, .cells = {23, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .fit = MWUI_FIT_TILE_DOWN, .cut = 1, .cells = {227, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .fit = MWUI_FIT_TILE_DOWN, .cut = 1, .cells = {-11, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .fit = MWUI_FIT_TILE_DOWN, .cut = 1, .cells = {261, 8, 34, 34}},
        {.kind = MWUI_IMAGE, .fit = MWUI_FIT_TILE_DOWN, .cut = 1, .cells = {57, 8, 34, 34}},
    };
    const MwuiNode page = {.kind = MWUI_PAGE, .square = &held, MWUI_CHILDREN(nodes)};
    MwuiBox b[15];
    /* 400 cells across at 10 pixels a cell: the page takes them all, so its sides stand at the edges of the window. */
    Test_Check(mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, 4000, 2220}, 1.0f, b, 15) == 15, "a square page solves");
    Test_Check(near(b[2].rect.x0, 20) && near(b[2].rect.x1, 1020) && near(b[2].rect.y0, 20) && near(b[2].rect.y1, 2190),
               "a child of a page inside it takes the hold of that page and keeps its shape");
    Test_Check(near(b[3].rect.x0, 2980) && near(b[3].rect.x1, 3980), "the right side stays with the right edge");
    Test_Check(near(b[4].rect.x0, 1490) && near(b[4].rect.x1, 1830) && near(b[4].rect.y1 - b[4].rect.y0, 340),
               "a child with no hold stays in the middle and is square");
    Test_Check(near(b[5].rect.x0, 1150) && near(b[5].rect.x1, 1490) && b[6].rect.x1 <= b[6].rect.x0,
               "a spare child shows where it fits and has no area where it does not");
    Test_Check(near(b[7].rect.x0, 900) && near(b[7].rect.x1, 3110), "a span holds both edges");
    Test_Check(near(b[8].rect.x0, 850) && near(b[8].rect.x1, 1660) && near(b[9].rect.x0, 2350) && near(b[9].rect.x1, 3150),
               "a box may reach from an edge to the middle");
    /* The edges stand at cells 102 and 298. The two boxes that cross them lie at cells 81 to 115 and 285 to 319. */
    Test_Check(near(b[10].rect.x0, 1020) && near(b[10].rect.x1, 1150) && fabsf(b[10].cut_left - 21.0f / 34.0f) < 1e-4f &&
                   b[10].cut_right == 0.0f,
               "a cut child ends at the left edge and its picture loses the same share");
    Test_Check(near(b[11].rect.x0, 2850) && near(b[11].rect.x1, 2980) && fabsf(b[11].cut_right - 21.0f / 34.0f) < 1e-4f &&
                   b[11].cut_left == 0.0f,
               "and at the right edge");
    Test_Check(b[12].rect.x1 <= b[12].rect.x0 && b[13].rect.x1 <= b[13].rect.x0, "a cut child past an edge has no area");
    Test_Check(near(b[14].rect.x0, 1150) && near(b[14].rect.x1, 1490) && b[14].cut_left == 0.0f && b[14].cut_right == 0.0f &&
                   near(b[14].rect.x0, b[10].rect.x1),
               "one between the edges is whole and starts where the cut one ends");
    /* Never past its most, never wider than a window as narrow as the grid, and in the middle of a tall one. */
    const MwuiRect wide = mwui_square_box((MwuiRect){0, 0, 9000, 2220}, &held, (MwuiCells){0, 0, 0, 0}, MWUI_HOLD_LEFT);
    Test_Check(near(wide.x0, 2290), "the page stops at its most");
    const MwuiRect narrow = mwui_square_box((MwuiRect){0, 0, 2960, 2220}, &held, (MwuiCells){0, 0, 0, 0}, MWUI_HOLD_LEFT);
    Test_Check(near(narrow.x0, 0), "a window a little wider than the grid is taken whole");
    const MwuiRect tall = mwui_square_box((MwuiRect){0, 0, 284, 1000}, &any, (MwuiCells){0, 0, 284, 222}, MWUI_HOLD_CENTRE);
    Test_Check(near(tall.x0, 0) && near(tall.x1, 284) && near(tall.y0, 389) && near(tall.y1, 611), "a tall window keeps the cells square");
    const MwuiRect free_width = mwui_square_box((MwuiRect){0, 0, 4000, 2220}, &any, (MwuiCells){284, 0, 0, 0}, MWUI_HOLD_RIGHT);
    Test_Check(near(free_width.x1, 4000), "a page with no most takes every width");
}

/** The cells the bays of a page gain move and widen each child as it says, a page moves its own by as many, and a page of 4:3 or
 * one with no console keeps every box. */
static void growing_page(void)
{
    static const MwuiWiden one = {.consoles = 1, .extra = 34}, none = {0};
    static const MwuiNode inner[] = {{.kind = MWUI_IMAGE, .cells = {100, 8, 20, 20}},
                                     {.kind = MWUI_IMAGE, .grow = {.x = 0.5f}, .cells = {100, 8, 20, 20}}};
    static const MwuiNode nodes[] = {
        {.kind = MWUI_IMAGE, .hold = MWUI_HOLD_LEFT, .grow = {.w = 1.0f}, .cells = {18, 15, 34, 79}},
        {.kind = MWUI_IMAGE, .hold = MWUI_HOLD_LEFT, .grow = {.x = 1.0f}, .cells = {52, 13, 33, 83}},
        {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .grow = {.x = 0.5f}, MWUI_CHILDREN(inner)},
    };
    MwuiNode page = {.kind = MWUI_PAGE, .square = &one, MWUI_CHILDREN(nodes)};
    MwuiBox b[6];
    /* ten pixels to a cell: 316 columns are 20 past 4:3 */
    Test_Check(mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, 3160, 2220}, 1.0f, b, 6) == 6, "the page lays out");
    Test_Check(near(b[1].rect.x0, 180) && near(b[1].rect.x1, 720), "a bay widens by what it gains");
    Test_Check(near(b[2].rect.x0, b[1].rect.x1) && near(b[2].rect.x1, 1050), "and the rack beside it moves by as much");
    Test_Check(near(b[4].rect.x0, 1100) && near(b[4].rect.x1, 1300) && near(b[5].rect.x0, 1200), "a page moves what stands in it");
    static const float windows[][2] = {{2960, 2220}, {2840, 4000}};
    for (size_t i = 0; i < 2; i++) {
        Test_Check(mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, windows[i][0], windows[i][1]}, 1.0f, b, 6) == 6 &&
                       near(b[1].rect.x1, 520) && near(b[2].rect.x0, 520) && near(b[4].rect.x0, 1000) && near(b[5].rect.x0, 1000),
                   "no bay gains anything at 4:3 or in a slimmer window");
    }
    page.square = &none;
    Test_Check(mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, 3940, 2220}, 1.0f, b, 6) == 6 && near(b[1].rect.x1, 520) &&
                   near(b[2].rect.x0, 520),
               "nor on a page with no such console");
}

/** A page takes as many children as the caller has boxes for, and a stack no more than it measures. */
static void crowded_page(void)
{
    enum { CROWD = 300 };
    static MwuiNode nodes[CROWD];
    static MwuiBox b[CROWD + 1];
    for (int i = 0; i < CROWD; i++)
        nodes[i] = (MwuiNode){.kind = MWUI_IMAGE, .cells = {(float)(i % 200), 8, 1, 1}};
    MwuiNode crowd = {.kind = MWUI_PAGE, .children = nodes, .child_count = CROWD};
    const MwuiRect view = {0, 0, 2840, 2220};
    Test_Check(mwui_layout(&crowd, mwui_theme_shared(), view, 1.0f, b, CROWD + 1) == CROWD + 1 && near(b[CROWD].rect.x0, 990),
               "every child of a crowded page has its place");
    Test_Check(mwui_layout(&crowd, mwui_theme_shared(), view, 1.0f, b, CROWD) == -1, "too few boxes refuse it");
    crowd.kind = MWUI_VBOX;
    Test_Check(mwui_layout(&crowd, mwui_theme_shared(), view, 1.0f, b, CROWD + 1) == -1, "a stack so long is refused");
}

/** A pane of glass that names a width under the theme's least keeps it, and its rows are glass with it. */
static void glass_panel(void)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 1}, {.kind = MWUI_BUTTON, .id = 2}};
    static const MwuiNode stack[] = {{.kind = MWUI_PANEL, .min_w = 100, MWUI_CHILDREN(rows)}};
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(stack)};
    const MwuiTheme *t = mwui_theme_shared();
    MwuiBox b[4];
    float w = 0, h = 0;
    Test_Check(mwui_node_is_glass(&stack[0]) && !mwui_node_is_glass(&rows[0]), "the panel is the pane");
    Test_Check(mwui_measure(&root, t, 2.0f, &w, &h) && near(w, 200) &&
                   near(h, 2.0f * (2.0f * t->spacing.row_h + t->spacing.gap + 2.0f * t->spacing.pad)),
               "glass pads its rows and has no least width of a panel");
    Test_Check(mwui_layout(&root, t, (MwuiRect){0, 0, 800, 600}, 2.0f, b, 4) == 4 && near(b[1].rect.x0, 300) && near(b[1].rect.x1, 500) &&
                   b[2].focusable && near(b[2].rect.x0, 300.0f + 2.0f * t->spacing.pad) && b[2].glass && !b[0].glass,
               "glass stands in the middle and its rows keep their focus");
    Test_Check(near(mwui_panel_cross(&stack[0], t, 2.0f, 900.0f, 500.0f), 500.0f), "glass never passes the room it has");
    Test_Check(near(mwui_panel_cross(&stack[0], t, 2.0f, 900.0f, 800.0f), 2.0f * t->spacing.panel_max_w),
               "glass never passes the widest a panel grows");
}

/** The outline of an arrow has its room around the arrow, stands inside the outline of the whole row with a line free between the two,
 * and is the mirror of the one at the other end. */
static void arrow_outlines(void)
{
    static const float scales[] = {1.0f, 1.5f, 3.0f, 4.5f, 9.0f};
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        const float s = scales[i], line = mwui_outline_line(s), room = MWUI_OUTLINE_ROOM * s;
        Test_Check(line >= 1.0f && near(line, roundf(line)) && fabsf(line - MWUI_OUTLINE_LINE * s) <= 0.5f + 1e-3f, "a line is whole pixels");
        const MwuiRect row = {10.0f, 20.0f, 10.0f + 160.0f * s, 20.0f + 16.0f * s};
        const MwuiRect left = {row.x0 + 6.0f * s, row.y0 + 5.0f * s, row.x0 + 9.0f * s, row.y1 - 5.0f * s};
        const MwuiRect right = {row.x1 - 9.0f * s, left.y0, row.x1 - 6.0f * s, left.y1};
        const MwuiRect a = mwui_arrow_outline(row, left, s), b = mwui_arrow_outline(row, right, s);
        Test_Check(near(left.x0 - a.x0, room) && near(a.x1 - left.x1, room) && near(left.y0 - a.y0, room) && near(a.y1 - left.y1, room),
                   "the outline has its room on every side of the arrow");
        Test_Check(near(a.x0 - row.x0, row.x1 - b.x1) && near(a.x1 - row.x0, row.x1 - b.x0) && near(a.y0, b.y0) && near(a.y1, b.y1),
                   "both arrows have the same one");
        const MwuiRect tight = {row.x0 + 0.5f, row.y0, row.x0 + 4.0f * s, row.y1};
        const MwuiRect held = mwui_arrow_outline(row, tight, s);
        Test_Check(near(held.x0, row.x0 + 2.0f * line) && near(held.y0, row.y0 + 2.0f * line) && near(held.y1, row.y1 - 2.0f * line),
                   "an arrow at the edge keeps its outline off the one of the row");
    }
}

int main(void)
{
    arrow_outlines();
    page_cells();
    square_page();
    growing_page();
    crowded_page();
    glass_panel();
    caption_lines_and_pad();
    new_node_kinds();
    backdrop_skins();
    panels_centre_in_boxes();
    panel_cross_rules();
    cap_and_fit_nodes();
    theme_is_clean();
    audit_finds_defects();
    layout_stacks_rows();
    layout_scales_and_places();
    layout_weights_and_squeeze();
    layout_refuses();
    skins_cut_into_nine();
    hit_and_focus();
    focus_in_a_row();
    focus_in_two_columns();
    choice_and_slider_rows();
    return 0;
}
