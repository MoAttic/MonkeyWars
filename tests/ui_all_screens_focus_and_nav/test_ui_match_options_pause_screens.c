/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match, options, pause and players screens, opened through the real registry. Every pad input
 * rebuilds the page as the game does after an action, rows that vanish leave the cursor on a row
 * that exists, the pointer hits and misses at odd window sizes, and a game state out of range is
 * refused. Only the game side of the seam is faked. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "../fake_trials.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "motech/pointer.h"
#include "motech/viewport.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/mwui_theme.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/headcount.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "input/in_script.h"
#include "ui/screens/players_state.h"
#include "ui/screens/steel_square.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/* The pause, match and count screens choose their own row on every build. */
static const int k_picking[] = {
    PAUSE_SCREEN_ROOT,        PAUSE_SCREEN_MATCH, PAUSE_SCREEN_RULES,
    PAUSE_SCREEN_START,       PAUSE_SCREEN_QUIT,      PAUSE_SCREEN_SKIP,
    MATCH_SCREEN_MULTIPLAYER, HEADCOUNT_SCREEN};
/* The screens that build from the row the cursor is on, besides the options pages. */
static const int k_keeping[] = {
    MATCH_SCREEN_MODE,     MATCH_SCREEN_MAPS,     MATCH_SCREEN_OPTIONS,   PLAYERS_SCREEN_HUB,     PLAYERS_SCREEN_BINDINGS,
    PLAYERS_SCREEN_RESET,  PLAYERS_SCREEN_SELECT, PLAYERS_SCREEN_KEYBOARD, PLAYERS_SCREEN_GAMEPAD};

static PauseView g_pause;
static int g_calls;
static uint64_t g_serial;

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    ++g_calls;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

void G_PauseSnapshot(PauseView *view) {
    *view = g_pause;
    Test_Text(view->place, sizeof view->place, "PROVING GROUNDS");
}

/** No level is loaded, so every arena has one name here. */
const char *G_MatchArenaName(int place) {
    (void)place;
    return "PROVING GROUNDS";
}

/** The page has the arenas of the cartridge. */
int Setup_Prepare(void) {
    MatchState *match = Match_StateGet();
    if (match->mode_count == 0) {
        match->mode = (MatchMode){.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"};
        match->mode_count = 7;
        match->arenas = 36;
    }
    return MOTECH_OK;
}

static int layer_of(int owner) {
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer)
        if (UI_ScreenTop(layer) == owner)
            return layer;
    return -1;
}

static int open_alone(int owner) {
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the screen opens");
    const int layer = layer_of(owner);
    Test_Check(layer >= 0, "the screen tops its layer");
    return layer;
}

static int focusable_rows(int layer, UI_SceneRow out[UI_SCENE_MAX_BOXES]) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    Test_Check(count >= 0, "the tree solves");
    int kept = 0;
    for (int i = 0; i < count; ++i)
        if (rows[i].focusable)
            out[kept++] = rows[i];
    return kept;
}

static bool on_a_row(int layer) {
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = focusable_rows(layer, rows);
    for (int i = 0; i < count; ++i)
        if (rows[i].id == UI_SceneFocus(layer))
            return true;
    return count == 0;
}

/* Every input of the pad, several times over, with the rebuild the game asks for after each one. */
static void walk(int owner, bool keeps) {
    static const MwuiInput inputs[] = {MWUI_IN_DOWN,   MWUI_IN_DOWN, MWUI_IN_RIGHT,  MWUI_IN_LEFT,
                                       MWUI_IN_ACCEPT, MWUI_IN_DOWN, MWUI_IN_UP,     MWUI_IN_BACK,
                                       MWUI_IN_RIGHT,  MWUI_IN_UP,   MWUI_IN_ACCEPT, MWUI_IN_LEFT};
    const int layer = open_alone(owner);
    Test_Check(on_a_row(layer), "an opened screen starts on a row");
    for (size_t i = 0; i < 2 * sizeof inputs / sizeof inputs[0]; ++i) {
        Test_Check(UI_ScreenInput(inputs[i % (sizeof inputs / sizeof inputs[0])], 0, 0.5f, 0.5f) ==
                       MOTECH_OK,
                   "the screen takes the input");
        const int before = UI_SceneFocus(layer);
        Test_Check(UI_ScreenRefresh(owner) == MOTECH_OK, "the screen rebuilds");
        Test_Check(!keeps || UI_SceneFocus(layer) == before,
                   "a rebuild keeps the cursor on its row");
        Test_Check(on_a_row(layer), "a rebuild leaves the cursor on a row");
    }
}

static int send(MoTechPointerEventKind kind, float x, float y, float w, float h) {
    const MoTechPointerEvent event = {
        .serial = ++g_serial, .kind = kind, .button = MOTECH_POINTER_PRIMARY, .point = {x, y}};
    g_calls = 0;
    return UI_ScreenPointer(&event, w, h);
}

static void pointer(int owner) {
    static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    const float aspect = mwui_theme_shared()->design_w / mwui_theme_shared()->design_h;
    const int layer = open_alone(owner);
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = focusable_rows(layer, rows);
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        MoTechViewportRect fit;
        Test_Check(motech_viewport_fit(w, h, aspect, &fit) == MOTECH_OK,
                   "the picture fits the window");
        for (int i = 0; i < count; ++i) {
            if (!(rows[i].x1 > rows[i].x0))
                continue; /* scrolled off its pane, where nobody points */
            const float x = fit.x + 0.5f * (rows[i].x0 + rows[i].x1) * fit.w;
            const float y = fit.y + 0.5f * (rows[i].y0 + rows[i].y1) * fit.h;
            const bool picks = rows[i].press == MWUI_PRESS_PICKS; /* a map keeps its cursor until the click */
            Test_Check(send(MOTECH_POINTER_MOVE, x, y, w, h) == MOTECH_OK &&
                           (!picks || (send(MOTECH_POINTER_PRESS, x, y, w, h) == MOTECH_OK && send(MOTECH_POINTER_RELEASE, x, y, w, h) == MOTECH_OK)) &&
                           UI_SceneFocus(layer) == rows[i].id,
                       "a pointer on a row takes the cursor there");
        }
        const int before = UI_SceneFocus(layer);
        const MoTechPointerEventKind kinds[] = {MOTECH_POINTER_MOVE, MOTECH_POINTER_PRESS,
                                                MOTECH_POINTER_RELEASE};
        for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
            /* A click anywhere continues the match start notice. */
            const int calls = owner == PAUSE_SCREEN_START && kinds[k] == MOTECH_POINTER_RELEASE;
            Test_Check(send(kinds[k], -3.0f * w, -3.0f * h, w, h) == MOTECH_OK && g_calls == calls,
                       "a pointer outside the window reaches only the notice");
        }
        Test_Check(UI_SceneFocus(layer) == before, "a miss leaves the cursor");
    }
    static const float bad[][2] = {{0, 0}, {-1, 480}, {NAN, 480}, {640, INFINITY}};
    for (size_t s = 0; s < sizeof bad / sizeof bad[0]; ++s)
        Test_Check(send(MOTECH_POINTER_MOVE, 1, 1, bad[s][0], bad[s][1]) != MOTECH_OK &&
                       g_calls == 0,
                   "a window of no size is refused");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0.5f, 0.5f) == MOTECH_ERR_INVALID &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0, NAN, 0.5f) == MOTECH_ERR_INVALID &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.5f, INFINITY) == MOTECH_ERR_INVALID &&
                   g_calls == 0,
               "a bad seat or point is refused");
}

/* Each tab of an options page drops the rows of the others, so the cursor has to move off a row
 * that left. */
static void options_tabs(const OptPage *page) {
    const int layer = open_alone(page->owner);
    for (int tab = 0; tab < page->tab_count; ++tab) {
        for (int step = 0; step < 3; ++step)
            Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.5f, 0.5f) == MOTECH_OK, "down is taken");
        Test_Check(Options_TabSet(page, tab) == MOTECH_OK &&
                       UI_ScreenRefresh(page->owner) == MOTECH_OK,
                   "the tab turns");
        Test_Check(on_a_row(layer), "a tab change leaves the cursor on a row");
    }
    Test_Check(Options_TabSet(page, -1) == MOTECH_ERR_INVALID &&
                   Options_TabSet(page, page->tab_count) == MOTECH_ERR_INVALID &&
                   Options_TabAdjust(page, 0) == MOTECH_ERR_INVALID &&
                   Options_TabAdjust(page, INT_MIN) == MOTECH_ERR_INVALID,
               "a tab out of range is refused");
    Options_TabReset(page);
}

static void options_edges(void) {
    Test_Check(!Options_PageAt(-1) && !Options_PageAt(Options_PageCount()) &&
                   !Options_PageAt(INT_MAX) && !Options_PageFind(-1) &&
                   !Options_PageBuild(nullptr, nullptr),
               "no page stands outside the table");
    for (int i = 0; i < Options_PageCount(); ++i) {
        const OptPage *page = Options_PageAt(i);
        walk(page->owner, true);
        pointer(page->owner);
        if (page->tab_count > 0)
            options_tabs(page);
        static const int stale[] = {0, -1, OPT_MAX_ROWS + 1, 9999, INT_MAX};
        for (size_t k = 0; k < sizeof stale / sizeof stale[0]; ++k) {
            int focus = stale[k];
            Test_Check(Options_PageBuild(page, &focus) && (stale[k] == 0 || focus != stale[k]),
                       "a row that is not on the page is not kept");
        }
    }
}

/* Rows that vanish or lock while the cursor is on them. */
static void vanishing_rows(void) {
    g_pause.skip_row = PAUSE_SKIP_MAP;
    int layer = open_alone(PAUSE_SCREEN_ROOT);
    for (int i = 0; i < 2; ++i)
        Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.5f, 0.5f) == MOTECH_OK, "down is taken");
    Test_Check(UI_SceneFocus(layer) == PAUSE_ROW_SKIP, "the cursor reaches the skip row");
    g_pause.skip_row = PAUSE_SKIP_HIDDEN;
    Test_Check(UI_ScreenRefresh(PAUSE_SCREEN_ROOT) == MOTECH_OK && on_a_row(layer),
               "the skip row leaves");

    for (unsigned locked = 0; locked < 1U << (unsigned)PAUSE_CHEAT_COUNT; ++locked) {
        for (unsigned i = 0; i < PAUSE_CHEAT_COUNT; ++i)
            g_pause.cheat_locked[i] = (locked >> i) & 1U ? 1 : 0;
        layer = open_alone(PAUSE_SCREEN_RULES);
        Test_Check(on_a_row(layer), "locked cheats are never under the cursor");
    }
    g_pause = (PauseView){0};

    layer = open_alone(PLAYERS_SCREEN_BINDINGS);
    for (int turn = 0; turn < 8; ++turn) {
        for (int i = 0; i <= turn; ++i)
            Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.5f, 0.5f) == MOTECH_OK, "down is taken");
        Players_CategoryTurn(turn < 4 ? 1 : -1);
        Test_Check(UI_ScreenRefresh(PLAYERS_SCREEN_BINDINGS) == MOTECH_OK,
                   "the bindings tab turns");
        Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.5f, 0.5f) == MOTECH_OK && on_a_row(layer),
                   "the cursor finds a row of the new tab");
    }
    layer = open_alone(PLAYERS_SCREEN_GAMEPAD);
    Players_PadTurn(INT_MIN);
    Test_Check(UI_ScreenRefresh(PLAYERS_SCREEN_GAMEPAD) == MOTECH_OK && on_a_row(layer) && Players_DeviceSeat() == 0,
               "with no controller nothing turns");
    static const int rows[] = {-1, 64, INT_MIN, INT_MAX};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i)
        Test_Check(Players_DeviceTune(rows[i]) == -1 && !Players_DeviceAdjust(rows[i], 1) &&
                       !Players_CellKey(rows[i], 0) && !Players_CellKey(0, rows[i]) &&
                       !Players_CaptureCell(rows[i], 0),
                   "a players row out of range does nothing");
}

static void refused_state(void) {
    static const PauseView bad[] = {{.skip_row = -1},
                                    {.skip_row = PAUSE_SKIP_MAP + 1},
                                    {.notice = PAUSE_NOTICE_ARENA - 1},
                                    {.notice = PAUSE_NOTICE_TRIAL + 1},
                                    {.notice = PAUSE_NOTICE_TRIAL},
                                    {.notice = PAUSE_NOTICE_TRIAL, .fighters = CONSOLE_FRAME_FIGHTERS + 1}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        UI_ScreenReset();
        g_pause = bad[i];
        Test_Check(UI_ScreenOpen(PAUSE_SCREEN_MATCH) == MOTECH_ERR_CONTRACT &&
                       layer_of(PAUSE_SCREEN_MATCH) < 0,
                   "a pause state out of range is refused");
    }
    g_pause = (PauseView){
        .laps = INT_MAX, .players = INT_MIN, .count = INT_MAX};
    (void)open_alone(PAUSE_SCREEN_MATCH);
    for (int notice = PAUSE_NOTICE_ARENA; notice <= PAUSE_NOTICE_TRIAL; ++notice) {
        g_pause = (PauseView){.notice = notice, .fighters = 1};
        Test_Check(on_a_row(open_alone(PAUSE_SCREEN_START)), "each notice has its prompt row");
    }
    g_pause = (PauseView){0};

    MatchState *match = Match_StateGet();
    static const int strangers[] = {-1, MATCH_ENTRY_ARENA + 36, INT_MIN, INT_MAX};
    (void)Setup_Prepare();
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; ++i) {
        UI_ScreenReset();
        match->entry = strangers[i];
        Test_Check(UI_ScreenOpen(MATCH_SCREEN_MODE) == MOTECH_ERR_CONTRACT && UI_ScreenOpen(MATCH_SCREEN_MAPS) == MOTECH_ERR_CONTRACT,
                   "an arena out of range is refused");
    }
    for (match->entry = 0; match->entry < MATCH_ENTRY_ARENA + match->arenas; ++match->entry) {
        const int layer = open_alone(MATCH_SCREEN_MAPS);
        Test_Check(UI_SceneFocus(layer) == MATCH_ROW_ENTRY + match->entry, "the chosen entry is under the cursor");
    }
    match->entry = MATCH_ENTRY_ARENA;
    for (int i = 0; i < MATCH_LIMIT_COUNT; ++i)
        match->options.limit_off[i] = 1;
    Test_Check(on_a_row(open_alone(MATCH_SCREEN_OPTIONS)), "every limit off leaves the other rows");
    match->options = (MatchOptions){0};
}

/* How the actions at the foot of a page are placed: under the last row, under the longest tab, or at a height of the menu grid. */
typedef enum FootKind { FOOT_ROWS = 0, FOOT_TABS, FOOT_GRID } FootKind;

/* The lowest edge and middle of the rows over a height, as shares of the picture. */
typedef struct Above {
    float edge, middle;
} Above;

static Above above_of(const UI_SceneRow *rows, int count, float y) {
    Above above = {0};
    for (int i = 0; i < count; ++i) {
        const float middle = 0.5f * (rows[i].y0 + rows[i].y1);
        if (middle < y && rows[i].kind != MWUI_VIEWPORT) { /* a window of the console stands beside them */
            above.edge = fmaxf(above.edge, rows[i].y1);
            above.middle = fmaxf(above.middle, middle);
        }
    }
    return above;
}

/* The action that leads on, or the reset of a page, stands right over GO BACK, and the same clear space parts the two from what
 * stands above. A menu with neither keeps that space over GO BACK alone. */
static void check_foot(int owner, int on, int back, FootKind kind) {
    const float unit = 1.0f / mwui_theme_shared()->design_h, near = 0.02f * unit, gap = mwui_theme_shared()->spacing.gap * unit;
    const float whole = 0.51f * unit; /* a page of the menu grid rounds its edges, here to units of the design */
    const int layer = open_alone(owner);
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    const UI_SceneRow *first = nullptr, *last = nullptr;
    for (int i = 0; i < count; ++i) {
        first = rows[i].focusable && rows[i].id == (on ? on : back) ? &rows[i] : first;
        last = rows[i].focusable && rows[i].id == back ? &rows[i] : last;
    }
    Test_Check(first && last, "the menu has its actions");
    const float first_middle = 0.5f * (first->y0 + first->y1), last_middle = 0.5f * (last->y0 + last->y1);
    for (int i = 0; i < count; ++i)
        Test_Check(0.5f * (rows[i].y0 + rows[i].y1) <= last_middle + unit, "nothing stands under GO BACK");
    const Above above = above_of(rows, count, first_middle - unit); /* past the words of the action itself */
    const float room = first->y0 - above.edge, clear = MWUI_ACTIONS_GAP * unit + 2.0f * gap;
    bool right = kind == FOOT_ROWS ? fabsf(room - clear) <= near : room >= clear - near;
    if (kind == FOOT_GRID)
        right = fabsf(last_middle - STEEL_GO_BACK / 1080.0f) <= whole && first_middle - above.middle >= STEEL_ACTIONS_CLEAR / 1080.0f - whole;
    if (!right)
        (void)fprintf(stderr, "screen %d: %.2f units over the actions\n", owner, (double)(room / unit));
    Test_Check(right, "the clear space of every menu stands over its actions");
    if (on && kind == FOOT_GRID)
        Test_Check(fabsf(first_middle - STEEL_CONTINUE / 1080.0f) <= whole, "the action that leads on has one height");
    else if (on)
        Test_Check(fabsf(last->y0 - first->y1 - gap) <= near, "GO BACK stands right under the action that leads on");
}

static void feet(void) {
    static const struct {
        int owner, on, back;
        FootKind kind;
    } menus[] = {
        {HEADCOUNT_SCREEN, HEADCOUNT_ID_CONTINUE, HEADCOUNT_ID_BACK, FOOT_GRID},
        {MATCH_SCREEN_OPTIONS, MATCH_ROW_START, MATCH_ROW_BACK, FOOT_GRID},
        {TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_CONTINUE, TITLE_ID_NEW_BACK, FOOT_ROWS},
        {PAUSE_SCREEN_MATCH, PAUSE_ROW_MATCH_START, PAUSE_ROW_MATCH_BACK, FOOT_ROWS},
        {PAUSE_SCREEN_RULES, 0, PAUSE_ROW_RULES_BACK, FOOT_ROWS},
        {MATCH_SCREEN_MULTIPLAYER, 0, MATCH_ROW_BACK, FOOT_ROWS},
        {TRIALS_OWNER_SUBMENU, 0, TRIALS_ID_BACK, FOOT_ROWS},
        {PLAYERS_SCREEN_HUB, 0, PLAYERS_ID_BACK, FOOT_ROWS},
        {PLAYERS_SCREEN_SELECT, 0, PLAYERS_ID_BACK, FOOT_ROWS},
        {PLAYERS_SCREEN_KEYBOARD, 0, PLAYERS_ID_BACK, FOOT_ROWS},
        {PLAYERS_SCREEN_GAMEPAD, PLAYERS_ID_APPLY, PLAYERS_ID_BACK, FOOT_TABS},
        {PLAYERS_SCREEN_BINDINGS, PLAYERS_ID_RESET, PLAYERS_ID_BACK, FOOT_TABS},
        {CONTENT_SCREEN_OWNER, 0, CONTENT_ROW_BACK, FOOT_TABS}};
    /* A second controller lights the copy of the settings on the Gamepad page. */
    Test_Check(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK && IN_ScriptPad(2, 0, 0, 0) == MOTECH_OK, "two players have a pad");
    for (size_t i = 0; i < sizeof menus / sizeof menus[0]; ++i)
        check_foot(menus[i].owner, menus[i].on, menus[i].back, menus[i].kind);
    for (int i = 0; i < Options_PageCount(); ++i) {
        const OptPage *page = Options_PageAt(i);
        /* The reset is a question, and the lines of the credits are no rows. */
        if (page->owner != OPT_PAGE_N64_RESET && page->owner != OPT_PAGE_CREDITS)
            check_foot(page->owner, 0, page->count, Options_TabCount(page) > 0 ? FOOT_TABS : FOOT_ROWS);
    }
}

int main(void) {
    UI_ScreensRegisterAll();

    g_pause = (PauseView){.skip_row = PAUSE_SKIP_MAP, .count = 2, .count_cap = 4};
    for (size_t i = 0; i < sizeof k_keeping / sizeof k_keeping[0]; ++i) {
        walk(k_keeping[i], true);
        pointer(k_keeping[i]);
    }
    for (size_t i = 0; i < sizeof k_picking / sizeof k_picking[0]; ++i) {
        walk(k_picking[i], false);
        pointer(k_picking[i]);
    }
    options_edges();
    vanishing_rows();
    refused_state();
    feet();

    UI_ScreenReset();
    return 0;
}
