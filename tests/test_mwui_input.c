/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a declarative menu (code/ui/mwui_input.c): focus moves, accept, back, slider turns and the pointer, over a
 * confirmation page of a prompt, YES and NO, and a page with a slider. */
#include "ui/mwui_input.h"
#include "test_check.h"

enum { YES = 986, NO = 987, VOLUME = 5, PLAY = 6 };

static const MwuiNode k_confirm_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "prompt"},
    {.kind = MWUI_BUTTON, .id = YES, .text_key = "yes"},
    {.kind = MWUI_BUTTON, .id = NO, .text_key = "no"},
};
static const MwuiNode k_confirm = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_confirm_rows)};

static const MwuiNode k_options_rows[] = {
    {.kind = MWUI_SLIDER, .id = VOLUME},
    {.kind = MWUI_BUTTON, .id = PLAY},
};
static const MwuiNode k_options = {.kind = MWUI_VBOX, MWUI_CHILDREN(k_options_rows)};

static int solve(const MwuiNode *root, MwuiBox *boxes)
{
    return mwui_layout(root, mwui_theme_shared(), (MwuiRect){0, 0, 320, 240}, 1.0f, boxes, 8);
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

static void refusals_and_stale_focus(void)
{
    MwuiBox b[8];
    MwuiNav nav = {.focus = NO};
    const int n = solve(&k_options, b);
    MwuiAction a = mwui_nav_input(&nav, b, n, MWUI_IN_ACCEPT, 0, 0);
    Test_Check(a.kind == MWUI_ACT_ACTIVATE && a.id == VOLUME, "a focus that left the tree is replaced by the first focusable box");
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

int main(void)
{
    confirmation();
    pointer();
    slider();
    choice_row();
    refusals_and_stale_focus();
    return 0;
}
