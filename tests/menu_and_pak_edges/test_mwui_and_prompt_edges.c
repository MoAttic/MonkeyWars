/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Boundary cases of the menu lifecycle at odd render rates, the theme table under odd window sizes and broken
 * numbers, and the prompt line under every buffer size and odd words.
 */
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_seat.h"
#include "input/tests/in_test_support.h"
#include "motech/engine.h"
#include "test_check.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/menu_transition.h"
#include "ui/prompt_line.h"
#include "ui/tests/ui_test_pack.h"
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { GUARD = 0x5A };

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/* A closed panel that grows from its middle. */
static MenuRun panel(void)
{
    MenuRun run;
    menu_run_init(&run, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT);
    return run;
}

/* True while the panel stays in the range of its curves. */
static bool in_range(const MenuRun *run)
{
    const MenuPose pose = menu_run_view(run, 0.0).pose;
    return pose.rows.x >= 0.0f && pose.rows.x <= 1.0f && pose.rows.y >= 0.0f && pose.rows.y <= 1.2f + 1e-4f;
}

/* Runs one whole opening or closing, a step a render. */
static void play(MenuRun *run, unsigned rate, bool closing)
{
    float last_x = menu_run_view(run, 0.0).pose.rows.x;
    int ends = 0;
    const unsigned end = closing ? MWUI_EVENT_CLOSED : MWUI_EVENT_OPENED;
    const double takes = menu_anim_seconds(closing ? run->out : run->in);
    Test_Check(closing ? menu_run_close(run, MENU_SOUND_NONE) : menu_run_open(run, MENU_SOUND_NONE), "a lifecycle starts");
    for (unsigned frame = 1; frame <= rate / 2u; ++frame) { /* half a second, a lifecycle takes a fifth */
        if ((menu_run_step(run, 1.0 / rate) & end) != 0u) {
            ++ends;
            Test_Check(fabs((double)frame / rate - takes) < 1.0 / rate + 1e-6, "a lifecycle ends when its time is up");
        }
        Test_Check(in_range(run), "a render stays inside the curve");
        const float x = menu_run_view(run, 0.0).pose.rows.x;
        Test_Check(closing ? x <= last_x + 1e-5f : x + 1e-5f >= last_x, "the width never turns back");
        last_x = x;
    }
    Test_Check(ends == 1, "a lifecycle ends once");
}

static void odd_render_rates(void)
{
    static const unsigned rates[] = {30, 31, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        MenuRun run = panel();
        play(&run, rates[r], false);
        const MenuView open = menu_run_view(&run, 0.0);
        Test_Check(open.visible && !open.moving && near(open.pose.rows.x, 1.0f) && near(open.pose.rows.y, 1.0f), "the panel ends open");
        play(&run, rates[r], true);
        const MenuView shut = menu_run_view(&run, 0.0);
        Test_Check(!shut.visible && shut.pose.rows.x == 0.0f && shut.pose.rows.y == 0.0f, "the panel ends closed");
    }
}

/* A reversal at any time of either curve still ends, and flipping every step never leaves the panel's range. */
static void reversals_at_every_time(void)
{
    enum { TIMES = 60 };
    for (int closing = 0; closing < 2; ++closing) {
        for (int at = 0; at <= TIMES; ++at) {
            MenuRun run = panel();
            if (closing) {
                menu_run_show(&run);
                (void)menu_run_close(&run, MENU_SOUND_NONE);
            } else {
                (void)menu_run_open(&run, MENU_SOUND_NONE);
            }
            (void)menu_run_step(&run, 0.2 * at / TIMES);
            Test_Check(closing ? menu_run_open(&run, MENU_SOUND_NONE) : menu_run_close(&run, MENU_SOUND_NONE), "a reversal starts");
            Test_Check(in_range(&run), "a reversal keeps the panel in range");
            const unsigned end = closing ? MWUI_EVENT_OPENED : MWUI_EVENT_CLOSED;
            int ends = 0;
            double ended = 0.0;
            for (int i = 1; i <= 100; ++i) {
                const unsigned events = menu_run_step(&run, 0.005);
                Test_Check((events & ((unsigned)MWUI_EVENT_OPENED | (unsigned)MWUI_EVENT_CLOSED) & ~end) == 0u,
                           "a reversed lifecycle ends the new way");
                if ((events & end) != 0u) {
                    ++ends;
                    ended = i * 0.005;
                }
                Test_Check(in_range(&run), "a reversed panel stays in range");
            }
            Test_Check(ends == 1 && ended <= 0.2 + 0.006, "a reversed lifecycle ends once and soon");
        }
    }
    MenuRun run = panel();
    for (int i = 0; i < 100; ++i) {
        if (i % 2 != 0)
            (void)menu_run_close(&run, MENU_SOUND_NONE);
        else
            (void)menu_run_open(&run, MENU_SOUND_NONE);
        (void)menu_run_step(&run, 0.013);
        Test_Check(in_range(&run), "flapping stays in range");
    }
}

static const MwuiNode k_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "=TITLE"},
    {.kind = MWUI_BUTTON, .id = 1, .text_key = ""},
    {.kind = MWUI_BUTTON, .id = 2},
    {.kind = MWUI_SPACER, .weight = 1.0f},
    {.kind = MWUI_SLIDER, .id = 3},
};
static const MwuiNode k_panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_rows)};

enum { BOXES = 1 + (int)(sizeof k_rows / sizeof k_rows[0]) };

typedef struct {
    float w, h;
} Window;

static void odd_window_sizes(void)
{
    static const Window windows[] = {{1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}, {1.0f, 1.0f}};
    const MwuiTheme *theme = mwui_theme_shared();
    for (size_t i = 0; i < sizeof windows / sizeof windows[0]; ++i) {
        const float w = windows[i].w, h = windows[i].h;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        MwuiBox boxes[BOXES];
        const MwuiRect view = {0.0f, 0.0f, w, h};
        Test_Check(mwui_layout(&k_panel, theme, view, scale, boxes, BOXES) == BOXES, "every window lays the panel");
        for (int b = 0; b < BOXES; ++b) {
            const MwuiRect r = boxes[b].rect;
            Test_Check(isfinite(r.x0) && isfinite(r.y0) && isfinite(r.x1) && isfinite(r.y1), "a box is a number");
            Test_Check(r.x0 >= 0.0f && r.y0 >= 0.0f && r.x1 <= w + 0.01f && r.y1 <= h + 0.01f && r.x1 >= r.x0 &&
                           r.y1 >= r.y0,
                       "a box stays in its window");
        }
        float wide = -1.0f, tall = -1.0f;
        Test_Check(mwui_measure(&k_panel, theme, scale, &wide, &tall) && wide > 0.0f && tall > 0.0f && isfinite(wide) &&
                       isfinite(tall),
                   "every window measures the panel");
        const MwuiRect page = mwui_page_box(view, (MwuiCells){0, 0, MWUI_PAGE_COLUMNS, MWUI_PAGE_ROWS});
        Test_Check(page.x0 == 0.0f && page.y0 == 0.0f && page.x1 == w && page.y1 == h, "the whole grid is the window");
        /* A frame corner is 18 texels, 1/60 of the height of a window as wide as the design or wider. */
        if (w / theme->design_w >= h / theme->design_h)
            Test_Check(near(18.0f * MWUI_FRAME_TEXEL * scale, h / 60.0f), "a frame corner keeps its share");
    }
}

static void broken_dimensions(void)
{
    static const float bad[] = {0.0f, -0.0f, -1.0f, -20000.0f, NAN, INFINITY, -INFINITY};
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[BOXES];
    float wide = -1.0f, tall = -1.0f;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        const MwuiRect narrow = {0.0f, 0.0f, bad[i], 777.0f}, flat = {0.0f, 0.0f, 1337.0f, bad[i]};
        Test_Check(mwui_layout(&k_panel, theme, narrow, 1.0f, boxes, BOXES) == -1, "a broken width is refused");
        Test_Check(mwui_layout(&k_panel, theme, flat, 1.0f, boxes, BOXES) == -1, "a broken height is refused");
        const MwuiRect view = {0.0f, 0.0f, 1337.0f, 777.0f};
        Test_Check(mwui_layout(&k_panel, theme, view, bad[i], boxes, BOXES) == -1, "a broken scale is refused");
        Test_Check(!mwui_measure(&k_panel, theme, bad[i], &wide, &tall) && wide == -1.0f && tall == -1.0f,
                   "a broken scale measures nothing");
        Test_Check(mwui_panel_cross(&k_panel, theme, bad[i], 100.0f, 200.0f) == 0.0f, "a broken scale has no panel");
    }
    const MwuiRect view = {0.0f, 0.0f, 1337.0f, 777.0f};
    Test_Check(mwui_layout(&k_panel, theme, view, 1.0f, boxes, 0) == -1 &&
                   mwui_layout(&k_panel, theme, view, 1.0f, boxes, BOXES - 1) == -1 &&
                   mwui_layout(NULL, theme, view, 1.0f, boxes, BOXES) == -1 &&
                   mwui_layout(&k_panel, NULL, view, 1.0f, boxes, BOXES) == -1,
               "a short or missing argument is refused");
    MwuiSkinSpec spec = theme->skin[MWUI_SKIN_BUTTON];
    static const float texels[] = {0.0f, -1.0f, NAN, -INFINITY};
    for (size_t i = 0; i < sizeof texels / sizeof texels[0]; ++i) {
        spec.texel = texels[i];
        Test_Check(mwui_skin_texel(&spec) == 1.0f, "a texel that is not above zero counts as one");
    }
    Test_Check(mwui_theme_skin(theme, (MwuiSkin)-1) == NULL && mwui_theme_skin(theme, (MwuiSkin)INT_MAX) == NULL,
               "a skin id far out of range has no spec");
}

/* A report of any size is ended inside its capacity, and the count does not depend on the room. */
static void audit_report_is_bounded(void)
{
    static const MwuiTheme empty;
    /* The name, the design size, one path a skin, every colour, the equal text colours, 11 spacings, the
     * steps of the glass and its band. */
    enum { DEFECTS = 2 + (MWUI_SKIN_COUNT - 1) + MWUI_COLOR_COUNT + 1 + 11 - 1 + MWUI_GLASS_STEPS + 1, ROOM = 4096 };
    static const int capacities[] = {INT_MIN, -1, 0, 1, 2, 17, 64, ROOM};
    static char report[ROOM + 8];
    for (size_t i = 0; i < sizeof capacities / sizeof capacities[0]; ++i) {
        const int cap = capacities[i];
        memset(report, GUARD, sizeof report);
        Test_Check(mwui_theme_audit(&empty, report, cap) == DEFECTS, "an empty table has every defect");
        const size_t used = cap > 0 ? (size_t)cap : 0u;
        for (size_t b = used; b < sizeof report; ++b)
            Test_Check(report[b] == GUARD, "the audit writes nothing past its capacity");
        if (cap > 0)
            Test_Check(memchr(report, '\0', used) != NULL, "a report ends inside its capacity");
    }
    Test_Check(mwui_theme_audit(&empty, NULL, ROOM) == DEFECTS, "no report still counts");
    char line[64];
    Test_Check(mwui_theme_audit(NULL, line, (int)sizeof line) == 1 && strcmp(line, "theme: missing\n") == 0,
               "a missing table is one defect");
}

static void audit_refuses_broken_numbers(void)
{
    static const size_t above_zero[] = {
        offsetof(MwuiTheme, design_w),          offsetof(MwuiTheme, design_h),
        offsetof(MwuiTheme, spacing.pad),       offsetof(MwuiTheme, spacing.gap),
        offsetof(MwuiTheme, spacing.row_h),     offsetof(MwuiTheme, spacing.caption_h),
        offsetof(MwuiTheme, spacing.slider_w),  offsetof(MwuiTheme, spacing.scroll_w),
        offsetof(MwuiTheme, spacing.font_px),   offsetof(MwuiTheme, spacing.panel_max_w),
        offsetof(MwuiTheme, spacing.compact_h),
    };
    static const float bad[] = {0.0f, -1.0f, NAN, -INFINITY};
    for (size_t f = 0; f < sizeof above_zero / sizeof above_zero[0]; ++f) {
        for (size_t v = 0; v < sizeof bad / sizeof bad[0]; ++v) {
            MwuiTheme theme = *mwui_theme_shared();
            memcpy((unsigned char *)&theme + above_zero[f], &bad[v], sizeof bad[v]);
            Test_Check(mwui_theme_audit(&theme, NULL, 0) == 1, "each broken number is one defect");
        }
    }
    MwuiTheme theme = *mwui_theme_shared();
    theme.spacing.panel_min_w = NAN; /* also no floor for the widest panel */
    Test_Check(mwui_theme_audit(&theme, NULL, 0) == 2, "a panel width that is no number breaks the range too");
    theme = *mwui_theme_shared();
    theme.skin[MWUI_SKIN_BUTTON].texel = NAN;
    theme.skin_pad[MWUI_SKIN_PAUSE_BACKING].x = NAN;
    theme.skin_pad[MWUI_SKIN_BUTTON].y = -INFINITY;
    theme.skin[MWUI_SKIN_CONSOLE].pack_path = "";
    theme.name = "";
    Test_Check(mwui_theme_audit(&theme, NULL, 0) == 5, "a broken texel, pads, path and name are defects");
}

static const char k_enter_input[] = MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY";
static const char k_enter_line[] = "PRESS THE " MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY";
static const char k_unbound[] = "NO KEY BOUND TO CONFIRM";

typedef int (*LineFn)(char *out, size_t capacity);

/* Every capacity from none to room: a line that does not fit is emptied, and no byte past the capacity is touched. */
static void every_capacity(LineFn line, const char *whole, int status)
{
    const size_t need = strlen(whole) + 1;
    char out[PROMPT_LINE_BYTES + 8];
    for (size_t cap = 0; cap <= PROMPT_LINE_BYTES; ++cap) {
        memset(out, GUARD, sizeof out);
        const int got = line(out, cap);
        if (cap >= need) {
            Test_Check(got == status && strcmp(out, whole) == 0, "a line with room is whole");
        } else {
            Test_Check(got == MOTECH_ERR_INVALID, "a line without room is refused");
            Test_Check(cap == 0 || out[0] == '\0', "a refused line is empty");
        }
        for (size_t b = cap; b < sizeof out; ++b)
            Test_Check(out[b] == GUARD, "no byte past the capacity is written");
    }
}

static void bind_one(const char *key, int target)
{
    motech_config_unbind_all(IN_Config());
    Test_Check(IN_KeymapAssignMenu(IN_Config(), key, target) == MOTECH_OK, "the key binds");
}

static void confirm_lines_fit_or_empty(void)
{
    bind_one("enter", IN_MENU_CONFIRM);
    every_capacity(prompt_confirm_input, k_enter_input, MOTECH_OK);
    every_capacity(prompt_press_confirm, k_enter_line, MOTECH_OK);
    motech_config_unbind_all(IN_Config());
    every_capacity(prompt_confirm_input, k_unbound, MOTECH_ERR_NOT_FOUND);
    every_capacity(prompt_press_confirm, k_unbound, MOTECH_ERR_NOT_FOUND);
    Test_Check(prompt_confirm_input(NULL, 0) == MOTECH_ERR_INVALID &&
                   prompt_press_confirm(NULL, PROMPT_LINE_BYTES) == MOTECH_ERR_INVALID,
               "no buffer is refused");
}

static void pad_lines_fit(void)
{
    bind_one("pad3", IN_MENU_OPTIONS);
    for (int family = MOTECH_PROMPT_KEYBOARD + 1; family < MOTECH_PROMPT_FAMILY_COUNT; ++family) {
        for (int layout = 0; layout < 2; ++layout) {
            Test_Check(IN_SeatFamilySet(0, (MoTechPromptFamily)family) == MOTECH_OK &&
                           IN_SeatLayoutSet(0, layout ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM) ==
                               MOTECH_OK,
                       "Player 1 takes a pad");
            char line[PROMPT_LINE_BYTES];
            Test_Check(prompt_press_confirm(line, sizeof line) == MOTECH_OK, "every pad has a confirm line");
            Test_Check(strncmp(line, "PRESS THE " MWUI_CAP_MARK "cap/", 15) == 0 && strstr(line, " BUTTON") != NULL,
                       "a pad line names a button by its cap");
            Test_Check(prompt_strap("OPTIONS", line, sizeof line) == MOTECH_OK &&
                           strncmp(line, "OPTIONS " MWUI_CAP_MARK "cap/", 13) == 0,
                       "every pad has a strap cap");
        }
    }
    IN_SeatUnbind(0);
}

static void strap_takes_odd_words(void)
{
    enum { LONG = 4096 };
    static char words[LONG];
    static char out[LONG + PROMPT_LINE_BYTES];
    memset(words, 'W', sizeof words - 1);
    char line[PROMPT_LINE_BYTES];
    bind_one("f5", IN_MENU_OPTIONS);
    const char *cap = MWUI_CAP_MARK "cap/kb_f5" MWUI_CAP_MARK;
    Test_Check(prompt_strap(words, line, sizeof line) == MOTECH_ERR_INVALID && line[0] == '\0',
               "overlong words are refused, never cut");
    Test_Check(prompt_strap(words, out, sizeof out) == MOTECH_OK && strlen(out) == LONG - 1 + 1 + strlen(cap),
               "long words fit a long buffer");
    Test_Check(prompt_strap("", line, sizeof line) == MOTECH_OK && strcmp(line, cap) == 0, "empty words leave the cap alone");
    static const char odd[] = "%s%n%999d \xC3\x89 \xFF";
    Test_Check(prompt_strap(odd, line, sizeof line) == MOTECH_OK && strncmp(line, odd, sizeof odd - 1) == 0,
               "words are copied as bytes, never read as a format");
    motech_config_unbind_all(IN_Config());
    Test_Check(prompt_strap("", line, sizeof line) == MOTECH_OK && line[0] == '\0', "no words and no key is empty");
    Test_Check(prompt_strap(words, line, sizeof line) == MOTECH_ERR_INVALID && line[0] == '\0',
               "overlong words alone are refused");
    char one[1] = {GUARD};
    Test_Check(prompt_strap("", one, sizeof one) == MOTECH_OK && one[0] == '\0', "one byte holds an empty strap");
    Test_Check(prompt_strap("A", one, sizeof one) == MOTECH_ERR_INVALID && one[0] == '\0', "but not a letter");
    Test_Check(prompt_strap(NULL, line, sizeof line) == MOTECH_ERR_INVALID &&
                   prompt_strap("A", NULL, sizeof line) == MOTECH_ERR_INVALID &&
                   prompt_strap("A", line, 0) == MOTECH_ERR_INVALID,
               "a missing argument is refused");
}

int main(void)
{
    odd_render_rates();
    reversals_at_every_time();
    odd_window_sizes();
    broken_dimensions();
    audit_report_is_bounded();
    audit_refuses_broken_numbers();

    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the test engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK, "the input plugin registers");
    confirm_lines_fit_or_empty();
    pad_lines_fit();
    strap_takes_odd_words();
    IN_Shutdown();
    InTest_Destroy();
    (void)puts("mwui and prompt edges passed");
    return 0;
}
