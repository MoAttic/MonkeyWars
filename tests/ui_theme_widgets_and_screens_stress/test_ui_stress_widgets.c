/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile input and boundary cases of the widgets and the words of code/ui: the tree layout, the
 * theme audit, focus steps and pointer input, the menu lifecycle at odd frame rates, the archive
 * font, the console drawer, the keycaps and their pack, the confirm prompt and the binding editor.
 * Every refusal is the one the header names, and no input crashes. */
#include <limits.h>

#include "in_keymap.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "motech/console.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "ui/binding_menu.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/mwui_transition.h"
#include "ui/prompt_line.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "ui/ui_console.h"
#include "ui/ui_text.h"
#include "ui_stress.h"
#include "../test_text.h"

/* A value the analyzer cannot follow, for an enum argument outside its range. */
static volatile int g_nothing;

static int opaque(int value) {
    return value + g_nothing;
}

/* ---- layout ---- */

enum { BOXES = 1024 };

/* A tree that holds one of each kind of container and row. */
static const MwuiNode k_hbox_kids[] = {
    {.kind = MWUI_BUTTON, .id = 11, .weight = 1.0f},
    {.kind = MWUI_SPACER, .weight = 2.0f},
    {.kind = MWUI_BUTTON, .id = 12, .disabled = 1},
    {.kind = MWUI_BUTTON, .id = 13, .min_w = 40.0f},
};
static const MwuiNode k_grid_kids[] = {
    {.kind = MWUI_BUTTON, .id = 21}, {.kind = MWUI_BUTTON, .id = 22},
    {.kind = MWUI_BUTTON, .id = 23}, {.kind = MWUI_BUTTON, .id = 24},
    {.kind = MWUI_CHOICE, .id = 25}, {.kind = MWUI_BUTTON, .id = 26},
    {.kind = MWUI_BUTTON, .id = 27},
};
static const MwuiNode k_page_kids[] = {
    {.kind = MWUI_BUTTON, .id = 31, .cells = {10, 10, 60, 20}},
    {.kind = MWUI_BUTTON, .id = 32, .cells = {100, 150, 60, 20}},
    {.kind = MWUI_IMAGE, .text_key = "k", .cells = {0, 0, MWUI_PAGE_COLUMNS, MWUI_PAGE_ROWS}},
};
static const MwuiNode k_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "t"},
    {.kind = MWUI_BUTTON, .id = 1},
    {.kind = MWUI_SLIDER, .id = 2},
    {.kind = MWUI_CHOICE, .id = 3},
    {.kind = MWUI_TABS, .id = 4},
    {.kind = MWUI_TEXT_ENTRY, .id = 5, .caption = 1},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_hbox_kids)},
    {.kind = MWUI_GRID, .columns = 3, MWUI_CHILDREN(k_grid_kids)},
    {.kind = MWUI_PAGE, .weight = 1.0f, MWUI_CHILDREN(k_page_kids)},
    {.kind = MWUI_BAR, .id = 6},
    {.kind = MWUI_BUTTON, .id = 7, .strap = 1},
};
static const MwuiNode k_tree = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_rows)};

static bool id_is_focusable(const MwuiBox *boxes, int count, int id) {
    for (int i = 0; i < count; ++i)
        if (boxes[i].focusable && boxes[i].node->id == id)
            return true;
    return false;
}

/* Walks every focus step, hit and input over solved boxes, however strange their rectangles are. */
static void walk_boxes(const MwuiBox *boxes, int count) {
    for (int i = 0; i < count; ++i) {
        for (int dir = MWUI_DIR_UP; dir <= MWUI_DIR_RIGHT; ++dir) {
            const int from = boxes[i].node->id;
            const int to = mwui_focus_step(boxes, count, from, (MwuiDir)dir);
            check(to == 0 || id_is_focusable(boxes, count, to),
                  "a step from %d lands on a row, got %d", from, to);
        }
    }
    MoTechPointerBox solved[BOXES];
    const int n = mwui_pointer_boxes(boxes, count, mwui_theme_shared(), 1.0f, solved, BOXES);
    check(n >= 0 && n <= count, "pointer boxes of %d boxes: %d", count, n);
    for (size_t a = 0; a < HOSTILE_COUNT; ++a)
        for (size_t b = 0; b < HOSTILE_COUNT; ++b) {
            const int hit = mwui_hit(boxes, count, k_hostile[a], k_hostile[b]);
            check(hit == 0 || id_is_focusable(boxes, count, hit), "a hit is a row, got %d", hit);
        }
    MwuiNav nav;
    mwui_nav_init(&nav, boxes, count);
    for (int i = 0; i < 400; ++i) {
        const MwuiInput input = (MwuiInput)random_below((uint32_t)MWUI_IN_OPTIONS + 1u);
        const MwuiAction action =
            mwui_nav_input(&nav, boxes, count, input, k_hostile[random_below(HOSTILE_COUNT)],
                           k_hostile[random_below(HOSTILE_COUNT)]);
        check(nav.focus == 0 || id_is_focusable(boxes, count, nav.focus),
              "the focus stays on a row, got %d", nav.focus);
        check(action.kind != MWUI_ACT_ACTIVATE || id_is_focusable(boxes, count, action.id),
              "an accept names a row");
        check(action.kind != MWUI_ACT_ADJUST || action.delta == 1 || action.delta == -1,
              "a turn is by one");
        (void)mwui_nav_take_events(&nav);
    }
}

static bool finite_rect(MwuiRect r) {
    return isfinite(r.x0) && isfinite(r.y0) && isfinite(r.x1) && isfinite(r.y1);
}

/* Every box is finite and inside the box that holds it, outside a page, whose cells are free. */
/* A tree larger than its view is only held to finite boxes: a border or a grid gap wider than the
 * room puts children outside their parent. */
static void check_nesting(const MwuiBox *boxes, int count, float slack, const char *what,
                          bool fits) {
    int parents[40] = {0};
    for (int i = 0; i < count; ++i) {
        const MwuiRect r = boxes[i].rect;
        const int depth = boxes[i].depth;
        check(finite_rect(r), "%s: box %d is finite", what, i);
        parents[depth] = i;
        if (depth == 0)
            continue;
        const MwuiBox *p = &boxes[parents[depth - 1]];
        check(!fits || p->node->kind == MWUI_PAGE ||
                  (r.x0 >= p->rect.x0 - slack && r.y0 >= p->rect.y0 - slack &&
                   r.x1 <= p->rect.x1 + slack && r.y1 <= p->rect.y1 + slack),
              "%s: box %d stays in its parent", what, i);
    }
}

static void layout_over_viewports(void) {
    static const TestMatrixSize extra[] = {
        {1, 1, "1x1"}, {1, 20000, "1x20000"}, {20000, 1, "20000x1"}};
    static MwuiBox boxes[BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const size_t total = TEST_MATRIX_SIZE_COUNT + sizeof extra / sizeof extra[0];
    for (size_t i = 0; i < total; ++i) {
        const TestMatrixSize *size =
            i < TEST_MATRIX_SIZE_COUNT ? &test_matrix_sizes[i] : &extra[i - TEST_MATRIX_SIZE_COUNT];
        const float w = (float)size->width, h = (float)size->height;
        const float fit = fminf(w / theme->design_w, h / theme->design_h);
        const float scales[] = {fit, fit * 0.25f, 1.0f, 1.0e-45f, FLT_MIN, 8.0f};
        for (size_t s = 0; s < sizeof scales / sizeof scales[0]; ++s) {
            const int n =
                mwui_layout(&k_tree, theme, (MwuiRect){0, 0, w, h}, scales[s], boxes, BOXES);
            check(n == 26, "%s at scale %g solves every node, got %d", size->label,
                  (double)scales[s], n);
            float need_w = 0.0f, need_h = 0.0f;
            check(mwui_measure(&k_tree, theme, scales[s], &need_w, &need_h), "%s measures",
                  size->label);
            const bool fits = need_w <= w && need_h <= h;
            check(s != 1 || size->width < 320 || size->height < 240 || fits,
                  "%s holds the tree at a quarter of its fit", size->label);
            check_nesting(boxes, n, 0.02f, size->label, fits);
            if (s == 0)
                walk_boxes(boxes, n);
        }
    }
}

static void layout_refusals(void) {
    static MwuiBox boxes[BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiRect view = {0, 0, 640, 480};
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        float w = -1.0f, h = -1.0f;
        const bool usable = isfinite(v) && v > 0.0f;
        const int n = mwui_layout(&k_tree, theme, view, v, boxes, BOXES);
        check(usable ? n == 26 : n == -1, "scale %g: %d", (double)v, n);
        check(mwui_measure(&k_tree, theme, v, &w, &h) == usable, "measure at scale %g", (double)v);
        check(mwui_panel_cross(&k_tree, theme, v, 100.0f, 200.0f) >= 0.0f,
              "panel cross at scale %g", (double)v);
        (void)mwui_panel_cross(&k_tree, theme, 1.0f, v, v);
        (void)mwui_slider_track(theme, v, v);
        (void)mwui_page_box((MwuiRect){v, v, v, v}, (MwuiCells){v, v, v, v});
        for (int edge = 0; edge < 4; ++edge) {
            float e[4] = {0, 0, 640, 480};
            e[edge] = v;
            const MwuiRect r = {e[0], e[1], e[2], e[3]};
            const int got = mwui_layout(&k_tree, theme, r, 1.0f, boxes, BOXES);
            check(isfinite(v) && r.x1 > r.x0 && r.y1 > r.y0 ? got == 26 : got == -1,
                  "view edge %d at %g: %d", edge, (double)v, got);
        }
    }
    check(mwui_layout(nullptr, theme, view, 1.0f, boxes, BOXES) == -1, "no tree");
    check(mwui_layout(&k_tree, nullptr, view, 1.0f, boxes, BOXES) == -1, "no theme");
    check(mwui_layout(&k_tree, theme, view, 1.0f, nullptr, BOXES) == -1, "no boxes");
    check(mwui_layout(&k_tree, theme, view, 1.0f, boxes, 25) == -1, "one box short");
    check(mwui_layout(&k_tree, theme, view, 1.0f, boxes, 26) == 26, "just enough boxes");
    check(mwui_layout(&k_tree, theme, view, 1.0f, boxes, INT_MIN) == -1, "a negative capacity");
    float w, h;
    check(!mwui_measure(nullptr, theme, 1.0f, &w, &h) &&
              !mwui_measure(&k_tree, nullptr, 1.0f, &w, &h) &&
              !mwui_measure(&k_tree, theme, 1.0f, nullptr, &h) &&
              !mwui_measure(&k_tree, theme, 1.0f, &w, nullptr),
          "measure refuses a missing argument");
    check(mwui_panel_cross(nullptr, theme, 1.0f, 1.0f, 1.0f) == 0.0f, "panel cross of nothing");
    check(mwui_node_skin(nullptr) == MWUI_SKIN_NONE, "the skin of nothing");
    check(mwui_focus_first(nullptr, 5) == 0 && mwui_focus_step(nullptr, 5, 1, MWUI_DIR_UP) == 0,
          "no boxes, no focus");
    check(mwui_hit(nullptr, 5, 0, 0) == 0, "no boxes, no hit");
    MoTechPointerBox solved[4];
    check(mwui_pointer_boxes(nullptr, 1, theme, 1.0f, solved, 4) == -1,
          "pointer boxes of no boxes");
    check(mwui_pointer_boxes(nullptr, 0, theme, 1.0f, solved, 4) == 0,
          "pointer boxes of an empty list");
    check(mwui_pointer_boxes(boxes, -1, theme, 1.0f, solved, 4) == -1, "a negative count");
    check(mwui_pointer_boxes(boxes, 26, theme, 1.0f, solved, 4) == -1, "too small a pointer list");
    check(mwui_pointer_boxes(boxes, 26, theme, 1.0f, nullptr, 4) == -1, "no pointer list");
    check(mwui_pointer_boxes(boxes, 26, theme, NAN, solved, 4) == -1, "a theme with no scale");
}

static void layout_shapes(void) {
    static MwuiBox boxes[BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiRect view = {0, 0, 640, 480};
    static MwuiNode deep[40];
    for (int i = 0; i < 39; ++i)
        deep[i] = (MwuiNode){.kind = MWUI_VBOX, .children = &deep[i + 1], .child_count = 1};
    deep[39] = (MwuiNode){.kind = MWUI_BUTTON, .id = 1};
    check(mwui_layout(&deep[39 - 32], theme, view, 1.0f, boxes, BOXES) == 33,
          "32 levels below the root solve");
    check(mwui_layout(&deep[39 - 33], theme, view, 1.0f, boxes, BOXES) == -1, "33 levels do not");
    static MwuiNode cycle;
    cycle = (MwuiNode){.kind = MWUI_VBOX, .children = &cycle, .child_count = 1};
    check(mwui_layout(&cycle, theme, view, 1.0f, boxes, BOXES) == -1,
          "a tree that holds itself is refused");
    static MwuiNode many[129];
    for (int i = 0; i < 129; ++i)
        many[i] = (MwuiNode){.kind = MWUI_BUTTON, .id = i + 1};
    MwuiNode wide = {.kind = MWUI_VBOX, .children = many, .child_count = 128};
    check(mwui_layout(&wide, theme, view, 1.0f, boxes, BOXES) == 129, "128 children solve");
    check_nesting(boxes, 129, 0.02f, "128 rows", true);
    wide.child_count = 129;
    check(mwui_layout(&wide, theme, view, 1.0f, boxes, BOXES) == -1, "129 children do not");
    wide.child_count = -5;
    check(mwui_layout(&wide, theme, view, 1.0f, boxes, BOXES) == 1,
          "a negative child count holds nothing");
    MwuiNode grid = {.kind = MWUI_GRID, .children = many, .child_count = 7, .columns = 0};
    check(mwui_layout(&grid, theme, view, 1.0f, boxes, BOXES) == -1, "a grid of no columns");
    grid.columns = -3;
    check(mwui_layout(&grid, theme, view, 1.0f, boxes, BOXES) == -1, "a grid of negative columns");
    grid.columns = INT_MAX / 2;
    check(mwui_layout(&grid, theme, view, 1.0f, boxes, BOXES) == 8, "more columns than children");
    grid.columns = 2;
    grid.child_count = 0;
    check(mwui_layout(&grid, theme, view, 1.0f, boxes, BOXES) == 1, "an empty grid");
    const MwuiNode columns_on_box = {.kind = MWUI_VBOX, .columns = 2};
    check(mwui_layout(&columns_on_box, theme, view, 1.0f, boxes, BOXES) == -1, "columns on a box");

    /* More rows than a hit reads answer none. */
    static MwuiNode groups[4];
    for (int i = 0; i < 4; ++i)
        groups[i] = (MwuiNode){.kind = MWUI_VBOX, .children = many, .child_count = 128};
    const MwuiNode crowd = {.kind = MWUI_HBOX, MWUI_CHILDREN(groups)};
    const int n = mwui_layout(&crowd, theme, view, 1.0f, boxes, BOXES);
    check(n == 517, "512 rows solve, got %d", n);
    check(mwui_hit(boxes, n, 10.0f, 1.0f) == 0, "a list past the hit limit hits nothing");
    MwuiNav nav = {0};
    MwuiAction out;
    const MoTechPointerEvent move = {.serial = 1, .kind = MOTECH_POINTER_MOVE, .point = {1, 1}};
    check(mwui_nav_pointer(&nav, boxes, n, theme, 1.0f, &move, &out) == MOTECH_ERR_INVALID,
          "a pointer over too many boxes");
}

/* Each float a node or a theme holds takes each hostile value: the solve answers a count or a
 * refusal, never a crash. */
static void hostile_floats(void) {
    static MwuiBox boxes[BOXES];
    const MwuiRect view = {0, 0, 1337, 777};
    for (int field = 0; field < 8; ++field)
        for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
            const float v = k_hostile[i];
            MwuiNode rows[3] = {{.kind = MWUI_BUTTON, .id = 1},
                                {.kind = MWUI_SLIDER, .id = 2},
                                {.kind = MWUI_SPACER, .weight = 1}};
            MwuiNode root = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
            switch (field) {
            case 0:
                rows[0].min_w = v;
                break;
            case 1:
                rows[0].min_h = v;
                break;
            case 2:
                rows[0].weight = v;
                break;
            case 3:
                rows[2].weight = v;
                rows[1].weight = v;
                break;
            case 4:
                root.pad_x = v;
                break;
            case 5:
                root.min_w = v;
                root.min_h = v;
                break;
            case 6:
                rows[1].min_h = v;
                rows[1].weight = 1.0f;
                break;
            default:
                root.kind = MWUI_PAGE;
                rows[0].cells = (MwuiCells){v, v, v, v};
                break;
            }
            const int n = mwui_layout(&root, mwui_theme_shared(), view, 1.0f, boxes, BOXES);
            check(n == 4, "field %d at %g solves, got %d", field, (double)v, n);
            walk_boxes(boxes, n > 0 ? n : 0);
        }
    for (int field = 0; field < 9; ++field)
        for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
            MwuiTheme theme = *mwui_theme_shared();
            float *const spacing[] = {
                &theme.spacing.pad,         &theme.spacing.gap,         &theme.spacing.row_h,
                &theme.spacing.caption_h,   &theme.spacing.slider_w,    &theme.spacing.scroll_w,
                &theme.spacing.panel_min_w, &theme.spacing.panel_max_w, &theme.spacing.font_px};
            *spacing[field] = k_hostile[i];
            const int n = mwui_layout(&k_tree, &theme, view, 2.0f, boxes, BOXES);
            check(n == 26, "spacing %d at %g solves, got %d", field, (double)k_hostile[i], n);
            walk_boxes(boxes, n > 0 ? n : 0);
            const int defects = mwui_theme_audit(&theme, nullptr, 0);
            if (!(k_hostile[i] > 0.0f) && field != 7)
                check(defects > 0, "spacing %d at %g is a defect", field, (double)k_hostile[i]);
        }
}

static void theme_audit(void) {
    char report[4096];
    const MwuiTheme *shared = mwui_theme_shared();
    check(mwui_theme_audit(shared, report, sizeof report) == 0 && report[0] == '\0',
          "the shared theme is clean");
    check(mwui_theme_audit(nullptr, report, sizeof report) == 1 && report[0] != '\0',
          "no theme is one defect");
    check(mwui_theme_audit(nullptr, nullptr, 0) == 1, "no theme and no report");
    check(mwui_theme_skin(nullptr, MWUI_SKIN_BUTTON) == nullptr, "no theme, no skin");
    check(mwui_theme_skin(shared, MWUI_SKIN_NONE) == nullptr &&
              mwui_theme_skin(shared, (MwuiSkin)opaque(-1)) == nullptr &&
              mwui_theme_skin(shared, MWUI_SKIN_COUNT) == nullptr &&
              mwui_theme_skin(shared, (MwuiSkin)opaque(INT_MAX)) == nullptr,
          "no skin outside the table");
    static MwuiTheme broken;
    memset(&broken, 0, sizeof broken);
    const int all = mwui_theme_audit(&broken, report, sizeof report);
    check(all > MWUI_SKIN_COUNT, "an empty theme is full of defects, got %d", all);
    for (int cap = -1; cap <= 64; ++cap) {
        char small[66];
        memset(small, 'x', sizeof small);
        check(mwui_theme_audit(&broken, small, cap) == all,
              "the count does not depend on the report");
        check(cap <= 0 || memchr(small, '\0', (size_t)cap) != nullptr,
              "a report of %d bytes ends inside them", cap);
        check(small[cap < 0 ? 0 : cap] == 'x', "a report of %d bytes writes no further", cap);
    }
}

/* ---- lifecycle ---- */

static void transitions(void) {
    for (int motion = MWUI_MOTION_EXPAND; motion < MWUI_MOTION_COUNT; ++motion) {
        MwuiTransition t;
        check(mwui_transition_init(&t, (MwuiMotion)motion) == MOTECH_OK, "motion %d starts", motion);
        for (int closing = 0; closing < 2; ++closing) {
            (void)(closing ? mwui_transition_close(&t) : mwui_transition_open(&t));
            int ticks = 0;
            while (mwui_transition_step(&t) == 0 && ticks < 400)
                ++ticks;
            check(ticks < 400, "motion %d ends", motion);
            check(mwui_transition_pose(&t).visible == !closing, "motion %d ends the way it went", motion);
        }
    }
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT + 1; ++r) {
        const unsigned hz = r < TEST_MATRIX_RATE_COUNT ? test_matrix_rates[r].hz : 1u;
        MwuiTransition now, before;
        check(mwui_transition_init(&now, MWUI_MOTION_EXPAND) == MOTECH_OK, "a panel starts");
        check(mwui_transition_open(&now) == MWUI_EVENT_OPEN_SOUND &&
                  mwui_transition_open(&now) == 0,
              "one open sound");
        before = now;
        int opened = 0, closed = 0;
        double since = 0.0;
        for (unsigned frame = 0; frame < hz * 3u; ++frame) {
            since += 30.0 / (double)hz;
            while (since >= 1.0) {
                since -= 1.0;
                before = now;
                const int events = mwui_transition_step(&now);
                opened += ((unsigned)events & (unsigned)MWUI_EVENT_OPENED) != 0;
                closed += ((unsigned)events & (unsigned)MWUI_EVENT_CLOSED) != 0;
                if ((unsigned)events & (unsigned)MWUI_EVENT_OPENED)
                    check(mwui_transition_close(&now) == MWUI_EVENT_CLOSE_SOUND,
                          "one close sound at %u Hz", hz);
            }
            const MwuiPose at = mwui_transition_at(&before, &now, since);
            check(at.x >= 0.0f && at.x <= 1.2f && at.y >= 0.0f && at.y <= 1.2001f,
                  "the blend stays in range at %u Hz", hz);
        }
        check(opened == 1 && closed == 1 && !mwui_transition_pose(&now).visible,
              "%u Hz opens and closes once", hz);
    }
    MwuiTransition a, b;
    check(mwui_transition_init(&a, MWUI_MOTION_EXPAND) == MOTECH_OK &&
              mwui_transition_init(&b, MWUI_MOTION_EXPAND) == MOTECH_OK,
          "two panels start");
    mwui_transition_show(&b);
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const MwuiPose at = mwui_transition_at(&a, &b, (double)k_hostile[i]);
        check(at.x >= 0.0f && at.x <= 1.0f, "phase %g is clamped", (double)k_hostile[i]);
    }
    check(!mwui_transition_at(nullptr, &b, 0.5).visible, "a blend of nothing is closed");
    check(mwui_transition_init(nullptr, MWUI_MOTION_EXPAND) == MOTECH_ERR_INVALID, "no panel starts");
    mwui_transition_show(nullptr);
    check(!mwui_transition_open(nullptr) && !mwui_transition_close(nullptr) &&
              !mwui_transition_step(nullptr) && !mwui_transition_pose(nullptr).visible,
          "no panel, no event");
}

static void pointer_stream(void) {
    static MwuiBox boxes[BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const int n = mwui_layout(&k_tree, theme, (MwuiRect){0, 0, 1337, 777}, 3.0f, boxes, BOXES);
    MwuiNav nav = {0};
    MwuiAction out;
    MoTechPointerEvent e = {.serial = 5, .kind = MOTECH_POINTER_MOVE, .point = {1, 1}};
    check(mwui_nav_pointer(nullptr, boxes, n, theme, 3.0f, &e, &out) == MOTECH_ERR_INVALID,
          "no nav");
    check(mwui_nav_pointer(&nav, nullptr, n, theme, 3.0f, &e, &out) == MOTECH_ERR_INVALID,
          "no boxes");
    check(mwui_nav_pointer(&nav, boxes, 0, theme, 3.0f, &e, &out) == MOTECH_ERR_INVALID,
          "no count");
    check(mwui_nav_pointer(&nav, boxes, n, nullptr, 3.0f, &e, &out) == MOTECH_ERR_INVALID,
          "no theme");
    check(mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, nullptr, &out) == MOTECH_ERR_INVALID,
          "no event");
    check(mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, &e, nullptr) == MOTECH_ERR_INVALID,
          "no out");
    check(mwui_nav_pointer(&nav, boxes, n, theme, NAN, &e, &out) == MOTECH_ERR_INVALID, "no scale");
    check(mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, &e, &out) == MOTECH_OK, "a move");
    check(mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, &e, &out) == MOTECH_ERR_EXISTS,
          "a replayed serial");
    e.serial = 6;
    e.point.x = NAN;
    check(mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, &e, &out) == MOTECH_ERR_INVALID &&
              out.kind == MWUI_ACT_NONE,
          "a point that is no number");
    uint64_t serial = 100;
    for (int i = 0; i < 4000; ++i) {
        e = (MoTechPointerEvent){
            .serial = ++serial,
            .kind = (MoTechPointerEventKind)random_below((uint32_t)MOTECH_POINTER_BACK + 1u),
            .button = MOTECH_POINTER_PRIMARY,
            .point = {(float)random_below(1400), (float)random_below(800)},
            .wheel = (int)random_below(3) - 1};
        const int status = mwui_nav_pointer(&nav, boxes, n, theme, 3.0f, &e, &out);
        check(status <= MOTECH_OK, "a pointer status");
        check(out.kind != MWUI_ACT_LEVEL || (out.level >= 0.0f && out.level <= 1.0f),
              "a level from 0 to 1");
        check(nav.focus == 0 || id_is_focusable(boxes, n, nav.focus), "the pointer focuses a row");
    }
    mwui_nav_init(nullptr, boxes, n);
    check(mwui_nav_take_events(nullptr) == 0, "no nav, no events");
    check(mwui_nav_input(nullptr, boxes, n, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE,
          "input with no nav");
    check(mwui_nav_input(&nav, boxes, -1, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE,
          "input with no boxes");
}

/* ---- words ---- */

static UI_Font bound_font(void) {
    UI_Font font;
    const UI_FontMetrics metrics = font_metrics();
    check(UI_FontInit(&font, g_font_banks, &metrics) == MOTECH_OK, "the font binds");
    return font;
}

static void font_records(void) {
    uint8_t bytes[UI_FONT_METRICS_BYTES + 1] = {0};
    UI_FontMetrics m;
    check(UI_FontMetricsDecode(nullptr, UI_FONT_METRICS_BYTES, &m) == MOTECH_ERR_INVALID,
          "no bytes");
    check(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES, nullptr) == MOTECH_ERR_INVALID,
          "no record");
    static const size_t sizes[] = {0, 1, UI_FONT_METRICS_BYTES - 1, UI_FONT_METRICS_BYTES + 1,
                                   SIZE_MAX};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        check(UI_FontMetricsDecode(bytes, sizes[i], &m) == MOTECH_ERR_FORMAT, "size %zu", sizes[i]);
    static const int16_t edges[] = {INT16_MIN, -1, 0, 1, 16, 17, INT16_MAX};
    for (size_t h = 0; h < sizeof edges / sizeof edges[0]; ++h)
        for (size_t b = 0; b < sizeof edges / sizeof edges[0]; ++b) {
            const uint16_t line = (uint16_t)edges[h], banks = (uint16_t)edges[b];
            bytes[194] = (uint8_t)line, bytes[195] = (uint8_t)(line >> 8u);
            bytes[198] = (uint8_t)banks, bytes[199] = (uint8_t)(banks >> 8u);
            const bool good = edges[h] > 0 && edges[b] >= 1 && edges[b] <= 16;
            check(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES, &m) ==
                      (good ? MOTECH_OK : MOTECH_ERR_FORMAT),
                  "line %d banks %d", edges[h], edges[b]);
        }
    UI_Font font = bound_font();
    UI_FontMetrics metrics = font_metrics();
    check(UI_FontInit(nullptr, g_font_banks, &metrics) == MOTECH_ERR_INVALID &&
              UI_FontInit(&font, nullptr, &metrics) == MOTECH_ERR_INVALID &&
              UI_FontInit(&font, g_font_banks, nullptr) == MOTECH_ERR_INVALID,
          "a missing argument");
    static const MoTechImage odd[] = {{0, 60, g_font_pixels},
                                      {128, 0, g_font_pixels},
                                      {127, 60, g_font_pixels},
                                      {128, 59, g_font_pixels},
                                      {1, 1, g_font_pixels}};
    metrics.bank_count = 1;
    for (size_t i = 0; i < sizeof odd / sizeof odd[0]; ++i) {
        const MoTechImage *const banks[1] = {&odd[i]};
        check(UI_FontInit(&font, banks, &metrics) == MOTECH_ERR_FORMAT, "atlas %zu is no grid", i);
    }
    metrics.widths[95] = 9;
    check(UI_FontInit(&font, g_font_banks, &metrics) == MOTECH_ERR_FORMAT,
          "a glyph wider than its cell");
    check(UI_FontInit(&font, font.banks, &font.metrics) == MOTECH_OK,
          "a font binds to itself again");
}

static void text_measure_and_layout(void) {
    const UI_Font font = bound_font();
    check(UI_TextMeasure(&font, "", 10.0f) == 0.0f, "an empty line is 0");
    check(UI_TextMeasure(&font, "AB", 10.0f) == 13.0f, "two glyphs and one space");
    check(UI_TextMeasure(&font, "AB\0CD", 10.0f) == 13.0f, "a line ends at its NUL");
    static const char *const bad[] = {"\x01",     "a\nb",        "\x1f",         "\xff\xfe",
                                      "\xc0\xaf", "caf\xc3\xa9", "\xed\xa0\x80", "\x80"};
    float left, scale, gh, top;
    const UI_TextBox room = {0, 0, 1000, 10};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        check(UI_TextMeasure(&font, bad[i], 10.0f) < 0.0f, "bytes %zu measure nothing", i);
        check(UI_TextLayout(&font, bad[i], room, UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
                  MOTECH_ERR_FORMAT,
              "bytes %zu do not lay out", i);
    }
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        const float w = UI_TextMeasure(&font, "Monkey", v);
        check(isfinite(v) && v > 0.0f ? w >= 0.0f : w < 0.0f, "glyph height %g measures %g",
              (double)v, (double)w);
    }
    check(UI_TextMeasure(nullptr, "a", 1.0f) < 0.0f && UI_TextMeasure(&font, nullptr, 1.0f) < 0.0f,
          "nothing to measure");
    static const float edge[] = {0,        1,         -1,       20000,   10984,   NAN,
                                 INFINITY, -INFINITY, 1.0e-45f, FLT_MAX, -FLT_MAX};
    const size_t edges = sizeof edge / sizeof edge[0];
    for (size_t a = 0; a < edges; ++a)
        for (size_t b = 0; b < edges; ++b)
            for (size_t c = 0; c < edges; ++c)
                for (size_t d = 0; d < edges; ++d) {
                    const UI_TextBox box = {edge[a], edge[b], edge[c], edge[d]};
                    const int status =
                        UI_TextLayout(&font, "A", box, UI_TEXT_CENTRE, &left, &scale, &gh, &top);
                    check(status == MOTECH_OK || status == MOTECH_ERR_INVALID ||
                              status == MOTECH_ERR_FULL,
                          "box %zu %zu %zu %zu: %d", a, b, c, d, status);
                    if (status == MOTECH_OK && a < 5 && b < 5 && c < 5 && d < 5)
                        check(isfinite(left) && isfinite(top) && scale > 0.0f,
                              "a laid line is finite");
                }
    UI_Font empty = {0};
    check(UI_TextLayout(&empty, "A", room, UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
              MOTECH_ERR_INVALID,
          "an unbound font");
    check(UI_TextLayout(&font, "", room, UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
              MOTECH_ERR_INVALID,
          "an empty line");
    check(UI_TextLayout(&font, "A", room, (UI_TextAlign)99, &left, &scale, &gh, &top) ==
              MOTECH_ERR_INVALID,
          "no align");
    check(UI_TextLayout(&font, "A", room, UI_TEXT_LEFT, nullptr, &scale, &gh, &top) ==
              MOTECH_ERR_INVALID,
          "no out");
}

static void text_emit(void) {
    const UI_Font font = bound_font();
    Drawn drawn;
    MoTechRendererApi r = fake_renderer(&drawn);
    const MoTechColor white = {255, 255, 255, 255};
    const UI_TextBox room = {0, 0, 1337, 10};
    check(UI_TextEmit(nullptr, &r, "a", room, UI_TEXT_LEFT, white) == MOTECH_ERR_INVALID,
          "no font");
    check(UI_TextEmit(&font, nullptr, "a", room, UI_TEXT_LEFT, white) == MOTECH_ERR_INVALID,
          "no renderer");
    check(UI_TextEmit(&font, &r, nullptr, room, UI_TEXT_LEFT, white) == MOTECH_ERR_INVALID,
          "no line");
    check(UI_TextEmit(&font, &r, "", room, UI_TEXT_LEFT, white) == MOTECH_OK && drawn.quads == 0,
          "an empty line draws none");
    check(UI_TextEmitStyle(&font, &r, "a", room, UI_TEXT_LEFT, (UI_FontStyle)opaque(2), white) ==
                  MOTECH_ERR_INVALID &&
              UI_TextEmitStyle(&font, &r, "a", room, UI_TEXT_LEFT, (UI_FontStyle)opaque(-1),
                               white) == MOTECH_ERR_INVALID &&
              UI_TextEmitStyle(&font, &r, "a", room, UI_TEXT_LEFT, UI_FONT_STYLE_LAST, white) ==
                  MOTECH_ERR_INVALID,
          "no bank for the style");
    check(UI_TextEmit(&font, &r, "A B", room, UI_TEXT_RIGHT, white) == MOTECH_OK &&
              drawn.quads == 2,
          "a space draws none");
    drawn.refuse_after = drawn.quads + 1;
    check(UI_TextEmit(&font, &r, "ABC", room, UI_TEXT_LEFT, white) == MOTECH_ERR_FULL,
          "a refused quad is the answer");
    drawn.refuse_after = -1;

    static char huge[20001];
    memset(huge, 'W', sizeof huge - 1);
    check(UI_TextEmit(&font, &r, huge, room, UI_TEXT_LEFT, white) == MOTECH_ERR_FULL,
          "a huge line does not fit");
    check(UI_TextMeasure(&font, huge, 10.0f) == 20000.0f * 7.0f - 1.0f, "and still measures");
    static const size_t lengths[] = {0, 1, 254, 255, 256, 257, 20000};
    static const UI_TextBox boxes[] = {
        {0, 0, 1, 1},      {0, 0, 1, 10},     {0, 0, 40, 10},          {0, 0, 1337, 777},
        {0, 0, 419, 1999}, {0, 0, 20000, 10}, {0, 0, 1.0e30f, 1.0e-3f}};
    for (size_t l = 0; l < sizeof lengths / sizeof lengths[0]; ++l)
        for (size_t b = 0; b < sizeof boxes / sizeof boxes[0]; ++b)
            for (int tail = 0; tail < 2; ++tail) {
                char *line = malloc(lengths[l] + 1);
                for (size_t i = 0; i < lengths[l]; ++i)
                    line[i] = (char)(1 + random_below(255));
                line[lengths[l]] = '\0';
                const long before = drawn.quads;
                const int status =
                    UI_TextEmitClipped(&font, &r, line, boxes[b], UI_TEXT_CENTRE, white, tail != 0);
                check(status == MOTECH_OK, "clipped %zu into box %zu: %d", lengths[l], b, status);
                check(drawn.quads - before <= (long)UI_TEXT_CLIP_MAX - 1,
                      "never more than the clip limit");
                free(line);
            }
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        const UI_TextBox box = {0, 0, v, v};
        const int status = UI_TextEmitClipped(&font, &r, "clip", box, UI_TEXT_LEFT, white, false);
        check(isfinite(v) && v > 0.0f ? status == MOTECH_OK : status == MOTECH_ERR_INVALID,
              "clip box %g: %d", (double)v, status);
    }
    check(UI_TextEmitClipped(&font, &r, nullptr, room, UI_TEXT_LEFT, white, false) ==
              MOTECH_ERR_INVALID,
          "no line");
    check(drawn.unfinite == 0, "every glyph quad is finite");
}

/* ---- console ---- */

static void console_drawer(void) {
    UI_Assets *assets = borrowed_assets();
    MoTechConsole *console = motech_console_create(motech_engine_cvars(InTest_Engine()));
    Drawn drawn;
    MoTechRendererApi r = fake_renderer(&drawn);
    check(console != nullptr, "a console");
    check(UI_ConsoleEmit(assets, &r, console, 640, 480, 240) == MOTECH_OK && drawn.slices == 0,
          "closed draws nothing");
    motech_console_set_open(console, true);
    check(UI_ConsoleEmit(nullptr, &r, console, 640, 480, 240) == MOTECH_ERR_INVALID &&
              UI_ConsoleEmit(assets, nullptr, console, 640, 480, 240) == MOTECH_ERR_INVALID &&
              UI_ConsoleEmit(assets, &r, nullptr, 640, 480, 240) == MOTECH_ERR_INVALID,
          "a missing argument");
    MoTechRendererApi half = r;
    half.draw_9slice = nullptr;
    check(UI_ConsoleEmit(assets, &half, console, 640, 480, 240) == MOTECH_ERR_INVALID,
          "half a renderer");
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        if (isfinite(v) && v > 0.0f)
            continue;
        check(UI_ConsoleEmit(assets, &r, console, v, 480, 240) == MOTECH_ERR_INVALID &&
                  UI_ConsoleEmit(assets, &r, console, 640, v, 240) == MOTECH_ERR_INVALID &&
                  UI_ConsoleEmit(assets, &r, console, 640, 480, v) == MOTECH_ERR_INVALID,
              "a size of %g", (double)v);
    }
    static char line[2048];
    memset(line, 'm', sizeof line - 1);
    for (int i = 0; i < 600; ++i) {
        motech_console_log(console, i % 3 == 0 ? "" : i % 3 == 1 ? "bad \xff\xfe\x01 bytes" : line);
    }
    for (int typed = 0; typed < 2; ++typed) {
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT + 1; ++s) {
            const float w = s < TEST_MATRIX_SIZE_COUNT ? (float)test_matrix_sizes[s].width : 1.0f;
            const float h = s < TEST_MATRIX_SIZE_COUNT ? (float)test_matrix_sizes[s].height : 1.0f;
            const int status = UI_ConsoleEmit(assets, &r, console, w, h, 240);
            check(status == MOTECH_OK, "drawer at %g by %g: %d", (double)w, (double)h, status);
        }
        motech_console_input_text(console, line);
        motech_console_input_text(console, "\xc3 \xff");
    }
    check(drawn.unfinite == 0, "every console draw is finite");
    static const float extremes[] = {1.0e-45f, FLT_MIN, 1.0e30f};
    for (size_t i = 0; i < 3; ++i)
        for (int axis = 0; axis < 3; ++axis) {
            float size[3] = {640, 480, 240};
            size[axis] = extremes[i];
            const int status = UI_ConsoleEmit(assets, &r, console, size[0], size[1], size[2]);
            check(status == MOTECH_OK || status == MOTECH_ERR_INVALID,
                  "drawer with axis %d at %g: %d", axis, (double)extremes[i], status);
        }
    drawn.refuse_after = drawn.quads + drawn.slices;
    check(UI_ConsoleEmit(assets, &r, console, 640, 480, 240) == MOTECH_ERR_FULL,
          "a refused draw is the answer");
    motech_console_destroy(console);
    UI_AssetsFree(assets);
}

/* ---- keycaps ---- */

static void check_cap(const SteelCap *cap, int status) {
    check(status >= 0 && status <= 1, "a lookup answers 0 or 1, got %d", status);
    int w = 0, h = 0;
    steel_cap_size(cap, &w, &h);
    check(h == STEEL_CAP_H && w > 0 && w <= STEEL_CAP_MAX_W, "cap size %d by %d", w, h);
    char key[STEEL_CAP_KEY_MAX];
    SteelCap back;
    check(steel_cap_key(cap, key) == 0 && steel_cap_from_key(key, &back) == 0 &&
              memcmp(&back, cap, sizeof back) == 0,
          "a cap key reads back");
    MwuiNode node;
    check(steel_cap_node(cap, &node, key) == 0 && node.min_w == (float)w, "a cap node");
}

static void cap_lookups(void) {
    static const int codes[] = {INT_MIN, -1000, -1, 0,  1,  3,   4,   29,  30,  39,
                                40,      58,    69, 89, 98, 104, 115, 231, 232, INT_MAX};
    SteelCap cap;
    for (size_t i = 0; i < sizeof codes / sizeof codes[0]; ++i) {
        check_cap(&cap, steel_cap_for_key(codes[i], &cap));
        check_cap(&cap, steel_cap_for_mouse_button(codes[i], &cap));
        for (int family = -1; family <= INPUT_FAMILY_COUNT; ++family) {
            if (family != INPUT_FAMILY_GENERIC || codes[i] >= 0)
                check_cap(&cap,
                          steel_cap_for_pad_button((InputFamily)opaque(family), codes[i], &cap));
            check_cap(&cap,
                      steel_cap_for_pad_axis((InputFamily)opaque(family), codes[i], -1, &cap));
            check_cap(&cap, steel_cap_for_pad_axis((InputFamily)opaque(family), codes[i], codes[i],
                                                   &cap));
        }
    }
    for (int sc = 0; sc < 256; ++sc)
        check_cap(&cap, steel_cap_for_key(sc, &cap));
    for (int family = -1; family <= INPUT_FAMILY_COUNT; ++family)
        for (int glyph = -1; glyph <= PROMPT_COUNT; ++glyph) {
            steel_cap_for_prompt((InputFamily)opaque(family), (PromptGlyph)opaque(glyph), &cap);
            check_cap(&cap, 0);
        }
    check(steel_cap_for_key(4, nullptr) == -1 &&
              steel_cap_for_pad_button(INPUT_FAMILY_XBOX, 0, nullptr) == -1 &&
              steel_cap_for_key_name("a", nullptr) == -1 &&
              steel_cap_for_binding("a", nullptr) == -1,
          "no cap to fill");
    steel_cap_blank("x", nullptr);
    steel_cap_blank(nullptr, &cap);
    check(strcmp(cap.code, "?") == 0, "no text is a question mark");
    steel_cap_blank("", &cap);
    check(strcmp(cap.code, "?") == 0, "empty text is a question mark");
    steel_cap_blank("\xff\xfe\x80\xc3\xa9zzzzzzzz", &cap);
    check(strlen(cap.code) == STEEL_CODE_MAX, "five characters are kept");

    static char longest[5000];
    memset(longest, 'a', sizeof longest - 1);
    static const char *const names[] = {"a",       "mouse1",
                                        "mouse2",  "mouse3",
                                        "mouse9",  "mouse0",
                                        "mouse10", "mouse",
                                        "pad",     "pad0",
                                        "pad15",   "pad16",
                                        "pad23",   "pad24",
                                        "pad25",   "pad26",
                                        "pad-1",   "pad 1",
                                        "pad1x",   "=",
                                        "cap/",    "\x01",
                                        "\xff",    "enter",
                                        "no such", "pad99999999999999999999"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        check_cap(&cap, steel_cap_for_key_name(names[i], &cap));
        check_cap(&cap, steel_cap_for_binding(names[i], &cap));
    }
    check_cap(&cap, steel_cap_for_key_name(longest, &cap));
    check(cap.icon[0] == '\0', "a long name is never cut to an icon");
    check(steel_cap_for_key_name("", &cap) == -1 && steel_cap_for_key_name(nullptr, &cap) == -1 &&
              steel_cap_for_binding("", &cap) == -1 && steel_cap_for_binding(nullptr, &cap) == -1 &&
              !cap.icon[0] && !cap.code[0],
          "an empty name is nothing bound");
    char key[STEEL_CAP_KEY_MAX];
    MwuiNode node;
    int w = 7, h = 7;
    steel_cap_size(nullptr, &w, &h);
    check(w == 0 && h == 0, "no cap has no size");
    steel_cap_size(nullptr, nullptr, nullptr);
    check(steel_cap_inline_trail_gap(nullptr, 1) == 0, "no cap has no gap");
    check(steel_cap_key(nullptr, key) == -1 && steel_cap_key(&cap, key) == -1 &&
              steel_cap_node(&cap, &node, key) == -1,
          "a blank cap with no code has no key");
    static const char *const keys[] = {"",
                                       "cap",
                                       "cap/",
                                       "cap/=",
                                       "cap/=ABCDEF",
                                       "cap/nope",
                                       "kb_enter",
                                       "CAP/kb_enter",
                                       "cap/\xff",
                                       "cap/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        check(steel_cap_from_key(keys[i], &cap) == -1, "key %zu is no cap", i);
    check(steel_cap_from_key(nullptr, &cap) == -1 &&
              steel_cap_from_key("cap/kb_enter", nullptr) == -1,
          "a missing argument");
    check(!steel_icon_exists(nullptr) && !steel_icon_exists("") && !steel_icon_exists("\xff"),
          "no such icon");
}

static void cap_pictures(void) {
    static uint8_t dst[STEEL_CAP_MAX_W * 4 * STEEL_CAP_H * 4 * 4 + 64];
    SteelCap cap;
    (void)steel_cap_for_key_name("enter", &cap);
    SteelCap blank;
    steel_cap_blank("WWWWW", &blank);
    int w, h;
    steel_cap_size(&cap, &w, &h);
    static const int scales[] = {INT_MIN, -1, 0, INT_MAX, INT_MAX / STEEL_CAP_MAX_W + 1};
    for (size_t i = 0; i < sizeof scales / sizeof scales[0]; ++i)
        steel_cap_render(&cap, dst, STEEL_CAP_MAX_W * 4, scales[i]);
    steel_cap_render(&cap, dst, w - 1, 1);
    steel_cap_render(&cap, dst, INT_MIN, 1);
    steel_cap_render(nullptr, dst, 100, 1);
    steel_cap_render(&cap, nullptr, 100, 1);
    bool clean = true;
    for (size_t i = 0; i < sizeof dst; ++i)
        clean = clean && dst[i] == 0;
    check(clean, "a refused render writes nothing");
    /* The exact room, so a write past it is seen. */
    for (int which = 0; which < 2; ++which) {
        const SteelCap *c = which ? &blank : &cap;
        steel_cap_size(c, &w, &h);
        uint8_t *exact = calloc((size_t)w * (size_t)h, 64u);
        steel_cap_render(c, exact, w * 4, 4);
        free(exact);
    }
    Drawn drawn;
    MoTechRendererApi r = fake_renderer(&drawn);
    const MoTechColor white = {255, 255, 255, 255};
    check(steel_cap_emit(nullptr, &r, (MoTechRect){0, 0, 1, 1}, white) == MOTECH_ERR_INVALID &&
              steel_cap_emit(&cap, nullptr, (MoTechRect){0, 0, 1, 1}, white) == MOTECH_ERR_INVALID,
          "a missing argument");
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        const int status = steel_cap_emit(&cap, &r, (MoTechRect){0, 0, v, 10}, white);
        check(isfinite(v) && v > 0.0f ? status == MOTECH_OK : status == MOTECH_ERR_INVALID,
              "rect width %g: %d", (double)v, status);
    }
    SteelCap empty = {0};
    check(steel_cap_emit(&empty, &r, (MoTechRect){0, 0, 1, 1}, white) == MOTECH_ERR_INVALID,
          "an empty cap");
    check(drawn.unfinite == 0, "every cap quad is finite");
    int held = 0, refused = 0;
    for (int i = 0; i < STEEL_EMIT_SLOTS * 2; ++i) {
        char text[8];
        Test_Text(text, sizeof text, "%d", i);
        SteelCap one;
        steel_cap_blank(text, &one);
        const int status = steel_cap_emit(&one, &r, (MoTechRect){0, 0, 10, 10}, white);
        held += status == MOTECH_OK;
        refused += status == MOTECH_ERR_NOMEM;
    }
    check(held < STEEL_EMIT_SLOTS && refused == STEEL_EMIT_SLOTS * 2 - held,
          "the emitter holds %d and refuses %d", held, refused);
    check(steel_cap_emit(&cap, &r, (MoTechRect){0, 0, 10, 10}, white) == MOTECH_OK,
          "a held cap still draws");
}

/* ---- the pack ---- */

static const char *g_atlas;
static size_t g_atlas_size;

static int lent_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    if (g_atlas && strstr(path, "data/ui/buttons/atlas.json")) {
        char *copy = malloc(g_atlas_size + 1);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        memcpy(copy, g_atlas, g_atlas_size);
        copy[g_atlas_size] = '\0';
        *data = copy;
        *size = g_atlas_size;
        return MOTECH_OK;
    }
    const MoTechFs *real = motech_fs_host();
    return real->read(real->self, path, max, data, size);
}

static int load_pack(const char *atlas, size_t size) {
    MoTechFs lent = *motech_fs_host();
    lent.read = lent_read;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, &lent);
    g_atlas = atlas;
    g_atlas_size = size;
    int status = motech_vfs_add_layer(vfs, "ui", UI_ASSET_DIR);
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    motech_vfs_destroy(vfs);
    g_atlas = nullptr;
    return status;
}

/* A refused atlas leaves the pack in use, and whatever is in use always answers a lookup. */
static void damaged_pack(const char *atlas, size_t size, const char *what, size_t at) {
    const SteelPack *before = SteelPack_Current();
    const int status = load_pack(atlas, size);
    check(status <= MOTECH_OK, "%s at %zu: %d", what, at, status);
    check(status == MOTECH_OK || SteelPack_Current() == before, "%s at %zu keeps the pack", what,
          at);
    if (status == MOTECH_OK) {
        SteelCap cap;
        (void)steel_cap_for_key(40, &cap);
        steel_cap_blank("AZ09?", &cap);
        int w, h;
        steel_cap_size(&cap, &w, &h);
        uint8_t px[STEEL_CAP_MAX_W * STEEL_CAP_H * 4];
        steel_cap_render(&cap, px, STEEL_CAP_MAX_W, 1);
        check(load_pack(nullptr, 0) == MOTECH_OK, "the committed pack loads again");
    }
}

static void hostile_pack(void) {
    const MoTechFs *fs = motech_fs_host();
    void *data = nullptr;
    size_t size = 0;
    check(fs->read(fs->self, UI_ASSET_DIR "/data/ui/buttons/atlas.json", 1u << 20u, &data, &size) ==
              MOTECH_OK,
          "the atlas reads");
    char *copy = malloc(size + 1);
    static const char marks[] = {'\0', '"', '\\', '{', '}', '[', ']', ':', '-', '9', (char)0xff};
    for (size_t at = 0; at < size; at += 1 + size / 97)
        damaged_pack(data, at, "a cut atlas", at);
    for (int i = 0; i < 300; ++i) {
        memcpy(copy, data, size);
        const size_t at = random_below((uint32_t)size);
        copy[at] = marks[random_below(sizeof marks)];
        damaged_pack(copy, size, "a damaged atlas", at);
    }
    static const char *const junk[] = {
        "",
        "{",
        "\"height\":13",
        "{\"height\":13,\"tones\":{",
        "\xff\xfe\xfd",
        "{\"height\":13,\"tones\":{\"ink\":[1,2,3],\"ink_shade\":[1,2,3]},\"icons\":{{\"\\"};
    for (size_t i = 0; i < sizeof junk / sizeof junk[0]; ++i)
        damaged_pack(junk[i], strlen(junk[i]), "junk", i);
    free(copy);
    free(data);
    check(SteelPack_Current() != nullptr && SteelPack_Load(nullptr) == MOTECH_ERR_INVALID,
          "a pack stays in use");
}

/* ---- prompts and bindings ---- */

static void prompt_lines(void) {
    char line[PROMPT_LINE_BYTES];
    check(prompt_confirm_input(nullptr, 8) == MOTECH_ERR_INVALID &&
              prompt_confirm_input(line, 0) == MOTECH_ERR_INVALID,
          "no room to confirm");
    check(prompt_press_confirm(nullptr, 8) == MOTECH_ERR_INVALID &&
              prompt_press_confirm(line, 0) == MOTECH_ERR_INVALID,
          "no room to press");
    check(prompt_strap(nullptr, line, sizeof line) == MOTECH_ERR_INVALID &&
              prompt_strap("x", nullptr, 8) == MOTECH_ERR_INVALID &&
              prompt_strap("x", line, 0) == MOTECH_ERR_INVALID,
          "no words or no room");
    static char words[4000];
    memset(words, 'W', sizeof words - 1);
    static const char *const texts[] = {"", "OK", "\xff\xfe", "\002cap/kb_enter\002", "%s%n%d"};
    for (size_t capacity = 1; capacity <= PROMPT_LINE_BYTES; ++capacity) {
        char *out = malloc(capacity);
        const int confirm = prompt_confirm_input(out, capacity);
        check(strlen(out) < capacity && (confirm == MOTECH_OK || confirm == MOTECH_ERR_INVALID),
              "confirm in %zu: %d", capacity, confirm);
        const int press = prompt_press_confirm(out, capacity);
        check(strlen(out) < capacity && (press == MOTECH_OK || press == MOTECH_ERR_INVALID),
              "press in %zu: %d", capacity, press);
        for (size_t i = 0; i <= sizeof texts / sizeof texts[0]; ++i) {
            const char *text = i < sizeof texts / sizeof texts[0] ? texts[i] : words;
            const int strap = prompt_strap(text, out, capacity);
            check(strlen(out) < capacity && (strap == MOTECH_OK || strap == MOTECH_ERR_INVALID),
                  "strap in %zu: %d", capacity, strap);
        }
        free(out);
    }
    check(prompt_press_confirm(line, sizeof line) == MOTECH_OK &&
              strncmp(line, "PRESS THE ", 10) == 0,
          "the whole line");
    motech_config_unbind_all(IN_Config());
    check(prompt_confirm_input(line, sizeof line) == MOTECH_ERR_NOT_FOUND &&
              strcmp(line, "NO KEY BOUND TO CONFIRM") == 0,
          "nothing bound");
    check(prompt_press_confirm(line, sizeof line) == MOTECH_ERR_NOT_FOUND, "nothing to press");
    check(prompt_press_confirm(line, 4) == MOTECH_ERR_INVALID && line[0] == '\0', "no half line");
    check(prompt_strap("OK", line, sizeof line) == MOTECH_OK && strcmp(line, "OK") == 0,
          "the words alone");
    check(UI_BindingReset(), "the factory binds return");
}

static void bindings(void) {
    char label[UI_BINDING_LABEL];
    static char name[4000];
    memset(name, 'q', sizeof name - 1);
    static const char *const keys[] = {"",         "pad",           "pad0",  "pad25",  "pad26",
                                       "pad-1",    "pad4294967295", "mouse", "mouse1", "\xff",
                                       "\xc3\xa9", "mousewheel",    "f12"};
    for (size_t capacity = 1; capacity <= UI_BINDING_LABEL; ++capacity) {
        char *out = malloc(capacity);
        for (size_t i = 0; i <= sizeof keys / sizeof keys[0]; ++i) {
            UI_BindingLabel(i < sizeof keys / sizeof keys[0] ? keys[i] : name, out, capacity);
            check(memchr(out, '\0', capacity) != nullptr, "a label of %zu bytes ends inside them",
                  capacity);
        }
        free(out);
    }
    UI_BindingLabel(name, label, sizeof label);
    check(strlen(label) == sizeof label - 1, "a long name is cut");

    const char *out[8];
    static const int edges[] = {INT_MIN, -1000, -1, IN_PLAYERS, 1000, INT_MAX};
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i) {
        const int v = edges[i];
        check(!UI_BindingCapture(v, IN_ACT_A, nullptr), "player %d captures nothing", v);
        check(!UI_BindingCapture(0, v == IN_PLAYERS ? IN_ACT_GAME_COUNT : v, nullptr),
              "target %d captures nothing", v);
        check(!UI_BindingCaptureMenu(v == IN_PLAYERS ? IN_MENU_COUNT : v, nullptr),
              "menu target %d", v);
        check(UI_BindingKeys(v, IN_ACT_A, out, 8) <= 8 && UI_BindingMenuKeys(v, out, 8) <= 8,
              "keys of %d", v);
        check(!UI_BindingTuneSet(0, v == IN_PLAYERS ? IN_TUNE_COUNT : v, 0) &&
                  UI_BindingError()[0] != '\0',
              "row %d", v);
        check(!UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, v == IN_PLAYERS ? INT_MAX - 1 : v) ||
                  (v >= 0 && v <= 1000),
              "value %d", v);
        (void)UI_BindingTuneGet(v, IN_TUNE_LOOK_SENSITIVITY);
        (void)UI_BindingTuneGet(0, v == IN_PLAYERS ? IN_TUNE_COUNT : v);
    }
    check(UI_BindingKeys(0, IN_ACT_A, out, 0) == 0 &&
              UI_BindingMenuKeys(IN_MENU_CONFIRM, nullptr, 0) == 0,
          "no room");
    check(!UI_BindingUnbind(nullptr) && !UI_BindingUnbind("") && !UI_BindingUnbind(name) &&
              !UI_BindingUnbind("\xff\xff"),
          "no such key");
    check(strlen(UI_BindingError()) < 160, "the reason is bounded");
    MwuiNode node;
    check(UI_BindingCapNode("\xff", &node) && !UI_BindingCapNode("", &node),
          "a cap node needs a key");
    check(UI_BindingCapture(0, IN_ACT_Z, name), "a long replaced name is taken");
    for (int i = 0; i < 100; ++i)
        check(!UI_BindingCapture(0, IN_ACT_A, nullptr) && UI_BindingPoll() == 0,
              "one capture at a time");
    UI_BindingCancel();
    UI_BindingCancel();
    check(UI_BindingPoll() == -1, "a cancelled capture");
}

int main(void) {
    layout_over_viewports();
    layout_refusals();
    layout_shapes();
    hostile_floats();
    theme_audit();
    transitions();
    pointer_stream();
    font_records();
    text_measure_and_layout();
    text_emit();

    check(InTest_Engine() != nullptr, "an engine");
    const MoTechPluginInfo info = IN_Plugin();
    check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin");
    (void)InTest_Frame();
    check(load_pack(nullptr, 0) == MOTECH_OK, "the committed pack loads");
    console_drawer();
    cap_lookups();
    hostile_pack();
    prompt_lines();
    bindings();
    cap_pictures();
    SteelPack_Unload();
    IN_Shutdown();
    InTest_Destroy();
    return finish("ui_stress_widgets");
}
