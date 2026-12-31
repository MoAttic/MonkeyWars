/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu (code/ui/mwui_input.c): focus moves, accept, back, slider turns and the pointer, over a
 * confirmation page of a prompt, YES and NO, and a page with a slider. */
#include "ui/mwui_input.h"
#include "test_check.h"

#include "motech/status.h"
#include <math.h>

enum { YES = 986, NO = 987, VOLUME = 5, PLAY = 6 };

static const MwuiNode k_confirm_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "prompt"},
    {.kind = MWUI_BUTTON, .id = YES, .text_key = "yes"},
    {.kind = MWUI_BUTTON, .id = NO, .text_key = "no"},
};
static const MwuiNode k_confirm = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_confirm_rows)};

static const MwuiNode k_options_rows[] = {
    {.kind = MWUI_SLIDER, .id = VOLUME, .value_key = "volume.value"},
    {.kind = MWUI_BUTTON, .id = PLAY},
};
static const MwuiNode k_options = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_options_rows)};

static int solve(const MwuiNode *root, MwuiBox *boxes)
{
    return mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 320, 240}, 1.0f, boxes, 12);
}

static void centre(const MwuiBox *boxes, int count, int id, float *x, float *y)
{
    for (int i = 0; i < count; i++)
        if (boxes[i].node->id == id) {
            *x = (boxes[i].rect.x0 + boxes[i].rect.x1) * 0.5f;
            *y = (boxes[i].rect.y0 + boxes[i].rect.y1) * 0.5f;
        }
}

static void confirmation(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_confirm, b);
    mwui_nav_init(&nav, b, n);
    Test_Check(nav.focus == YES, "a confirmation starts on its first button");
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_DOWN, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == NO && nav.focus == NO, "down moves the focus to NO");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_DOWN, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == NO, "down at the last button does nothing");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == NO, "accept activates the focused button");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_UP, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == YES, "up moves the focus back to YES");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_LEFT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == YES, "left in a column of buttons does nothing");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_BACK, 0, 0);
    Test_Check(a.kind == MWUI_ACT_BACK, "back asks the screen to go back");
}

static void pointer(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_confirm, b);
    mwui_nav_init(&nav, b, n);
    float x = 0, y = 0;
    centre(b, n, NO, &x, &y);
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_MOVE, x, y);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == NO && nav.focus == NO, "the pointer over a button focuses it");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_MOVE, x, y);
    Test_Check(a.kind == MWUI_ACT_NONE, "the pointer staying on the focused button changes nothing");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_MOVE, 1.0f, 1.0f);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == NO, "the pointer off every button keeps the focus");
    centre(b, n, YES, &x, &y);
    a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_PRESS, x, y);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == YES && nav.focus == YES, "a press on a button focuses and activates it");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_PRESS, 1.0f, 1.0f);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == YES, "a press on nothing does nothing");
}

static void slider(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_options, b);
    mwui_nav_init(&nav, b, n);
    Test_Check(nav.focus == VOLUME, "the slider is focused first");
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_RIGHT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == VOLUME && a.delta == 1 && nav.focus == VOLUME, "right turns a focused slider up");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_LEFT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.delta == -1, "left turns it down");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_DOWN, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == PLAY, "down leaves the slider for the button");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_RIGHT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE, "right on a button does nothing");
}

static void choice_row(void)
{
    static const MwuiNode rows[] = {
        {.kind = MWUI_CHOICE, .id = 31, .text_key = "mode", .value_key = "mode.value"},
        {.kind = MWUI_BUTTON, .id = 32},
    };
    static const MwuiNode page = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    MwuiBox b[4];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_RIGHT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == 31 && a.delta == 1, "right turns a focused choice to its next value");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_LEFT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == 31 && a.delta == -1, "left turns it back");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == 31, "accept on a choice activates it, which a page takes as the next value");
}

/* The track of a slider keeps its width on a wide row and gives way on a narrow one, where the pointer finds it too. */
static void slider_track(void)
{
    static const MwuiNode row = {.kind = MWUI_SLIDER, .id = 51};
    const MwuiTheme *theme = mwui_theme_shared();
    const float full = theme->spacing.slider_w;
    Test_Check(fabsf(mwui_slider_track(theme, 2.0f, full * 20.0f) - full * 2.0f) < 0.01f, "a wide row holds the whole track");
    const MwuiBox box = {.node = &row, .rect = {0, 0, full * 3.0f, 20}, .focusable = 1};
    const float narrow = mwui_slider_track(theme, 1.0f, full * 3.0f);
    Test_Check(narrow < full && narrow > full * 0.5f, "a narrow row leaves most of its width to the words");
    MoTechPointerBox out;
    Test_Check(mwui_pointer_boxes(&box, 1, theme, 1.0f, &out, 1) == 1 && fabsf(out.track.w - narrow) < 0.01f,
               "the pointer turns the track that is drawn");
}

/* A row that names its steps leads there alone, and the options input presses the button on the strap from any row. */
static void steps_and_strap(void)
{
    static const MwuiStep first = {.down = 43, .right = 99}, last = {.up = 41};
    static const MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = 41, .step = &first},
        {.kind = MWUI_BUTTON, .id = 42},
        {.kind = MWUI_BUTTON, .id = 43, .step = &last},
        {.kind = MWUI_BUTTON, .id = 44, .strap = 1},
    };
    static const MwuiNode page = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    static const MwuiNode plain = {.kind = MWUI_VBOX, .children = rows, .child_count = 3};
    MwuiBox b[8];
    MwuiNav nav;
    int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_DOWN, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == 43, "down passes the nearest row for the one that is named");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_DOWN, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == 43, "a direction with no row stays, though a box lies that way");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_UP, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == 41, "up leads back");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_RIGHT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == 41, "a row that is not on the page is no step");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_OPTIONS, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == 44, "the options input presses the strap");
    n = solve(&plain, b);
    mwui_nav_init(&nav, b, n);
    a = mwui_nav_input(&nav, b, n, MWUI_IN_OPTIONS, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE, "a page with no strap has nothing for the options input");
}

static void refusals_and_stale_focus(void)
{
    MwuiBox b[8];
    MwuiNav nav = {.focus = NO};
    const int n = solve(&k_options, b);
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == VOLUME && nav.focus == VOLUME,
               "with a focus that left the tree, accept shows the first focusable box and activates nothing");
    a = mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == VOLUME, "the next accept activates it");
    nav.focus = 0;
    a = mwui_nav_input(&nav, NULL, 0, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE, "no boxes answer nothing");
    a = mwui_nav_input(NULL, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE, "no state answers nothing");
    static const MwuiNode only_label = {.kind = MWUI_LABEL};
    MwuiBox lb[2];
    const int ln = solve(&only_label, lb);
    mwui_nav_init(&nav, lb, ln);
    Test_Check(nav.focus == 0, "a tree with nothing focusable has no focus");
    a = mwui_nav_input(&nav, lb, ln, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_NONE, "accept with no focus does nothing");
}

/* The same page answers the same way on a wide, an odd and a tall target, and broken input makes no action. */
static void sizes_and_broken_input(void)
{
    static const float sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        MwuiBox b[8];
        MwuiNav nav;
        const float scale = sizes[i][1] / 240.0f;
        const int n = mwui_layout(&k_confirm, mwui_theme_shared(), (MwuiRect){0, 0, sizes[i][0], sizes[i][1]}, scale, b, 8);
        mwui_nav_init(&nav, b, n);
        float x = 0, y = 0;
        centre(b, n, NO, &x, &y);
        MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_PRESS, x, y);
        Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == NO, "a press lands on its button at every size");
        Test_Check(mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND && mwui_nav_take_events(&nav) == 0,
                   "the move sounds once");
        a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_PRESS, NAN, y);
        Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == NO, "a pointer that is no number presses nothing");
        a = mwui_nav_input(&nav, b, n, MWUI_IN_POINTER_MOVE, x, INFINITY);
        Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == NO, "nor does one at infinity");
        const MoTechPointerEvent event = {.kind = MOTECH_POINTER_MOVE};
        MwuiAction out = {.kind = MWUI_ACT_BACK};
        Test_Check(mwui_nav_pointer(&nav, b, n, mwui_theme_shared(), NAN, &event, &out) == MOTECH_ERR_INVALID &&
                       out.kind == MWUI_ACT_NONE,
                   "a scale that is no number is refused");
    }
    mwui_nav_init(NULL, NULL, 0);
    Test_Check(mwui_nav_take_events(NULL) == 0, "no state has no events");
}

/** Sends one pointer event to a page and gives its action. */
static MwuiAction point(MwuiNav *nav, const MwuiBox *boxes, int count, MoTechPointerEventKind kind, float x, float y)
{
    static uint64_t serial;
    const MoTechPointerEvent event = {.serial = ++serial, .kind = kind, .point = {x, y}, .wheel = 1};
    MwuiAction action = {.kind = MWUI_ACT_NONE};
    Test_Check(mwui_nav_pointer(nav, boxes, count, mwui_theme_shared(), 1.0f, &event, &action) == MOTECH_OK, "the event is taken");
    return action;
}

static const MwuiBox *box_of(const MwuiBox *boxes, int count, int id)
{
    for (int i = 0; i < count; i++)
        if (boxes[i].focusable && boxes[i].node->id == id)
            return &boxes[i];
    Test_Check(false, "the row is on the page");
    return NULL;
}

/* The row the pointer takes at a point, 0 for none. */
static int row_near(const MwuiBox *boxes, int count, float scale, float x, float y)
{
    return mwui_target_at(boxes, count, mwui_theme_shared(), scale, x, y).id;
}

/* The part of a row the pointer is on at a point, and NONE when another row or none takes it. */
static MwuiPart part_near(const MwuiBox *boxes, int count, int id, float x, float y)
{
    const MwuiTarget on = mwui_target_at(boxes, count, mwui_theme_shared(), 1.0f, x, y);
    return on.id == id ? on.part : MWUI_PART_NONE;
}

/* A row takes the pointer in the gap beside it and just past its edges. Far from every row, and on a greyed one, nothing does. */
static void near_a_row(void)
{
    static const MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = 61}, {.kind = MWUI_BUTTON, .id = 62, .disabled = 1}, {.kind = MWUI_BUTTON, .id = 63},
        {.kind = MWUI_BUTTON, .id = 64}, {.kind = MWUI_SPACER, .min_h = 60.0f},          {.kind = MWUI_BUTTON, .id = 65},
    };
    static const MwuiNode page = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    MwuiBox b[8];
    MwuiNav nav;
    const int n = mwui_layout(&page, mwui_theme_shared(), (MwuiRect){40, 40, 240, 220}, 1.0f, b, 8);
    mwui_nav_init(&nav, b, n);
    const MwuiRect first = box_of(b, n, 61)->rect, third = box_of(b, n, 63)->rect, fourth = box_of(b, n, 64)->rect;
    const float x = (first.x0 + first.x1) * 0.5f, near = MWUI_POINTER_REACH - 1.0f, far = MWUI_POINTER_REACH + 1.0f;
    Test_Check(row_near(b, n, 1.0f, x, first.y0 - near) == 61 && row_near(b, n, 1.0f, first.x0 - near, first.y0 + 1.0f) == 61 &&
                   row_near(b, n, 1.0f, first.x1 + near, first.y0 + 1.0f) == 61,
               "a row takes the pointer just past its edges");
    Test_Check(row_near(b, n, 1.0f, x, first.y0 - far) == 0 && row_near(b, n, 1.0f, first.x0 - far, first.y0 + 1.0f) == 0,
               "and not from further off");
    Test_Check(row_near(b, n, 1.0f, x, third.y1 + 0.5f) == 63 && row_near(b, n, 1.0f, x, fourth.y0 - 0.5f) == 64,
               "the gap between two rows belongs to the nearer one");
    Test_Check(row_near(b, n, 1.0f, x, first.y1 + 4.0f) == 0 && row_near(b, n, 1.0f, x, third.y0 - 4.0f) == 0,
               "a greyed row never hands the pointer to its neighbour");
    Test_Check(row_near(b, n, 1.0f, x, fourth.y1 + 30.0f) == 0, "nor does the free room of a page");
    Test_Check(row_near(b, n, 0.0f, x, first.y0 - near) == 0 && row_near(b, n, 1.0f, NAN, first.y0) == 0,
               "no scale and no point reach nothing");
    Test_Check(point(&nav, b, n, MOTECH_POINTER_MOVE, x, fourth.y1 + near).id == 64 && nav.focus == 64, "hover takes the near row");
    const float slant = 0.7f * MWUI_POINTER_REACH, wide = 0.72f * MWUI_POINTER_REACH;
    Test_Check(row_near(b, n, 1.0f, first.x0 - slant, first.y0 - slant) == 61 && row_near(b, n, 1.0f, first.x0 - wide, first.y0 - wide) == 0,
               "the reach is as long past a corner as past an edge");
    Test_Check(point(&nav, b, n, MOTECH_POINTER_PRESS, first.x0 - slant, first.y0 - slant).kind == MWUI_ACT_NONE, "a press waits");
    const MwuiAction a = point(&nav, b, n, MOTECH_POINTER_RELEASE, first.x1 + near, first.y0 + 1.0f);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == 61, "a click just off a button activates it");
}

/* Coming onto a row is heard once, also again after leaving it. A move on the row, a shake on its edge and a leave are not. */
static void hover_is_heard_once(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_confirm, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect yes = box_of(b, n, YES)->rect, no = box_of(b, n, NO)->rect;
    const float x = (yes.x0 + yes.x1) * 0.5f, y = (yes.y0 + yes.y1) * 0.5f, off = no.y1 + 100.0f;
    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_MOVE, x, y);
    Test_Check(a.kind == MWUI_ACT_NONE && mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND,
               "coming onto the focused row is heard");
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x + 0.25f, y);
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x + 9.0f, y);
    Test_Check(mwui_nav_take_events(&nav) == 0, "moving on it is not");
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, off);
    Test_Check(mwui_nav_take_events(&nav) == 0 && nav.focus == YES, "leaving it is silent and keeps the focus");
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, y);
    Test_Check(mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND, "coming back is heard");
    nav.focus = NO; /* a screen that put its cursor back */
    a = point(&nav, b, n, MOTECH_POINTER_MOVE, x + 0.5f, y);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == YES && mwui_nav_take_events(&nav) == 0, "the focus comes back unheard");
    const float edge = (yes.y1 + no.y0) * 0.5f;
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, edge + 0.25f);
    (void)mwui_nav_take_events(&nav);
    for (int i = 0; i < 4; i++)
        (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, edge + (i % 2 ? 0.25f : -0.25f));
    Test_Check(mwui_nav_take_events(&nav) == 0, "a shake on an edge is not heard again");
    (void)mwui_nav_input(&nav, b, n, MWUI_IN_UP, 0, 0);
    (void)mwui_nav_take_events(&nav);
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, no.y1 - 1.0f);
    Test_Check(nav.focus == NO && mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND, "after a direction the pointer is heard");
}

/* Over empty space, by a move or by the wheel, the row the pointer left keeps the light. */
static void empty_space(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_confirm, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect row = box_of(b, n, NO)->rect;
    const float x = (row.x0 + row.x1) * 0.5f;
    Test_Check(point(&nav, b, n, MOTECH_POINTER_MOVE, x, (row.y0 + row.y1) * 0.5f).kind == MWUI_ACT_FOCUS && nav.focus == NO, "a row lights");
    (void)mwui_nav_take_events(&nav);
    static const MoTechPointerEventKind kinds[] = {MOTECH_POINTER_MOVE, MOTECH_POINTER_WHEEL, MOTECH_POINTER_PRESS, MOTECH_POINTER_RELEASE};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        const MwuiAction a = point(&nav, b, n, kinds[i], x, row.y1 + 100.0f);
        Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == NO && mwui_nav_take_events(&nav) == 0, "and stays lit over empty space");
    }
    Test_Check(mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0).id == NO, "so accept still lands on it");
}

/* On a page whose chosen row drives a picture the pointer marks a row, a click picks it and a click on the picked one goes. */
static void pick_then_go(void)
{
    enum { FIRST = 81, SECOND = 82, STRAP = 83 };
    static const MwuiNode children[] = {
        {.kind = MWUI_BUTTON, .id = FIRST, .press = MWUI_PRESS_PICKS, .cells = {20, 40, 16, 12}},
        {.kind = MWUI_BUTTON, .id = SECOND, .press = MWUI_PRESS_PICKS, .wheels = 1, .cells = {120, 40, 16, 12}},
        {.kind = MWUI_BUTTON, .id = STRAP, .press = MWUI_PRESS_KEEPS, .strap = 1, .cells = {20, 160, 60, 15}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect second = box_of(b, n, SECOND)->rect, strap = box_of(b, n, STRAP)->rect;
    const float x = (second.x0 + second.x1) * 0.5f, y = (second.y0 + second.y1) * 0.5f;
    Test_Check(row_near(b, n, 1.0f, second.x0 - 5.0f, y) == SECOND && row_near(b, n, 1.0f, x, second.y1 + 5.0f) == SECOND &&
                   row_near(b, n, 1.0f, second.x0 - 7.0f, y) == 0 && row_near(b, n, 1.0f, x, second.y1 + 7.0f) == 0,
               "a row that picks takes the pointer from 6 units and no further");
    Test_Check(row_near(b, n, 1.0f, strap.x1 + 5.0f, (strap.y0 + strap.y1) * 0.5f) == STRAP &&
                   row_near(b, n, 1.0f, strap.x1 + 7.0f, (strap.y0 + strap.y1) * 0.5f) == 0,
               "as every other row does");

    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_MOVE, second.x0 - 5.0f, y);
    Test_Check(a.kind == MWUI_ACT_NONE && nav.focus == FIRST && nav.marked == SECOND &&
                   mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND,
               "the pointer marks a row, which is heard, and leaves the picked one alone");
    a = point(&nav, b, n, MOTECH_POINTER_WHEEL, x, y);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == SECOND && nav.focus == FIRST && mwui_nav_take_events(&nav) == MWUI_EVENT_TURN,
               "the wheel turns it and picks nothing");
    Test_Check(point(&nav, b, n, MOTECH_POINTER_PRESS, x, y).kind == MWUI_ACT_NONE, "a press waits for its release");
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, x, y);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == SECOND && nav.focus == SECOND && mwui_nav_take_events(&nav) == MWUI_EVENT_MOVE_SOUND,
               "the first click picks the row and sounds as a move");
    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, x, y);
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, x, y);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == SECOND, "the next click goes");
    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, 5.0f, 5.0f);
    Test_Check(nav.marked == 0 && nav.focus == SECOND, "over empty space no row is marked and the picked one stays");

    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, strap.x0 + 5.0f, strap.y0 + 5.0f);
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, strap.x0 + 5.0f, strap.y0 + 5.0f);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == STRAP && nav.focus == SECOND, "a strap goes at once and moves no focus");

    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, x, y);
    b[2].rect.y0 += 80.0f; /* the row, the third box after the page and the first row, leaves from under the pointer */
    b[2].rect.y1 += 80.0f;
    mwui_nav_follow(&nav, b, n, mwui_theme_shared(), 1.0f);
    Test_Check(nav.marked != SECOND, "a row that moved away is not marked any more");
    b[2].rect = second;
    mwui_nav_follow(&nav, b, n, mwui_theme_shared(), 1.0f);
    Test_Check(nav.marked == SECOND, "and is again when it comes back");
    (void)mwui_nav_input(&nav, b, n, MWUI_IN_LEFT, 0, 0);
    Test_Check(nav.marked == 0 && nav.focus == FIRST, "a pad moves on from the picked row and the pointer marks nothing");
    mwui_nav_follow(&nav, b, n, mwui_theme_shared(), 1.0f);
    Test_Check(nav.marked == 0, "until it moves again");
}

/* Tells whether two boxes are the same. */
static bool same_box(MwuiRect a, MwuiRect b)
{
    return fabsf(a.x0 - b.x0) < 0.01f && fabsf(a.y0 - b.y0) < 0.01f && fabsf(a.x1 - b.x1) < 0.01f && fabsf(a.y1 - b.y1) < 0.01f;
}

/* A press on or near the left arrow turns a row back, and a press anywhere else on it turns it on. */
static void left_arrow_and_the_rest(void)
{
    static const MwuiNode children[] = {
        {.kind = MWUI_TABS, .id = 71, .text_key = "=TAB", .cells = {40, 20, 200, 15}},
        {.kind = MWUI_CHOICE, .id = 72, .bare = 1, .cells = {40, 60, 200, 15}},
        {.kind = MWUI_IMAGE, .turns_back = 72, .cells = {120, 62, 4, 10}},
        {.kind = MWUI_IMAGE, .cells = {230, 62, 4, 10}},
        {.kind = MWUI_CHOICE, .id = 73, .text_key = "=MODE", .value_key = "=ON", .cells = {40, 100, 200, 15}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    for (int id = 71; id <= 73; id++) {
        const MwuiRect row = box_of(b, n, id)->rect;
        MwuiRect at = {0};
        const bool arrow = mwui_arrow_box(b, n, mwui_theme_shared(), 1.0f, id, false, &at);
        const float from = at.x0 - MWUI_POINTER_REACH, to = at.x1 + MWUI_POINTER_REACH;
        Test_Check(arrow == (id != 73), "a row that shows a left arrow has a box that turns it back");
        int back = 0, on = 0;
        for (int step = 0; step < (int)(row.x1 - row.x0); step++) {
            const float x = row.x0 + (float)step;
            const MwuiAction a = point(&nav, b, n, MOTECH_POINTER_PRESS, x, (row.y0 + row.y1) * 0.5f);
            Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == id && nav.focus == id, "every press on the row turns it");
            Test_Check(a.delta == (arrow && x >= from && x <= to ? -1 : 1), "back on and near the left arrow alone");
            back += a.delta < 0;
            on += a.delta > 0;
        }
        Test_Check(arrow ? back >= 15 && back < on : back == 0, "the arrow is easy to hit and the most of the row turns on");
        const MwuiAction below = point(&nav, b, n, MOTECH_POINTER_PRESS, row.x1 - 2.0f, row.y1 + 4.0f);
        Test_Check(below.kind == MWUI_ACT_ADJUST && below.id == id && below.delta == 1, "a press just under the row turns it too");
    }
    const MwuiRect picture = b[3].rect;
    MwuiRect zone = {0};
    Test_Check(mwui_arrow_box(b, n, mwui_theme_shared(), 1.0f, 72, false, &zone) && same_box(zone, picture), "the box of an arrow is its picture");
    const MwuiRect tab = box_of(b, n, 71)->rect;
    const MwuiRect edge = mwui_tab_arrow(mwui_theme_shared(), 1.0f, tab, tab.y1 - tab.y0, false);
    Test_Check(mwui_arrow_box(b, n, mwui_theme_shared(), 1.0f, 71, false, &zone) && same_box(zone, (MwuiRect){tab.x0, tab.y0, edge.x1, tab.y1}),
               "and for a tab selector all from it to the edge of the row");
    const MwuiRect left = mwui_tab_arrow(mwui_theme_shared(), 1.0f, tab, 10.0f, false);
    const MwuiRect right = mwui_tab_arrow(mwui_theme_shared(), 1.0f, tab, 10.0f, true);
    Test_Check(fabsf((left.x0 - tab.x0) - (tab.x1 - right.x1)) < 0.01f && fabsf(left.x0 - tab.x0 - mwui_theme_shared()->spacing.pad) < 0.01f,
               "the arrows of a tab selector stand one pad off the two edges of its row");
    Test_Check(!mwui_arrow_box(b, n, mwui_theme_shared(), 1.0f, 99, false, &zone) &&
                   !mwui_arrow_box(NULL, 0, NULL, 1.0f, 71, false, &zone),
               "a row that is not there has no arrow");
    Test_Check(!mwui_arrow_box(b, n, mwui_theme_shared(), 1.0f, 72, true, &zone), "a picture that names no row is no arrow of it");
}

/* The two kinds of selector and what a press does on each part: a tab selector and a choice are stepped through, a mode is picked. */
enum { ZONE_TAB = 91, ZONE_STEP, ZONE_PICK };
static const MwuiNode k_zone_children[] = {
    {.kind = MWUI_TABS, .id = ZONE_TAB, .text_key = "=TAB", .cells = {40, 10, 200, 15}},
    {.kind = MWUI_CHOICE, .id = ZONE_STEP, .bare = 1, .cells = {40, 40, 200, 16}},
    {.kind = MWUI_IMAGE, .turns_back = ZONE_STEP, .cells = {44, 43, 4, 10}},
    {.kind = MWUI_IMAGE, .turns_on = ZONE_STEP, .cells = {232, 43, 4, 10}},
    {.kind = MWUI_CHOICE, .id = ZONE_PICK, .bare = 1, .picks = 1, .say = MWUI_SAY_PRESS, .cells = {40, 80, 200, 80}},
    {.kind = MWUI_IMAGE, .turns_back = ZONE_PICK, .cells = {44, 100, 4, 10}},
    {.kind = MWUI_IMAGE, .turns_on = ZONE_PICK, .cells = {232, 100, 4, 10}},
    {.kind = MWUI_VIEWPORT, .graphic_of = ZONE_PICK, .cells = {120, 84, 40, 40}},
    {.kind = MWUI_LABEL, .id = ZONE_PICK, .text_key = "=MODE", .bare = 1, .cells = {80, 142, 120, 14}},
};
static const MwuiNode k_zone_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(k_zone_children)};
enum { ZONE_BOXES = 1 + sizeof k_zone_children / sizeof k_zone_children[0], ZONE_GRAPHIC = 8, ZONE_WORDS = 9 };

/* The middle of an arrow of a selector. */
static MoTechPointerPoint arrow_middle(const MwuiBox *b, int n, int id, bool right)
{
    const MwuiRect row = box_of(b, n, id)->rect;
    const MwuiBox *picture = mwui_arrow_picture(b, n, id, right);
    const MwuiRect at = picture ? picture->rect : mwui_tab_arrow(mwui_theme_shared(), 1.0f, row, row.y1 - row.y0, right);
    return (MoTechPointerPoint){0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1)};
}

/* All six clicks of every selector: the left arrow goes back under both buttons, the right one goes on under the left button and does
 * nothing under the right one, and what stands between them goes back under the right button. Under the left one it goes on, or accepts
 * a choice that picks. */
static void six_click_zones(void)
{
    static const struct {
        int id;
        MwuiActionKind middle;
    } rows[] = {{ZONE_TAB, MWUI_ACT_ADJUST}, {ZONE_STEP, MWUI_ACT_ADJUST}, {ZONE_PICK, MWUI_ACT_ACTIVATE}};
    MwuiBox b[12];
    const int n = solve(&k_zone_page, b);
    Test_Check(n == ZONE_BOXES, "the page of selectors solves");
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        const int id = rows[i].id;
        const MoTechPointerPoint left = arrow_middle(b, n, id, false), right = arrow_middle(b, n, id, true);
        const MoTechPointerPoint middle = {0.5f * (left.x + right.x), left.y};
        const struct {
            MoTechPointerPoint at;
            MoTechPointerEventKind press;
            MwuiActionKind kind;
            int delta;
        } clicks[] = {{left, MOTECH_POINTER_PRESS, MWUI_ACT_ADJUST, -1},
                      {left, MOTECH_POINTER_BACK, MWUI_ACT_ADJUST, -1},
                      {middle, MOTECH_POINTER_PRESS, rows[i].middle, rows[i].middle == MWUI_ACT_ADJUST ? 1 : 0},
                      {middle, MOTECH_POINTER_BACK, MWUI_ACT_ADJUST, -1},
                      {right, MOTECH_POINTER_PRESS, MWUI_ACT_ADJUST, 1},
                      {right, MOTECH_POINTER_BACK, MWUI_ACT_NONE, 0}};
        for (size_t k = 0; k < sizeof clicks / sizeof clicks[0]; k++) {
            MwuiNav nav;
            mwui_nav_init(&nav, b, n);
            const bool still = clicks[k].kind == MWUI_ACT_NONE;
            nav.focus = still ? ZONE_BOXES : ZONE_TAB; /* on another row than the one of the click, or on none */
            const int before = nav.focus;
            const MwuiAction a = point(&nav, b, n, clicks[k].press, clicks[k].at.x, clicks[k].at.y);
            Test_Check(a.kind == clicks[k].kind && a.delta == clicks[k].delta && a.id == (still ? 0 : id), "each zone answers each button");
            Test_Check(nav.focus == (still ? before : id), "a click that turns or accepts takes the focus, and the omitted one leaves it");
            const int turn = mwui_nav_take_events(&nav) & MWUI_EVENT_TURN;
            Test_Check((turn != 0) == (a.delta != 0), "and only a turn is heard as one");
        }
    }
}

/* A choice that picks accepts on its words, on its graphic and in the grace around both, and nowhere else. */
static void graphic_grace(void)
{
    MwuiBox b[12];
    MwuiNav nav;
    const int n = solve(&k_zone_page, b);
    mwui_nav_init(&nav, b, n);
    nav.focus = ZONE_PICK;
    const MwuiRect graphic = b[ZONE_GRAPHIC].rect, words = b[ZONE_WORDS].rect;
    const float x = 0.5f * (graphic.x0 + graphic.x1), y = 0.5f * (graphic.y0 + graphic.y1);
    const float in = MWUI_POINTER_REACH - 0.5f, out = MWUI_POINTER_REACH + 0.5f;
    const struct {
        float x, y;
        MwuiPart part;
    } spots[] = {{x, y, MWUI_PART_PICK},
                 {graphic.x0 + 0.5f, graphic.y0 + 0.5f, MWUI_PART_PICK},
                 {graphic.x0 - in, y, MWUI_PART_PICK},
                 {graphic.x1 + in, y, MWUI_PART_PICK},
                 {x, graphic.y1 + in, MWUI_PART_PICK},
                 {graphic.x0 - out, y, MWUI_PART_GAP},
                 {graphic.x1 + out, y, MWUI_PART_GAP},
                 {x, graphic.y1 + out, MWUI_PART_GAP},
                 {words.x0 + 1.0f, words.y0 + 1.0f, MWUI_PART_PICK},
                 {words.x0 - in, words.y0 + 1.0f, MWUI_PART_PICK},
                 {words.x0 - out, words.y0 + 1.0f, MWUI_PART_GAP}};
    for (size_t i = 0; i < sizeof spots / sizeof spots[0]; i++) {
        const bool picks = spots[i].part == MWUI_PART_PICK;
        Test_Check(part_near(b, n, ZONE_PICK, spots[i].x, spots[i].y) == spots[i].part,
                   "the bound of the graphic has its grace on every side");
        MwuiAction a = point(&nav, b, n, MOTECH_POINTER_PRESS, spots[i].x, spots[i].y);
        Test_Check(a.kind == (picks ? MWUI_ACT_ACTIVATE : MWUI_ACT_NONE) && a.delta == 0, "a press there accepts, and one on bare glass does nothing");
        a = point(&nav, b, n, MOTECH_POINTER_RELEASE, spots[i].x, spots[i].y);
        Test_Check(a.kind == MWUI_ACT_NONE, "its release does nothing");
        a = point(&nav, b, n, MOTECH_POINTER_BACK, spots[i].x, spots[i].y);
        Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == ZONE_PICK && a.delta == -1, "a right press goes back on all of it");
    }
    nav.focus = ZONE_TAB;
    const MwuiAction a = point(&nav, b, n, MOTECH_POINTER_PRESS, graphic.x1 + out, y);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == ZONE_PICK && nav.focus == ZONE_PICK, "a press on its bare glass still takes the cursor to it");

    /* A graphic as wide as its row leaves the arrows their presses. */
    static const MwuiNode wide[] = {
        {.kind = MWUI_CHOICE, .id = ZONE_PICK, .bare = 1, .picks = 1, .cells = {40, 80, 200, 40}},
        {.kind = MWUI_VIEWPORT, .graphic_of = ZONE_PICK, .cells = {40, 80, 200, 40}},
        {.kind = MWUI_IMAGE, .turns_back = ZONE_PICK, .cells = {44, 95, 4, 10}},
        {.kind = MWUI_IMAGE, .turns_on = ZONE_PICK, .cells = {232, 95, 4, 10}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(wide)};
    const int count = solve(&page, b);
    for (int right = 0; right < 2; right++) {
        const MoTechPointerPoint at = arrow_middle(b, count, ZONE_PICK, right != 0);
        Test_Check(part_near(b, count, ZONE_PICK, at.x, at.y) == (right ? MWUI_PART_ON : MWUI_PART_BACK),
                   "an arrow comes before the graphic behind it");
    }
    Test_Check(mwui_target_at(NULL, 0, mwui_theme_shared(), 1.0f, x, y).id == 0 && mwui_target_at(b, count, NULL, 1.0f, x, y).id == 0 &&
                   mwui_target_at(b, MWUI_HIT_MAX_BOXES + 1, mwui_theme_shared(), 1.0f, x, y).id == 0,
               "no boxes, no theme and too many boxes take nothing");
}

/* A selector is found by its own id and by that of a button over its middle, and by no other. */
static void selector_of_a_row(void)
{
    enum { ROW = 101, TAKE, ARROW, PLAIN };
    static const MwuiNode children[] = {
        {.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .cells = {40, 10, 100, 16}},
        {.kind = MWUI_BUTTON, .id = TAKE, .turns_back = ROW, .cells = {70, 10, 40, 16}},
        {.kind = MWUI_BUTTON, .id = ARROW, .turns_back = ARROW, .cells = {160, 10, 10, 16}},
        {.kind = MWUI_BUTTON, .id = PLAIN, .cells = {180, 10, 40, 16}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[8];
    const int n = solve(&page, b);
    Test_Check(mwui_selector_of(b, n, ROW) == &b[1] && mwui_selector_of(b, n, TAKE) == &b[1], "the row and the button over it are one selector");
    Test_Check(!mwui_selector_of(b, n, ARROW) && !mwui_selector_of(b, n, PLAIN) && !mwui_selector_of(b, n, 0) && !mwui_selector_of(b, n, 999),
               "a plain button, an arrow of a grid and no row are none");
}

/* On a choice as tall as a panel only the arrow itself turns back under a left press. A right press turns back anywhere on a choice
 * or tab selector but on its right arrow, where it does nothing, and goes back from every other row, a disabled choice and empty space. */
static void right_press_turns_back(void)
{
    enum { TAB = 81, TALL, LEVEL, GO, SHUT, TAKE, PREV, NEXT, GONE };
    static const MwuiNode children[] = {
        {.kind = MWUI_TABS, .id = TAB, .text_key = "=TAB", .cells = {40, 5, 200, 15}},
        {.kind = MWUI_CHOICE, .id = TALL, .bare = 1, .cells = {40, 30, 200, 80}},
        {.kind = MWUI_IMAGE, .turns_back = TALL, .cells = {50, 35, 4, 10}},
        {.kind = MWUI_IMAGE, .id = TALL, .turns_on = TALL, .cells = {226, 35, 4, 10}},
        {.kind = MWUI_SLIDER, .id = LEVEL, .cells = {40, 125, 200, 15}},
        {.kind = MWUI_BUTTON, .id = GO, .cells = {40, 155, 200, 15}},
        {.kind = MWUI_CHOICE, .id = SHUT, .disabled = 1, .cells = {40, 185, 200, 15}},
        {.kind = MWUI_BUTTON, .id = TAKE, .turns_back = TALL, .press = MWUI_PRESS_KEEPS, .cells = {110, 90, 60, 20}},
        {.kind = MWUI_BUTTON, .id = PREV, .turns_back = PREV, .press = MWUI_PRESS_KEEPS, .cells = {260, 5, 10, 60}},
        {.kind = MWUI_BUTTON, .id = NEXT, .turns_back = PREV, .press = MWUI_PRESS_KEEPS, .cells = {260, 85, 10, 60}},
        {.kind = MWUI_BUTTON, .id = GONE, .turns_back = SHUT, .press = MWUI_PRESS_KEEPS, .cells = {260, 165, 10, 40}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[12];
    MwuiNav nav;
    const int n = solve(&page, b);
    Test_Check(n == 12, "the page solves");
    mwui_nav_init(&nav, b, n);
    const MwuiRect tall = box_of(b, n, TALL)->rect, left = b[3].rect, right = b[4].rect;
    const struct {
        float x, y;
        int delta;
    } presses[] = {{0.5f * (left.x0 + left.x1), 0.5f * (left.y0 + left.y1), -1},
                   {0.5f * (right.x0 + right.x1), 0.5f * (right.y0 + right.y1), 1},
                   {0.5f * (tall.x0 + tall.x1), 0.5f * (tall.y0 + tall.y1), 1},
                   {0.5f * (left.x0 + left.x1), tall.y1 - 2.0f, 1}};
    for (size_t i = 0; i < sizeof presses / sizeof presses[0]; i++) {
        MwuiAction a = point(&nav, b, n, MOTECH_POINTER_PRESS, presses[i].x, presses[i].y);
        Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == TALL && a.delta == presses[i].delta, "a left press turns on, and back on the left arrow");
        a = point(&nav, b, n, MOTECH_POINTER_RELEASE, presses[i].x, presses[i].y);
        Test_Check(a.kind == MWUI_ACT_NONE, "and its release does nothing");
        (void)mwui_nav_take_events(&nav);
        const bool on_right = i == 1;
        a = point(&nav, b, n, MOTECH_POINTER_BACK, presses[i].x, presses[i].y);
        Test_Check(on_right ? a.kind == MWUI_ACT_NONE : a.kind == MWUI_ACT_ADJUST && a.id == TALL && a.delta == -1 && nav.focus == TALL,
                   "a right press turns back anywhere on it but on the right arrow");
        Test_Check(mwui_nav_take_events(&nav) == (on_right ? 0 : MWUI_EVENT_TURN), "and a turn is heard as one");
    }
    static const struct {
        int id;
        bool turns;
    } rows[] = {{TAB, true}, {LEVEL, false}, {GO, false}, {SHUT, false}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        float x = 0, y = 0;
        centre(b, n, rows[i].id, &x, &y);
        const int before = nav.focus;
        const MwuiAction a = point(&nav, b, n, MOTECH_POINTER_BACK, x, y);
        Test_Check(rows[i].turns ? a.kind == MWUI_ACT_ADJUST && a.id == rows[i].id && a.delta == -1 && nav.focus == rows[i].id
                                 : a.kind == MWUI_ACT_BACK && a.id == 0 && nav.focus == before,
                   "a right press turns a tab selector back, and goes back from a row with nothing to turn");
    }
    Test_Check(point(&nav, b, n, MOTECH_POINTER_BACK, 1.0f, 239.0f).kind == MWUI_ACT_BACK, "a right press on nothing goes back");

    /* A button over a choice and the two arrows of a grid are arrows too: a right press turns back there and never leaves the page. */
    static const struct {
        int on;
        MwuiActionKind kind;
        int id, delta;
    } arrows[] = {{TAKE, MWUI_ACT_ADJUST, TALL, -1}, {PREV, MWUI_ACT_ACTIVATE, PREV, 0}, {NEXT, MWUI_ACT_ACTIVATE, PREV, 0},
                  {GONE, MWUI_ACT_NONE, 0, 0}};
    for (size_t i = 0; i < sizeof arrows / sizeof arrows[0]; i++) {
        float x = 0, y = 0;
        centre(b, n, arrows[i].on, &x, &y);
        const MwuiAction a = point(&nav, b, n, MOTECH_POINTER_BACK, x, y);
        Test_Check(a.kind == arrows[i].kind && a.id == arrows[i].id && a.delta == arrows[i].delta, "a right press on an arrow turns back");
    }
}

/* A press just beside the track sets the end it is next to, a press on the caption sets nothing, and a drag keeps its slider. */
static void beside_a_track(void)
{
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&k_options, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect row = box_of(b, n, VOLUME)->rect;
    const float y = (row.y0 + row.y1) * 0.5f, right = row.x1 - mwui_theme_shared()->spacing.pad;
    const float left = right - mwui_slider_track(mwui_theme_shared(), 1.0f, row.x1 - row.x0);
    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_PRESS, right + 3.0f, y);
    Test_Check(a.kind == MWUI_ACT_LEVEL && a.id == VOLUME && !(a.level < 1.0f), "a press past the right end is the whole level");
    a = point(&nav, b, n, MOTECH_POINTER_MOVE, left + 0.5f * (right - left), row.y1 + 100.0f);
    Test_Check(a.kind == MWUI_ACT_LEVEL && fabsf(a.level - 0.5f) < 0.001f, "a drag off the row keeps its place across");
    (void)point(&nav, b, n, MOTECH_POINTER_RELEASE, left, y);
    a = point(&nav, b, n, MOTECH_POINTER_PRESS, left - 0.25f * MWUI_ROW_GUTTER, y);
    Test_Check(a.kind == MWUI_ACT_LEVEL && !(a.level > 0.0f), "a press just left of the track is none");
    (void)point(&nav, b, n, MOTECH_POINTER_RELEASE, left, y);
    a = point(&nav, b, n, MOTECH_POINTER_PRESS, left - 0.75f * MWUI_ROW_GUTTER, y);
    Test_Check(a.kind == MWUI_ACT_NONE, "and one nearer to the words of the level sets nothing");
    (void)point(&nav, b, n, MOTECH_POINTER_RELEASE, left, y);
    a = point(&nav, b, n, MOTECH_POINTER_PRESS, row.x0 + 5.0f, y);
    Test_Check(a.kind == MWUI_ACT_NONE, "a press on the words of a slider sets no level");
}

/* A drag across a button that swipes turns once for each width of it, hovers nothing and presses nothing. A short one is a
 * press as on any button. */
static void swipes(void)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = YES, .swipes = 1}, {.kind = MWUI_BUTTON, .id = NO}};
    static const MwuiNode page = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    float x = 0, y = 0, other_x = 0, other_y = 0;
    centre(b, n, YES, &x, &y);
    centre(b, n, NO, &other_x, &other_y);
    const float wide = box_of(b, n, YES)->rect.x1 - box_of(b, n, YES)->rect.x0;

    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, x, y);
    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_MOVE, other_x, other_y);
    Test_Check(a.kind == MWUI_ACT_NONE, "a move under a swipe press hovers nothing");
    a = point(&nav, b, n, MOTECH_POINTER_MOVE, x - wide, y);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == YES && a.delta == -1, "a drag of a width to the left turns on");
    a = point(&nav, b, n, MOTECH_POINTER_MOVE, x, y);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.delta == 1, "and back to the right turns back");
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, x, y);
    Test_Check(a.kind == MWUI_ACT_NONE, "letting a swipe go presses nothing");

    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, x, y);
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, x + wide, y);
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.delta == 1, "a swipe with no move between still turns");

    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, x, y);
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, x + 0.25f * wide, y);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == YES, "a short drag is a press");

    (void)point(&nav, b, n, MOTECH_POINTER_MOVE, other_x, other_y);
    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, other_x, other_y);
    a = point(&nav, b, n, MOTECH_POINTER_MOVE, x, y);
    Test_Check(a.kind == MWUI_ACT_FOCUS && a.id == YES, "a move under a press on any other button still hovers");
    (void)point(&nav, b, n, MOTECH_POINTER_RELEASE, x, y);
    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, other_x, other_y);
    a = point(&nav, b, n, MOTECH_POINTER_RELEASE, other_x + wide, other_y);
    Test_Check(a.kind == MWUI_ACT_NONE, "a press on any other button swipes nothing");
}

/* On a page that scrolls upright a wheel answers the rows above or under those that show, over a row and between two. A row that takes the
 * wheel keeps it, and no cursor moves. */
static void wheel_scrolls_an_upright_page(void)
{
    enum { PLACE = 81, TURNS = 82 };
    static const MwuiNode children[] = {{.kind = MWUI_BUTTON, .id = PLACE, .press = MWUI_PRESS_PICKS, .cells = {20, 40, 16, 12}},
                                        {.kind = MWUI_BUTTON, .id = TURNS, .press = MWUI_PRESS_PICKS, .wheels = 1, .cells = {120, 40, 16, 12}}};
    static const MwuiNode page = {.kind = MWUI_PAGE, .scrolls = MWUI_SCROLLS_UPRIGHT, MWUI_CHILDREN(children)};
    MwuiBox b[4];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect all = b[0].rect, place = box_of(b, n, PLACE)->rect, turns = box_of(b, n, TURNS)->rect;
    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_WHEEL, all.x1 - 20.0f, all.y1 - 20.0f);
    Test_Check(a.kind == MWUI_ACT_PAGE && a.delta == -1 && nav.focus == PLACE, "a notch up between the rows leads up");
    a = point(&nav, b, n, MOTECH_POINTER_WHEEL, 0.5f * (place.x0 + place.x1), 0.5f * (place.y0 + place.y1));
    Test_Check(a.kind == MWUI_ACT_PAGE && a.delta == -1 && nav.focus == PLACE, "and so does one over a row");
    a = point(&nav, b, n, MOTECH_POINTER_WHEEL, 0.5f * (turns.x0 + turns.x1), 0.5f * (turns.y0 + turns.y1));
    Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == TURNS && nav.focus == PLACE, "a row that takes the wheel turns");
}

/* On a page that scrolls sideways a wheel over empty glass turns the page. On any other page it turns nothing. */
static void wheel_turns_the_page(void)
{
    static const MwuiNode children[] = {{.kind = MWUI_BUTTON, .id = YES, .cells = {20, 40, 16, 12}}};
    static const MwuiNode page = {.kind = MWUI_PAGE, .scrolls = MWUI_SCROLLS_SIDEWAYS, MWUI_CHILDREN(children)};
    static const MwuiNode still = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[4];
    MwuiNav nav;
    int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect all = b[0].rect;
    const float x = all.x1 - 20.0f, y = all.y1 - 20.0f;
    MwuiAction a = point(&nav, b, n, MOTECH_POINTER_WHEEL, x, y);
    Test_Check(a.kind == MWUI_ACT_PAGE && a.delta == -1 && nav.focus == YES, "a notch up shows the page before");
    n = solve(&still, b);
    mwui_nav_init(&nav, b, n);
    a = point(&nav, b, n, MOTECH_POINTER_WHEEL, x, y);
    Test_Check(a.kind == MWUI_ACT_NONE, "a page that stands still answers nothing");
}

/* The outline a point shows and the answer a press there gives are read from the same place, so they never disagree. */
static void press_matches_target(const MwuiBox *b, int n, float scale, float x, float y)
{
    static uint64_t serial = 1u << 20u;
    const MwuiTarget on = mwui_target_at(b, n, mwui_theme_shared(), scale, x, y);
    MwuiNav nav;
    mwui_nav_init(&nav, b, n);
    nav.focus = 0;
    MoTechPointerEvent event = {.serial = ++serial, .kind = MOTECH_POINTER_MOVE, .point = {x, y}};
    MwuiAction a;
    Test_Check(mwui_nav_pointer(&nav, b, n, mwui_theme_shared(), scale, &event, &a) == MOTECH_OK && nav.hover == on.id,
               "the hover is on the target");
    event = (MoTechPointerEvent){.serial = ++serial, .kind = MOTECH_POINTER_PRESS, .point = {x, y}};
    Test_Check(mwui_nav_pointer(&nav, b, n, mwui_theme_shared(), scale, &event, &a) == MOTECH_OK, "a press is taken");
    switch (on.part) {
    case MWUI_PART_BACK:
    case MWUI_PART_ON:
    case MWUI_PART_STEP:
        Test_Check(a.kind == MWUI_ACT_ADJUST && a.id == on.id && a.delta == (on.part == MWUI_PART_BACK ? -1 : 1), "a part that turns turns its way");
        return;
    case MWUI_PART_PICK:
        Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == on.id, "the words and the graphic accept");
        return;
    case MWUI_PART_TRACK:
        Test_Check(a.kind == MWUI_ACT_LEVEL && a.id == on.id, "the track sets a level");
        return;
    case MWUI_PART_GAP:
    case MWUI_PART_NONE:
        break;
    }
    Test_Check(a.kind == MWUI_ACT_NONE, "nothing else answers a press");
    event = (MoTechPointerEvent){.serial = ++serial, .kind = MOTECH_POINTER_RELEASE, .point = {x, y}};
    Test_Check(mwui_nav_pointer(&nav, b, n, mwui_theme_shared(), scale, &event, &a) == MOTECH_OK, "a release is taken");
    const MwuiBox *row = on.id != 0 ? box_of(b, n, on.id) : NULL;
    const bool button = row && row->node->kind == MWUI_BUTTON;
    Test_Check(button ? a.kind == MWUI_ACT_ACTIVATE && a.id == on.id : a.kind == MWUI_ACT_NONE, "a click lands on the row of the target or on none");
}

/* Hover and clicks agree on every point of a page with every kind of row, at every size. */
static void hover_and_clicks_agree(void)
{
    static const MwuiNode children[] = {
        {.kind = MWUI_TABS, .id = 201, .text_key = "=TAB", .cells = {40, 10, 200, 15}},
        {.kind = MWUI_CHOICE, .id = 202, .bare = 1, .cells = {40, 30, 26, 14}},
        {.kind = MWUI_IMAGE, .turns_back = 202, .cells = {42, 33, 4, 8}},
        {.kind = MWUI_IMAGE, .turns_on = 202, .cells = {60, 33, 4, 8}},
        {.kind = MWUI_BUTTON, .id = 203, .cells = {70, 30, 60, 14}},
        {.kind = MWUI_BUTTON, .id = 204, .disabled = 1, .cells = {100, 26, 40, 14}},
        {.kind = MWUI_SLIDER, .id = 205, .text_key = "=LEVEL", .value_key = "=5", .cells = {40, 50, 200, 15}},
        {.kind = MWUI_CHOICE, .id = 206, .bare = 1, .picks = 1, .cells = {40, 72, 120, 60}},
        {.kind = MWUI_IMAGE, .turns_back = 206, .cells = {44, 90, 4, 10}},
        {.kind = MWUI_IMAGE, .turns_on = 206, .cells = {152, 90, 4, 10}},
        {.kind = MWUI_VIEWPORT, .graphic_of = 206, .cells = {80, 76, 40, 36}},
        {.kind = MWUI_LABEL, .id = 206, .text_key = "=MODE", .bare = 1, .cells = {70, 116, 60, 12}},
        {.kind = MWUI_BUTTON, .id = 207, .cells = {166, 72, 40, 60}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    static const float sizes[][2] = {{320, 240}, {1920, 1080}, {3440, 1440}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        MwuiBox b[16];
        const float w = sizes[i][0], h = sizes[i][1], scale = 3.0f * fminf(w / 4.0f, h / 3.0f) / 240.0f;
        const int n = mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0, 0, w, h}, scale, b, 16);
        Test_Check(n == 14, "the page solves");
        for (int down = 0; down < 90; down++)
            for (int across = 0; across < 120; across++)
                press_matches_target(b, n, scale, w * ((float)across + 0.5f) / 120.0f, 0.65f * h * ((float)down + 0.5f) / 90.0f);
        const MwuiRect row = box_of(b, n, 207)->rect;
        const float y = 0.5f * (row.y0 + row.y1), reach = MWUI_POINTER_REACH * scale;
        Test_Check(row_near(b, n, scale, row.x1 + 0.98f * reach, y) == 207 && row_near(b, n, scale, row.x1 + 1.02f * reach, y) == 0,
                   "the reach grows with the window");
    }
}

/* Two arrows nearer to each other than twice the reach share the room between them at its middle, and neither takes any of the other. */
static void narrow_selector(void)
{
    enum { ROW = 211 };
    static const MwuiNode children[] = {
        {.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .cells = {40, 40, 20, 14}},
        {.kind = MWUI_IMAGE, .turns_back = ROW, .cells = {42, 42, 4, 10}},
        {.kind = MWUI_IMAGE, .turns_on = ROW, .cells = {54, 42, 4, 10}},
    };
    static const MwuiNode words[] = {
        {.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .cells = {40, 40, 40, 14}},
        {.kind = MWUI_IMAGE, .turns_back = ROW, .cells = {42, 42, 4, 10}},
        {.kind = MWUI_IMAGE, .turns_on = ROW, .cells = {74, 42, 4, 10}},
        {.kind = MWUI_LABEL, .id = ROW, .text_key = "=ON", .bare = 1, .cells = {50, 42, 20, 10}},
    };
    static const MwuiNode bare = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)}, worded = {.kind = MWUI_PAGE, MWUI_CHILDREN(words)};
    MwuiBox b[8];
    int n = solve(&bare, b);
    MwuiRect left = b[2].rect, right = b[3].rect;
    float y = 0.5f * (left.y0 + left.y1), middle = 0.5f * (left.x1 + right.x0);
    Test_Check(right.x0 - left.x1 < 2.0f * MWUI_POINTER_REACH, "the arrows stand near each other");
    Test_Check(part_near(b, n, ROW, middle - 0.1f, y) == MWUI_PART_BACK && part_near(b, n, ROW, middle + 0.1f, y) == MWUI_PART_ON,
               "the middle parts them");
    Test_Check(part_near(b, n, ROW, right.x0 + 0.1f, y) == MWUI_PART_ON && part_near(b, n, ROW, left.x1 - 0.1f, y) == MWUI_PART_BACK,
               "and each keeps all of its own");
    n = solve(&worded, b);
    left = b[2].rect;
    right = b[3].rect;
    const MwuiRect text = b[4].rect;
    y = 0.5f * (left.y0 + left.y1);
    middle = 0.5f * (left.x1 + text.x0);
    Test_Check(part_near(b, n, ROW, text.x0 + 0.1f, y) == MWUI_PART_STEP && part_near(b, n, ROW, text.x1 - 0.1f, y) == MWUI_PART_STEP,
               "the words keep all of their own beside an arrow");
    Test_Check(part_near(b, n, ROW, middle - 0.1f, y) == MWUI_PART_BACK && part_near(b, n, ROW, middle + 0.1f, y) == MWUI_PART_STEP &&
                   part_near(b, n, ROW, 0.5f * (text.x1 + right.x0) + 0.1f, y) == MWUI_PART_ON,
               "and share the room between with it");
}

/* A greyed row takes nothing on it and near it, also over a live row, and a row that holds the point wins over a nearer edge. */
static void greyed_rows(void)
{
    enum { UNDER = 221, SHUT, BESIDE, OVER };
    static const MwuiNode children[] = {
        {.kind = MWUI_BUTTON, .id = UNDER, .cells = {40, 40, 100, 40}},
        {.kind = MWUI_BUTTON, .id = SHUT, .disabled = 1, .cells = {60, 50, 40, 15}},
        {.kind = MWUI_BUTTON, .id = BESIDE, .cells = {146, 40, 40, 40}},
        {.kind = MWUI_BUTTON, .id = OVER, .cells = {120, 50, 24, 15}},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, MWUI_CHILDREN(children)};
    MwuiBox b[8];
    MwuiNav nav;
    const int n = solve(&page, b);
    mwui_nav_init(&nav, b, n);
    const MwuiRect shut = b[2].rect, beside = b[3].rect, over = b[4].rect;
    const float x = 0.5f * (shut.x0 + shut.x1), y = 0.5f * (shut.y0 + shut.y1);
    Test_Check(row_near(b, n, 1.0f, x, y) == 0 && mwui_hit(b, n, x, y) == 0, "a greyed row over a live one takes the point from it");
    (void)point(&nav, b, n, MOTECH_POINTER_PRESS, x, y);
    Test_Check(point(&nav, b, n, MOTECH_POINTER_RELEASE, x, y).kind == MWUI_ACT_NONE, "and a click on it does nothing");
    Test_Check(row_near(b, n, 1.0f, x, shut.y1 + 0.5f) == UNDER, "just off it the row under it holds the point");
    const float gap = beside.x0 - over.x1;
    Test_Check(gap > 1.0f && gap < MWUI_POINTER_REACH && row_near(b, n, 1.0f, over.x1 + 0.25f * gap, y) == OVER &&
                   row_near(b, n, 1.0f, beside.x0 - 0.25f * gap, y) == BESIDE,
               "two rows share the room between them");
    Test_Check(row_near(b, n, 1.0f, over.x0 - 0.1f, y) == UNDER, "a row that holds the point wins over one with an edge beside it");
    b[4].focusable = 0;
    Test_Check(row_near(b, n, 1.0f, over.x1 + 0.25f * gap, y) == 0 && row_near(b, n, 1.0f, beside.x0 - 0.25f * gap, y) == BESIDE,
               "and a greyed one keeps its half of that room");
}

int main(void)
{
    hover_and_clicks_agree();
    narrow_selector();
    greyed_rows();
    wheel_turns_the_page();
    wheel_scrolls_an_upright_page();
    swipes();
    near_a_row();
    hover_is_heard_once();
    empty_space();
    pick_then_go();
    left_arrow_and_the_rest();
    six_click_zones();
    graphic_grace();
    selector_of_a_row();
    right_press_turns_back();
    beside_a_track();
    sizes_and_broken_input();
    confirmation();
    pointer();
    slider();
    choice_row();
    slider_track();
    steps_and_strap();
    refusals_and_stale_focus();
    return 0;
}
