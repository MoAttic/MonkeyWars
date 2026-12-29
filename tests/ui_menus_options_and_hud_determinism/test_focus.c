/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Menu layout, focus, pointer and lifecycle determinism: nested trees with grids, disabled rows and
 * a wrapping ring, scripted keyboard, pad and pointer streams, the open and close curves at odd
 * render rates and rapid back and confirm through the scene engine. */
#include <math.h>

#include "../test_menu_steps.h"
#include "det.h"
#include "test_matrix.h"
#include "ui/mwui_input.h"
#include "ui/ui_scene.h"

enum { BOXES = 64, STEPS = 400, MENU_HZ = 30 };

typedef struct Size {
    float w, h;
} Size;

static const Size k_sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const Size k_tiny[] = {{1, 1}, {20000, 1}};
static const unsigned k_rates[] = {37, 60, 144, 984};
enum { SIZES = 4, TINY = 2, RATES = 4 };

static const MwuiStep k_ring_first = {.right = 32, .left = 33};
static const MwuiStep k_ring_middle = {.right = 33, .left = 31};
static const MwuiStep k_ring_last = {.right = 31, .left = 32};
static const MwuiNode k_ring[] = {
    {.kind = MWUI_BUTTON, .id = 31, .text_key = "a", .weight = 1, .step = &k_ring_first},
    {.kind = MWUI_BUTTON, .id = 32, .text_key = "a", .weight = 1, .step = &k_ring_middle},
    {.kind = MWUI_BUTTON, .id = 33, .text_key = "a", .weight = 1, .step = &k_ring_last},
};
static const MwuiNode k_column[] = {
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "a"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "a", .disabled = 1},
    {.kind = MWUI_BUTTON, .id = 3, .text_key = "a"},
    {.kind = MWUI_BUTTON, .id = 4, .text_key = "a"},
};
static const MwuiNode k_cells[] = {
    {.kind = MWUI_BUTTON, .id = 11},
    {.kind = MWUI_BUTTON, .id = 12},
    {.kind = MWUI_BUTTON, .id = 13, .disabled = 1},
    {.kind = MWUI_BUTTON, .id = 14},
    {.kind = MWUI_BUTTON, .id = 15},
    {.kind = MWUI_BUTTON, .id = 16, .disabled = 1},
    {.kind = MWUI_BUTTON, .id = 17},
    {.kind = MWUI_BUTTON, .id = 18},
};
static const MwuiNode k_sides[] = {
    {.kind = MWUI_VBOX, .weight = 1, MWUI_CHILDREN(k_column)},
    {.kind = MWUI_GRID, .columns = 3, .weight = 2, MWUI_CHILDREN(k_cells)},
};
static const MwuiNode k_rows[] = {
    {.kind = MWUI_LABEL, .id = 9, .text_key = "a"},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_sides)},
    {.kind = MWUI_SLIDER, .id = 20, .text_key = "a"},
    {.kind = MWUI_CHOICE, .id = 21, .text_key = "a", .value_key = "a"},
    {.kind = MWUI_TABS, .id = 22, .text_key = "a"},
    {.kind = MWUI_TEXT_ENTRY, .id = 23, .text_key = "a"},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_ring)},
    {.kind = MWUI_BUTTON, .id = 24, .text_key = "a", .strap = 1},
    {.kind = MWUI_SPACER, .weight = 1},
};
static const MwuiNode k_tree = {.kind = MWUI_PANEL, .id = 100, .stretch = 1, MWUI_CHILDREN(k_rows)};

static uint32_t next_random(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8U;
}

static float scale_of(const MwuiTheme *theme, Size size) {
    return fminf(size.w / theme->design_w, size.h / theme->design_h);
}

static int solve(Size size, MwuiBox *boxes) {
    const MwuiTheme *theme = mwui_theme_shared();
    det_dirty_stack();
    return mwui_layout(&k_tree, theme, (MwuiRect){0, 0, size.w, size.h}, scale_of(theme, size),
                       boxes, BOXES);
}

static const MwuiBox *box_of(const MwuiBox *boxes, int count, int id) {
    for (int i = 0; i < count; ++i)
        if (boxes[i].node->id == id)
            return &boxes[i];
    return nullptr;
}

static void check_focus(const MwuiBox *boxes, int count, int focus) {
    const MwuiBox *b = box_of(boxes, count, focus);
    Test_Check(b && b->focusable && !b->node->disabled, "the focus stands on an enabled row");
}

static void layout_run(Det *det, const void *arg) {
    (void)arg;
    const MwuiTheme *theme = mwui_theme_shared();
    for (int s = 0; s < SIZES + TINY; ++s) {
        const Size size = s < SIZES ? k_sizes[s] : k_tiny[s - SIZES];
        MwuiBox boxes[BOXES];
        DET_POISON(boxes);
        const int count = solve(size, boxes);
        Test_Check(count > 20 && count <= BOXES, "the tree solves at every size");
        Test_Check(mwui_layout(&k_tree, theme, (MwuiRect){0, 0, size.w, size.h},
                               scale_of(theme, size), boxes, count - 1) == -1,
                   "a capacity one short is refused");
        Hash h = hash_start();
        float w = 0, height = 0;
        Test_Check(mwui_measure(&k_tree, theme, scale_of(theme, size), &w, &height),
                   "the tree measures");
        hash_f32(&h, w);
        hash_f32(&h, height);
        hash_int(&h, count);
        for (int i = 0; i < count; ++i) {
            const MwuiRect r = boxes[i].rect;
            Test_Check(isfinite(r.x0) && isfinite(r.y0) && r.x1 >= r.x0 && r.y1 >= r.y0,
                       "a box is a finite rectangle");
            hash_int(&h, boxes[i].node->id);
            hash_f32(&h, r.x0);
            hash_f32(&h, r.y0);
            hash_f32(&h, r.x1);
            hash_f32(&h, r.y1);
            hash_int(&h, boxes[i].depth);
            hash_int(&h, boxes[i].focusable);
        }
        /* Every step from every row lands on an enabled row, and a walk down ends without wrapping.
         */
        for (int i = 0; i < count; ++i) {
            if (!boxes[i].focusable)
                continue;
            for (int d = MWUI_DIR_UP; d <= MWUI_DIR_RIGHT; ++d) {
                const int next = mwui_focus_step(boxes, count, boxes[i].node->id, (MwuiDir)d);
                check_focus(boxes, count, next);
                hash_int(&h, next);
            }
        }
        if (s < SIZES) {
            int at = mwui_focus_first(boxes, count);
            int walked = 0;
            for (; walked <= count; ++walked) {
                const int next = mwui_focus_step(boxes, count, at, MWUI_DIR_DOWN);
                if (next == at)
                    break;
                at = next;
            }
            Test_Check(walked > 0 && walked <= count, "a walk down stops at the edge");
            Test_Check(mwui_focus_step(boxes, count, 33, MWUI_DIR_RIGHT) == 31 &&
                           mwui_focus_step(boxes, count, 31, MWUI_DIR_LEFT) == 33 &&
                           mwui_focus_step(boxes, count, 31, MWUI_DIR_UP) == 31,
                       "the named ring wraps and stays where a direction leads nowhere");
        }
        det_add(det, h);
    }
}

typedef struct NavArg {
    Size size;
    uint32_t seed;
} NavArg;

static void hash_action(Hash *h, MwuiAction a) {
    hash_int(h, (int)a.kind);
    hash_int(h, a.id);
    hash_int(h, a.delta);
    hash_f32(h, a.level);
    hash_int(h, a.seat);
}

static void nav_run(Det *det, const void *arg) {
    const NavArg *a = arg;
    MwuiBox boxes[BOXES];
    DET_POISON(boxes);
    const int count = solve(a->size, boxes);
    const float scale = scale_of(mwui_theme_shared(), a->size);
    MwuiNav nav;
    DET_POISON(nav);
    mwui_nav_init(&nav, boxes, count);
    Test_Check(nav.focus == 1 && mwui_nav_take_events(&nav) == 0,
               "a fresh screen stands on its first row in silence");

    uint32_t seed = a->seed;
    Hash keys = hash_start();
    for (int i = 0; i < STEPS; ++i) {
        const MwuiInput input = (MwuiInput)(next_random(&seed) % (MWUI_IN_OPTIONS + 1));
        const float x = (float)(next_random(&seed) % 1024) / 1024.0f * a->size.w;
        const float y = (float)(next_random(&seed) % 1024) / 1024.0f * a->size.h;
        det_dirty_stack();
        const MwuiAction action = mwui_nav_input(&nav, boxes, count, input, x, y);
        check_focus(boxes, count, nav.focus);
        hash_action(&keys, action);
        hash_int(&keys, nav.focus);
        hash_int(&keys, mwui_nav_take_events(&nav));
    }
    det_add(det, keys);

    Hash pointer = hash_start();
    uint64_t serial = 0;
    int levels = 0, turns = 0, presses = 0;
    const MwuiBox *over = nullptr;
    float across = 0.0f;
    for (int i = 0; i < STEPS; ++i) {
        /* The pointer rests on one row for a few events, so presses meet their releases, and it
         * visits the slider and the choice often enough to set levels and turn. */
        if (i % 4 == 0) {
            const uint32_t pick = next_random(&seed) % 4;
            over = pick == 0   ? box_of(boxes, count, 20)
                   : pick == 1 ? box_of(boxes, count, 21)
                               : &boxes[next_random(&seed) % (uint32_t)count];
            across = pick == 0 ? 0.9f : (float)(1 + next_random(&seed) % 15) / 16.0f;
        }
        Test_Check(over != nullptr, "the pointer has a row");
        MoTechPointerEvent event;
        DET_POISON(event);
        event =
            (MoTechPointerEvent){.serial = ++serial,
                                 .kind = (MoTechPointerEventKind)(1 + next_random(&seed) % 5),
                                 .button = next_random(&seed) % 7 == 0 ? MOTECH_POINTER_SECONDARY
                                                                       : MOTECH_POINTER_PRIMARY,
                                 .point = {over->rect.x0 + (over->rect.x1 - over->rect.x0) * across,
                                           (over->rect.y0 + over->rect.y1) * 0.5f},
                                 .wheel = next_random(&seed) % 2 ? 1 : -1};
        MwuiAction action;
        DET_POISON(action);
        const int status =
            mwui_nav_pointer(&nav, boxes, count, mwui_theme_shared(), scale, &event, &action);
        check_focus(boxes, count, nav.focus);
        hash_int(&pointer, status);
        hash_action(&pointer, action);
        hash_int(&pointer, nav.focus);
        hash_int(&pointer, mwui_nav_take_events(&nav));
        levels += action.kind == MWUI_ACT_LEVEL;
        turns += action.kind == MWUI_ACT_ADJUST;
        presses += action.kind == MWUI_ACT_ACTIVATE;
        if (i % 50 == 0)
            Test_Check(mwui_nav_pointer(&nav, boxes, count, mwui_theme_shared(), scale, &event,
                                        &action) == MOTECH_ERR_EXISTS &&
                           action.kind == MWUI_ACT_NONE,
                       "a serial is consumed once");
    }
    Test_Check(levels > 0 && turns > 0 && presses > 0,
               "the stream sets levels, turns rows and presses them");
    det_add(det, pointer);
}

static void transition_run(Det *det, const void *arg) {
    const unsigned hz = *(const unsigned *)arg;
    MenuRun now;
    DET_POISON(now);
    menu_run_init(&now, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT);
    Hash h = hash_start();
    /* Reversals in the middle of a curve, and requests the state already meets, by the pictures of the original. */
    static const struct {
        int at;
        bool opens;
    } asked[] = {{0, true}, {3, false}, {5, true}, {16, false}, {17, false}, {24, true}, {25, true}, {40, false}};
    size_t next = 0;
    for (unsigned frame = 0; frame < hz * 2u; ++frame) {
        for (; next < sizeof asked / sizeof asked[0] && frame >= asked[next].at * hz * MENU_STEP; ++next)
            hash_int(&h, asked[next].opens ? menu_run_open(&now, MENU_SOUND_OPEN) : menu_run_close(&now, MENU_SOUND_CLOSE));
        hash_int(&h, (int)menu_run_step(&now, 1.0 / hz));
        const MenuView shown = menu_run_view(&now, 0.25 / hz);
        const MenuScale rows = shown.pose.rows;
        Test_Check(rows.x >= 0.0f && rows.x <= 1.0f && rows.y >= 0.0f && rows.y <= 1.2f, "every pose stays inside the curves");
        hash_int(&h, shown.moving);
        hash_int(&h, shown.visible);
        hash_f32(&h, rows.x);
        hash_f32(&h, rows.y);
    }
    det_add(det, h);
}

static const char *words(void *user, const char *key) {
    (void)user;
    return key;
}

static void hash_scene_state(Hash *h) {
    hash_int(h, UI_SceneTopLayer());
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
        hash_int(h, UI_SceneHeld(layer));
        hash_int(h, UI_SceneSettled(layer));
        hash_int(h, UI_SceneFocus(layer));
        UI_SceneRow rows[BOXES];
        DET_POISON(rows);
        const int n = UI_SceneRows(layer, rows, BOXES);
        hash_int(h, n);
        for (int i = 0; i < n; ++i) {
            hash_int(h, rows[i].id);
            hash_int(h, rows[i].focusable);
            hash_f32(h, rows[i].x0);
            hash_f32(h, rows[i].y0);
            hash_f32(h, rows[i].x1);
            hash_f32(h, rows[i].y1);
        }
    }
}

/* Confirm, back, screen changes and dismissals pressed faster than the panels can move. */
static void rapid_run(Det *det, const void *arg) {
    const NavArg *a = arg;
    const MwuiTheme *theme = mwui_theme_shared();
    static const MwuiNode notice_rows[] = {{.kind = MWUI_BUTTON, .id = 71, .text_key = "a"},
                                           {.kind = MWUI_BUTTON, .id = 72, .text_key = "a"}};
    static const MwuiNode notice = {.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(notice_rows)};
    UI_Scene menu = {.root = &k_tree,
                     .theme = theme, .type = &UI_SCREEN_MENU,
                     .design_w = a->size.w,
                     .design_h = a->size.h,
                     .focus_id = 1,
                     .text = words};
    UI_Scene popup = menu;
    popup.root = &notice;
    popup.focus_id = 72;

    uint32_t seed = a->seed;
    Hash h = hash_start();
    uint64_t serial = 0;
    int activations = 0, backs = 0;
    Test_Check(UI_SceneShow(UI_LAYER_MENU, &menu), "the menu shows");
    for (int i = 0; i < STEPS; ++i) {
        MwuiAction action;
        DET_POISON(action);
        det_dirty_stack();
        switch (next_random(&seed) % 12) {
        case 0:
            hash_int(&h, UI_SceneSet(UI_LAYER_MENU, &menu));
            break;
        case 1:
            hash_int(&h, UI_SceneQueue(UI_LAYER_MENU, next_random(&seed) % 2 ? &menu : &popup));
            break;
        case 2:
            hash_int(&h, UI_SceneDismiss((int)(next_random(&seed) % 2) + UI_LAYER_MENU));
            break;
        case 3:
            hash_int(&h, UI_SceneSet(UI_LAYER_NOTICE, &popup));
            break;
        case 4:
            hash_int(&h, UI_SceneUpdate(UI_LAYER_MENU, &menu));
            break;
        case 5: {
            const MoTechPointerEvent event = {
                .serial = ++serial,
                .kind = (MoTechPointerEventKind)(1 + next_random(&seed) % 5),
                .point = {(float)(next_random(&seed) % 1280), (float)(next_random(&seed) % 720)},
                .wheel = 1};
            hash_int(&h, UI_ScenePointer(&event, 1280.0f, 720.0f, &action));
            hash_action(&h, action);
            break;
        }
        case 6:
            int raised = 0;
            hash_int(&h, UI_SceneSeatInput(MWUI_IN_DOWN, 1, 3, &action, &raised));
            hash_action(&h, action);
            break;
        default: {
            const MwuiInput input = (MwuiInput)(next_random(&seed) % (MWUI_IN_BACK + 1));
            if (UI_SceneInput(input, 0.0f, 0.0f, &action)) {
                hash_action(&h, action);
                activations += action.kind == MWUI_ACT_ACTIVATE;
                backs += action.kind == MWUI_ACT_BACK;
            }
            break;
        }
        }
        if (next_random(&seed) % 2) {
            int events = -1;
            UI_SceneStep(MENU_STEP, &events);
            hash_int(&h, events);
        }
        hash_scene_state(&h);
    }
    Test_Check(activations > 0 && backs > 0, "the stream confirms and backs out");
    UI_SceneClearAll();
    Test_Check(!UI_SceneActive(), "no scene is left");
    det_add(det, h);
}

/* The layout run, then for each size the navigation run of its stream and of another stream. */
static const NavArg k_navs[] = {
    {{20000, 10984}, 1000u}, {{20000, 10984}, 77u}, {{1337, 777}, 1001u}, {{1337, 777}, 77u},
    {{419, 1999}, 1002u},    {{419, 1999}, 77u},    {{640, 480}, 1003u},  {{640, 480}, 77u},
};
static const DetCase k_menu_cases[] = {
    {layout_run, nullptr}, {nav_run, &k_navs[0]}, {nav_run, &k_navs[1]},
    {nav_run, &k_navs[2]}, {nav_run, &k_navs[3]}, {nav_run, &k_navs[4]},
    {nav_run, &k_navs[5]}, {nav_run, &k_navs[6]}, {nav_run, &k_navs[7]},
};

static const NavArg k_rapids[] = {
    {{20000, 10984}, 5u}, {{1337, 777}, 6u}, {{419, 1999}, 7u}, {{640, 480}, 8u}};
static const DetCase k_lifecycle_cases[] = {
    {transition_run, &k_rates[0]}, {transition_run, &k_rates[1]}, {transition_run, &k_rates[2]},
    {transition_run, &k_rates[3]}, {rapid_run, &k_rapids[0]},     {rapid_run, &k_rapids[1]},
    {rapid_run, &k_rapids[2]},     {rapid_run, &k_rapids[3]},
};

static void check_menu(const Det *runs) {
    uint64_t seen[SIZES];
    det_check_distinct(runs[0].value, runs[0].count, "each size lays out its own way");

    for (int s = 0; s < SIZES; ++s) {
        const Det *run = &runs[1 + 2 * s];
        const Det *again = &runs[2 + 2 * s];
        det_check_distinct(run->value, run->count, "keys and pointer are their own streams");
        seen[s] = run->value[0];
        Test_Check(again->value[0] != run->value[0] && again->value[1] != run->value[1],
                   "another input stream is another digest");
    }
    det_check_distinct(seen, SIZES, "distinct inputs give distinct digests");
}

static void check_lifecycle(const Det *runs) {
    uint64_t seen[SIZES + RATES];
    for (int i = 0; i < SIZES + RATES; ++i)
        seen[i] = runs[i].value[0];
    det_check_distinct(seen, SIZES + RATES, "distinct inputs give distinct digests");
}

int main(int argc, char **argv) {
    static const DetPart parts[] = {
        {"menu", k_menu_cases, sizeof k_menu_cases / sizeof k_menu_cases[0], check_menu},
        {"lifecycle", k_lifecycle_cases, sizeof k_lifecycle_cases / sizeof k_lifecycle_cases[0],
         check_lifecycle},
    };
    return det_main(argc, argv, parts, sizeof parts / sizeof parts[0]);
}
