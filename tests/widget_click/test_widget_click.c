/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every menu widget shares one pointer grammar. Every screen the game routes in code/game/src/MENU/ROUTER/ROUTER.c is opened
 * through the real registry (UI_ScreensRegisterAll and UI_ScreenOpen) and its tree is solved by the real layout. Each focusable
 * row of each screen then takes the pointer of its kind: hover focuses it, a click on a button activates it, a press or drag
 * on a slider track sets its level, a press on the left arrow of a choice or tab turns it by minus one and one on its right
 * arrow by one, a press between them turns it by one or accepts one that picks, the wheel turns it, a secondary press on it
 * turns it by minus one, does nothing on its right arrow and goes back from anywhere else. Every event serial is consumed once.
 *
 * A window is a size of the test matrix, either with the target's own aspect or with bars around the picture. The tree is
 * solved for the theme's design size whatever the window, and the window only maps the pointer into it, so rows and windows
 * are not multiplied together. Every row is clicked in one size, both with and without bars, and the sizes take turns. The
 * first row of each pointer kind and the back click of the first screen are swept in every window.
 * No expected value is a table:each row's rectangle comes from UI_SceneRows, the slider track from UI_SceneTrack
 * and the picture's place from motech_viewport_fit, and each answer is checked against what the click was aimed at. Only
 * G_MenuAction and the open and close notices are faked, so the click is proved up to the seam of the game. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "../../code/sys/sys_cvars.h"
#include "../../code/sys/sys_engine.h"
#include "../../code/sys/sys_public.h"
#include "../../code/ui/mwui_theme.h"
#include "../../code/ui/screens/pause_ids.h"
#include "../../code/ui/screens/results_screens.h"
#include "../../code/ui/screens/select_state.h"
#include "../../code/ui/screens/trials_screens.h"
#include "../fake_trials.h"
#include "../../code/ui/ui_screen.h"
#include "motech/engine.h"
#include "motech/pointer.h"
#include "motech/viewport.h"
#include "test_check.h"
#include "test_text.h"
#include "test_matrix.h"
#include "input/in_players.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/player_select.h"

/* The owners ROUTER.c routes, in its order. */
static const int k_owners[] = {
    0,  2,  3,  9,  24, 33,                                      /* title */
    1,  14, 23, 25, 31, 32,                                      /* pause */
    20001, 20002, 20005, 20028, 20032, 20033, 20046,             /* options */
    5,  20003, 20013, 20022, 20023, 20024,                       /* players */
    7,  8,                                                       /* select */
    20, 21, 20018,                                               /* match */
    26,                                                          /* who plays */
    10, 15, 20020, 20021,                                        /* trials */
    17, 18,                                                      /* results */
    19,                                                          /* player select */
};
/* The pages that carry no button of their own: the intro and legal pages and the press any button page. */
static const int k_press_pages[] = {0, 2, 24};

static int g_calls, g_owner, g_kind, g_id, g_delta;
static uint64_t g_serial;

/**
 * Records the action the registry routes to the game.
 * @param owner the screen owner
 * @param action the solved action
 * @return MOTECH_OK
 */
int G_MenuAction(int owner, const MwuiAction *action)
{
    ++g_calls;
    g_owner = owner;
    g_kind = (int)action->kind;
    g_id = action->id;
    g_delta = action->delta;
    return MOTECH_OK;
}

/**
 * Stands in for the finished match snapshot: one player of no team who came from a card.
 * @param view receives the snapshot
 */
void G_ResultsSnapshot(ResultsView *view)
{
    memset(view, 0, sizeof *view);
    view->seats = 1;
    view->goal = RESULTS_GOAL_DEATHMATCH;
    view->seat[0].portrait = RESULTS_PORTRAIT_FIRST;
    view->seat[0].team = RESULTS_TEAM_NONE;
    view->rows = 2;
    view->row[0] = RESULTS_ROW_CONTINUE;
    view->row[1] = RESULTS_ROW_QUIT;
    Test_Text(view->seat[0].name, sizeof view->seat[0].name, "PLAYER 1");
    Test_Text(view->level, sizeof view->level, "LEVEL");
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}

/** The mode page and the map page stand on Blood Lust and its arenas. */
int Setup_Prepare(void)
{
    MatchState *match = Match_StateGet();
    match->mode = (MatchMode){.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"};
    match->mode_count = 7;
    match->arenas = 36;
    return MOTECH_OK;
}

/** No level is loaded, so every arena has one name here. */
const char *G_MatchArenaName(int place)
{
    (void)place;
    return "ARENA";
}

/**
 * Stands in for the match setup: one player who chooses a character and then a loadout.
 * @param owner the screen owner
 * @param state receives the snapshot
 */
void G_SelectSnapshot(int owner, UI_SelectState *state)
{
    (void)owner;
    state->open[0] = true;
    state->seat[0] = (UI_SelectSeat){.seated = true, .choosing = true, .costumes = 1};
    state->loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true};
    for (int player = 0; player < UI_SELECT_PLAYERS; ++player)
        state->drives[player] = 0; /* any pad chooses for the one player */
}

/**
 * Stands in for the trial map with every trial open, since the headless run has no pack and no profile.
 * @param catalog receives the map
 * @return MOTECH_OK
 */
int G_TrialsCatalog(TrialsCatalog *catalog)
{
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i)
        catalog->stage[i] = TRIAL_STAGE_PENDING;
    catalog->focus = 0;
    catalog->fighters = 1;
    return MOTECH_OK;
}

/**
 * Stands in for the heading of the mission tree.
 * @return the heading
 */
const char *G_TrialsHeading(void)
{
    return "TRIAL OF";
}

/**
 * Stands in for what the room under the cursor plays.
 * @return the mode
 */
const char *G_TrialsMode(void)
{
    return "BLOODLUST";
}

/**
 * Stands in for the goal of the trial under the cursor.
 * @return the goal
 */
const char *G_TrialsGoal(void)
{
    return "ACQUIRE 5 FRAGS";
}

/**
 * Stands in for the name of the trial under the cursor.
 * @return the name
 */
const char *G_TrialsName(void)
{
    return "LEVEL";
}

/**
 * Ignores a screen opening.
 * @param owner the screen owner
 */
void G_MenuOpened(int owner)
{
    (void)owner;
}

/**
 * Ignores a screen closing.
 * @param owner the screen owner
 */
void G_MenuClosed(int owner)
{
    (void)owner;
}

/**
 * Checks a condition and names it only when it fails.
 * @param ok the condition
 * @param format the printf format of the description
 */
__attribute__((format(printf, 2, 3))) static void check(bool ok, const char *format, ...)
{
    if (ok)
        return;
    char what[160];
    va_list args;
    va_start(args, format);
    Test_TextList(what, sizeof what, format, args);
    va_end(args);
    Test_Check(false, what);
}

/**
 * Tells whether an owner is one of the pages clicked with the accept input.
 * @param owner the screen owner
 * @return nonzero for such a page
 */
static int is_press_page(int owner)
{
    for (size_t i = 0; i < sizeof k_press_pages / sizeof k_press_pages[0]; ++i)
        if (k_press_pages[i] == owner)
            return 1;
    return 0;
}

/**
 * Finds the layer an open screen sits on.
 * @param owner the screen owner
 * @return the layer, or -1
 */
static int layer_of(int owner)
{
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer)
        if (UI_ScreenTop(layer) == owner)
            return layer;
    return -1;
}

/** The window and where the picture sits in it. */
typedef struct Window {
    float w, h;
    MoTechViewportRect fit;
    bool bars;
} Window;

/**
 * Builds a window of a matrix size. The fit variant keeps the width of the size and takes the target's own aspect, so no bar
 * lies around the picture. The bars variant keeps the size and, for a size whose aspect is the target's already, widens the
 * window so a bar stands at each side.
 * @param size the matrix size
 * @param bars true for the variant with bars
 * @param window receives the window
 */
static void window_of(const TestMatrixSize *size, bool bars, Window *window)
{
    const float aspect = mwui_theme_shared()->design_w / mwui_theme_shared()->design_h;
    window->w = (float)size->width;
    window->h = bars ? (float)size->height : (float)size->width / aspect;
    if (bars && fabsf((window->w / window->h) / aspect - 1.0f) < 0.01f)
        window->w *= 1.3f;
    check(motech_viewport_fit(window->w, window->h, aspect, &window->fit) == MOTECH_OK, "the picture fits %ux%u", size->width,
          size->height);
    window->bars = window->fit.x >= 2.0f || window->fit.y >= 2.0f;
}

/**
 * Builds one pointer event aimed at a fraction of the picture.
 * @param window the window
 * @param kind the event kind
 * @param fx the fraction of the picture width
 * @param fy the fraction of the picture height
 * @param wheel the wheel notches of a wheel event
 * @return the event with the next serial
 */
static MoTechPointerEvent event_at(const Window *window, MoTechPointerEventKind kind, float fx, float fy, int wheel)
{
    const MoTechPointerEvent event = {.serial = ++g_serial,
                                      .kind = kind,
                                      .button = kind == MOTECH_POINTER_BACK ? MOTECH_POINTER_SECONDARY : MOTECH_POINTER_PRIMARY,
                                      .point = {window->fit.x + fx * window->fit.w, window->fit.y + fy * window->fit.h},
                                      .wheel = wheel};
    return event;
}

/**
 * Sends an event through the registry and the seam.
 * @param window the window
 * @param event the event
 * @return the status of UI_ScreenPointer
 */
static int to_game(const Window *window, const MoTechPointerEvent *event)
{
    g_calls = 0;
    return UI_ScreenPointer(event, window->w, window->h);
}

/**
 * Sends an event to the scene and reads the action it answers.
 * @param window the window
 * @param event the event
 * @param action receives the action
 * @return the status of UI_ScenePointer
 */
static int to_scene(const Window *window, const MoTechPointerEvent *event, MwuiAction *action)
{
    return UI_ScenePointer(event, window->w, window->h, action);
}

/**
 * Proves a button row takes hover, a press that does nothing yet, and a release that activates it once. A row that picks or
 * keeps leaves the focus alone under the pointer, and one that picks takes the focus with its first click. A wheel over it turns a
 * row that takes wheels and nothing else.
 * @param owner the screen owner
 * @param layer the layer of the screen
 * @param row the row
 * @param window the window
 * @param fx the click x as a fraction of the picture
 * @param fy the click y as a fraction of the picture
 */
static void check_button(int owner, int layer, const UI_SceneRow *row, const Window *window, float fx, float fy)
{
    MoTechPointerEvent e = event_at(window, MOTECH_POINTER_MOVE, fx, fy, 0);
    const int before = UI_SceneFocus(layer), hovered = row->press == MWUI_PRESS_FOCUSES ? row->id : before;
    check(to_game(window, &e) == MOTECH_OK && UI_SceneFocus(layer) == hovered, "hover over row %d of screen %d", row->id, owner);
    if (row->press == MWUI_PRESS_PICKS && before != row->id) {
        e = event_at(window, MOTECH_POINTER_PRESS, fx, fy, 0);
        (void)to_game(window, &e);
        e = event_at(window, MOTECH_POINTER_RELEASE, fx, fy, 0);
        check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_kind == (int)MWUI_ACT_FOCUS && g_id == row->id &&
                  UI_SceneFocus(layer) == row->id,
              "the first click picks row %d of screen %d", row->id, owner);
    }
    e = event_at(window, MOTECH_POINTER_PRESS, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && g_calls == 0, "a press on row %d of screen %d waits for the release", row->id, owner);
    e = event_at(window, MOTECH_POINTER_RELEASE, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_owner == owner && g_kind == (int)MWUI_ACT_ACTIVATE &&
              g_id == row->id,
          "a click on row %d of screen %d reaches the game", row->id, owner);
    const MoTechPointerEvent again = e;
    check(to_game(window, &again) == MOTECH_ERR_EXISTS && g_calls == 0, "serial %llu of row %d is consumed once",
          (unsigned long long)e.serial, row->id);
    e = event_at(window, MOTECH_POINTER_WHEEL, fx, fy, 1);
    if (row->wheels) {
        check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_kind == (int)MWUI_ACT_ADJUST && g_id == row->id && g_delta == 1,
              "a wheel over button row %d of screen %d turns it", row->id, owner);
    } else {
        check(to_game(window, &e) == MOTECH_OK && g_calls == 0, "a wheel over button row %d of screen %d turns nothing", row->id,
              owner);
    }
}

/**
 * Presses a choice or tab row at one place and proves which way it turns, and that the release does nothing.
 * @param owner the screen owner
 * @param layer the layer of the screen
 * @param row the row
 * @param window the window
 * @param fx the press x as a fraction of the picture
 * @param fy the press y as a fraction of the picture
 * @param delta minus one or one
 */
static void press_turns(int owner, int layer, const UI_SceneRow *row, const Window *window, float fx, float fy, int delta)
{
    MoTechPointerEvent e = event_at(window, MOTECH_POINTER_PRESS, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_owner == owner && g_kind == (int)MWUI_ACT_ADJUST &&
              g_id == row->id && g_delta == delta && UI_SceneFocus(layer) == row->id,
          "a press at %.4f of row %d of screen %d turns %d, got %d", (double)fx, row->id, owner, delta, g_delta);
    e = event_at(window, MOTECH_POINTER_RELEASE, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && g_calls == 0, "the release after a turn of row %d does nothing", row->id);
}

/** The arrows of a row a place across it can be on. EDGE is beside one, where the arrow and what stands next to it share the room. */
typedef enum Side { SIDE_BETWEEN, SIDE_BACK, SIDE_ON, SIDE_EDGE } Side;

/**
 * Tells which arrow of a row a place across it is on.
 * @param row the row
 * @param fx the place as a fraction of the picture
 * @return the side
 */
static Side side_of(const UI_SceneRow *row, float fx)
{
    static const float rounding = 1.0e-3f;
    const float edge = rounding + MWUI_POINTER_REACH / mwui_theme_shared()->design_w;
    const MwuiRect zones[2] = {row->back, row->on};
    for (int i = 0; i < 2; ++i) {
        const bool shown = zones[i].x1 > zones[i].x0;
        if (shown && fx > zones[i].x0 + rounding && fx < zones[i].x1 - rounding)
            return i == 0 ? SIDE_BACK : SIDE_ON;
        if (shown && fx >= zones[i].x0 - edge && fx <= zones[i].x1 + edge)
            return SIDE_EDGE;
    }
    return SIDE_BETWEEN;
}

/**
 * Presses an arrow of a row at three places and proves which way it turns.
 * @param owner the screen owner
 * @param layer the layer of the screen
 * @param row the row
 * @param window the window
 * @param zone the box of the arrow
 * @param delta minus one or one
 */
static void press_arrow(int owner, int layer, const UI_SceneRow *row, const Window *window, MwuiRect zone, int delta)
{
    if (!(zone.x1 > zone.x0))
        return;
    const float from = fmaxf(zone.x0, row->x0), to = fminf(zone.x1, row->x1);
    const float ay = 0.5f * (fmaxf(zone.y0, row->y0) + fminf(zone.y1, row->y1));
    static const float shares[] = {0.05f, 0.5f, 0.95f};
    for (size_t i = 0; i < sizeof shares / sizeof shares[0]; ++i)
        press_turns(owner, layer, row, window, from + shares[i] * (to - from), ay, delta);
}

/**
 * Presses a row that picks at one place between its arrows, which accepts it on its words and its graphic and turns it nowhere.
 * @param owner the screen owner
 * @param row the row
 * @param window the window
 * @param fx the press x as a fraction of the picture
 * @param fy the press y as a fraction of the picture
 * @return 1 when it accepted the row
 */
static int press_picks(int owner, const UI_SceneRow *row, const Window *window, float fx, float fy)
{
    MoTechPointerEvent e = event_at(window, MOTECH_POINTER_PRESS, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && (g_calls == 0 || (g_owner == owner && g_kind == (int)MWUI_ACT_ACTIVATE && g_id == row->id)),
          "a press at %.4f of row %d of screen %d accepts it or does nothing", (double)fx, row->id, owner);
    const int accepted = g_calls;
    e = event_at(window, MOTECH_POINTER_RELEASE, fx, fy, 0);
    check(to_game(window, &e) == MOTECH_OK && g_calls == 0, "the release after a press on row %d does nothing", row->id);
    return accepted;
}

/**
 * Proves a choice or tab row turns minus one on its left arrow and one on its right one, and between them one or not at all as it is
 * stepped through or picks. A secondary press turns it minus one, save on its right arrow, and a wheel by its sign.
 * @param owner the screen owner
 * @param layer the layer of the screen
 * @param row the row
 * @param window the window
 * @param fy the click y as a fraction of the picture
 */
static void check_turn(int owner, int layer, const UI_SceneRow *row, const Window *window, float fy)
{
    const float right = row->x0 + 0.75f * (row->x1 - row->x0);
    const bool arrow = row->back.x1 > row->back.x0;
    check(arrow || row->kind != MWUI_TABS, "tab row %d of screen %d has a left arrow", row->id, owner);
    check(row->on.x1 > row->on.x0 || row->kind != MWUI_TABS, "tab row %d of screen %d has a right arrow", row->id, owner);
    press_arrow(owner, layer, row, window, row->back, -1);
    press_arrow(owner, layer, row, window, row->on, 1);
    int accepted = 0;
    for (int i = 0; i < 10; ++i) {
        const float fx = row->x0 + ((float)i + 0.5f) * 0.1f * (row->x1 - row->x0);
        if (side_of(row, fx) != SIDE_BETWEEN)
            continue;
        if (row->picks)
            accepted += press_picks(owner, row, window, fx, fy);
        else
            press_turns(owner, layer, row, window, fx, fy, 1);
    }
    check(!row->picks || accepted > 0, "a press in the middle of row %d of screen %d accepts it", row->id, owner);
    MoTechPointerEvent e;
    for (int i = 0; i < 10; ++i) {
        const float fx = row->x0 + ((float)i + 0.5f) * 0.1f * (row->x1 - row->x0);
        const Side side = side_of(row, fx);
        if (side == SIDE_EDGE)
            continue;
        e = event_at(window, MOTECH_POINTER_BACK, fx, fy, 0);
        const int status = to_game(window, &e);
        if (side == SIDE_ON) {
            check(status == MOTECH_OK && g_calls == 0, "a secondary press on the right arrow of row %d of screen %d does nothing", row->id,
                  owner);
            continue;
        }
        check(status == MOTECH_OK && g_calls == 1 && g_owner == owner && g_kind == (int)MWUI_ACT_ADJUST && g_id == row->id && g_delta == -1,
              "a secondary press on row %d of screen %d turns it back", row->id, owner);
    }
    for (int wheel = -1; wheel <= 1; wheel += 2) {
        e = event_at(window, MOTECH_POINTER_WHEEL, right, fy, wheel);
        check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_kind == (int)MWUI_ACT_ADJUST && g_id == row->id &&
                  g_delta == wheel,
              "a wheel of %d turns row %d of screen %d", wheel, row->id, owner);
    }
}

/**
 * Proves a slider row sets its level from a press and a drag on its track, holds the level at the ends when the drag leaves
 * the picture, ends the drag at the release, and turns by the wheel.
 * @param owner the screen owner
 * @param row the row
 * @param window the window
 * @param fy the click y as a fraction of the picture
 */
static void check_slider(int owner, const UI_SceneRow *row, const Window *window, float fy)
{
    float t0, t1;
    check(UI_SceneTrack(row->id, &t0, &t1) && t1 > t0, "slider %d of screen %d has a track", row->id, owner);
    MwuiAction a;
    const float low = 0.25f, high = 0.75f;
    MoTechPointerEvent e = event_at(window, MOTECH_POINTER_PRESS, t0 + low * (t1 - t0), fy, 0);
    check(to_scene(window, &e, &a) == MOTECH_OK && a.kind == MWUI_ACT_LEVEL && a.id == row->id && fabsf(a.level - low) < 1.0e-3f,
          "a press at %.2f of slider %d of screen %d sets that level, got %.4f", low, row->id, owner, a.level);
    e = event_at(window, MOTECH_POINTER_MOVE, t0 + high * (t1 - t0), fy, 0);
    check(to_scene(window, &e, &a) == MOTECH_OK && a.kind == MWUI_ACT_LEVEL && a.id == row->id && fabsf(a.level - high) < 1.0e-3f,
          "a drag to %.2f of slider %d of screen %d sets that level, got %.4f", high, row->id, owner, a.level);
    const float out_x = window->fit.x + window->fit.w + 40.0f;
    e = (MoTechPointerEvent){.serial = ++g_serial, .kind = MOTECH_POINTER_MOVE, .point = {out_x, window->fit.y + fy * window->fit.h}};
    check(to_scene(window, &e, &a) == MOTECH_OK && a.kind == MWUI_ACT_LEVEL && a.level > 0.999f,
          "a drag out of the right of the picture holds slider %d of screen %d at its end, got %.4f", row->id, owner, a.level);
    e = event_at(window, MOTECH_POINTER_RELEASE, t0 + low * (t1 - t0), fy, 0);
    check(to_scene(window, &e, &a) == MOTECH_OK && a.kind != MWUI_ACT_LEVEL && a.kind != MWUI_ACT_ACTIVATE,
          "the release ends the level of slider %d of screen %d", row->id, owner);
    e = event_at(window, MOTECH_POINTER_MOVE, t0 + high * (t1 - t0), fy, 0);
    check(to_scene(window, &e, &a) == MOTECH_OK && a.kind != MWUI_ACT_LEVEL, "a move after the release sets no level of slider %d",
          row->id);
    for (int wheel = -1; wheel <= 1; wheel += 2) {
        e = event_at(window, MOTECH_POINTER_WHEEL, t0 + high * (t1 - t0), fy, wheel);
        check(to_game(window, &e) == MOTECH_OK && g_calls == 1 && g_kind == (int)MWUI_ACT_ADJUST && g_id == row->id &&
                  g_delta == wheel,
              "a wheel of %d turns slider %d of screen %d", wheel, row->id, owner);
    }
}

/** The pointer grammar a row follows. */
typedef enum Gesture { GESTURE_BUTTON, GESTURE_TURN, GESTURE_SLIDER, GESTURE_COUNT } Gesture;

/**
 * Tells which pointer grammar a row follows.
 * @param row the row
 * @return the grammar
 */
static Gesture gesture_of(const UI_SceneRow *row)
{
    if (row->kind == MWUI_SLIDER)
        return GESTURE_SLIDER;
    return row->kind == MWUI_CHOICE || row->kind == MWUI_TABS ? GESTURE_TURN : GESTURE_BUTTON;
}

/**
 * Proves one row takes the pointer of its kind.
 * @param owner the screen owner
 * @param layer the layer of the screen
 * @param row the row
 * @param window the window
 */
static void check_row(int owner, int layer, const UI_SceneRow *row, const Window *window)
{
    const float fx = (row->x0 + row->x1) * 0.5f, fy = (row->y0 + row->y1) * 0.5f;
    switch (gesture_of(row)) {
    case GESTURE_SLIDER:
        check_slider(owner, row, window, fy);
        break;
    case GESTURE_TURN:
        check_turn(owner, layer, row, window, fy);
        break;
    default:
        check_button(owner, layer, row, window, fx, fy);
        break;
    }
}

/**
 * Proves the back click, the replayed serial and the bars of an open screen. The bars hit nothing, save on the match start
 * notice, which a click anywhere continues.
 * @param owner the screen owner
 * @param window the window
 */
static void check_back(int owner, const Window *window)
{
    /* the corner of the picture, where no choice stands */
    MoTechPointerEvent back = event_at(window, MOTECH_POINTER_BACK, 0.002f, 0.002f, 0);
    check(to_game(window, &back) == MOTECH_OK && g_calls == 1 && g_owner == owner && g_kind == (int)MWUI_ACT_BACK,
          "a secondary press goes back from screen %d", owner);
    check(to_game(window, &back) == MOTECH_ERR_EXISTS && g_calls == 0, "the back serial of screen %d is consumed once", owner);
    if (window->bars) {
        const float bx = window->fit.x >= 2.0f ? window->fit.x * 0.5f : window->w * 0.5f;
        const float by = window->fit.y >= 2.0f ? window->fit.y * 0.5f : window->h * 0.5f;
        MoTechPointerEvent press = {.serial = ++g_serial, .kind = MOTECH_POINTER_PRESS, .point = {bx, by}};
        check(to_game(window, &press) == MOTECH_OK && g_calls == 0, "a press in the bars of screen %d hits nothing", owner);
        MoTechPointerEvent release = {.serial = ++g_serial, .kind = MOTECH_POINTER_RELEASE, .point = {bx, by}};
        const int continues = owner == PAUSE_SCREEN_START;
        check(to_game(window, &release) == MOTECH_OK && g_calls == continues, "a release in the bars of screen %d answers %d",
              owner, continues);
    }
}

/**
 * Proves that a row with no area, the press of a strap that is not drawn, answers the options input.
 * @param owner the screen owner
 * @param row the row
 */
static void check_press_alone(int owner, const UI_SceneRow *row)
{
    g_calls = g_kind = g_id = 0;
    check(UI_ScreenInput(MWUI_IN_OPTIONS, 0, 0.5f, 0.5f) == MOTECH_OK && g_calls == 1 && g_owner == owner && g_kind == (int)MWUI_ACT_ACTIVATE &&
              g_id == row->id,
          "the options input presses row %d of screen %d", row->id, owner);
}

/**
 * Proves that the pad of every seat has a page in hand as the first one does: it moves, turns, confirms and goes back, and the game gets
 * the same action. The pause pages and the front end are among them, so nobody has to find the first pad. Player Select has one player
 * here. With more of them each has a pad and a corner of its own.
 * @param owner the screen owner
 */
static void check_every_pad(int owner)
{
    static const MwuiInput inputs[] = {MWUI_IN_DOWN, MWUI_IN_UP, MWUI_IN_RIGHT, MWUI_IN_LEFT, MWUI_IN_ACCEPT, MWUI_IN_BACK};
    enum { INPUTS = sizeof inputs / sizeof inputs[0] };
    struct { int calls, kind, id, delta, focus; } first[INPUTS];
    Test_Check(PlayerSelect_Begin(1) == MOTECH_OK, "one player picks");
    for (int pad = 0; pad < IN_PLAYERS; ++pad) {
        check(UI_ScreenOpen(owner) == MOTECH_OK, "screen %d opens for pad %d", owner, pad + 1);
        for (int i = 0; i < INPUTS; ++i) {
            g_calls = g_kind = g_id = g_delta = 0;
            check(UI_ScreenInput(inputs[i], pad, 0.5f, 0.5f) == MOTECH_OK, "screen %d takes input %d of pad %d", owner, i, pad + 1);
            const int focus = UI_SceneFocus(layer_of(owner));
            if (pad == 0) {
                first[i].calls = g_calls, first[i].kind = g_kind, first[i].id = g_id, first[i].delta = g_delta, first[i].focus = focus;
                continue;
            }
            check(g_calls == first[i].calls && g_kind == first[i].kind && g_id == first[i].id && g_delta == first[i].delta &&
                      focus == first[i].focus,
                  "input %d of pad %d does on screen %d what the first pad does", i, pad + 1, owner);
        }
        check(first[INPUTS - 1].calls > 0, "back reaches the game on screen %d", owner);
        check(UI_ScreenClose(owner) == MOTECH_OK, "screen %d closes", owner);
        UI_ScreenReset();
    }
    Test_Check(PlayerSelect_Begin(4) == MOTECH_OK, "four players pick again");
}

/**
 * Clicks every screen.
 * @return 0 when every screen takes its click
 */
int main(void)
{
    const MoTechEngineConfig cfg = {.table = {(uint32_t)sizeof(MoTechEngineConfig),
                                              ((uint32_t)MOTECH_ABI_MAJOR << 16U) | (uint32_t)MOTECH_ABI_MINOR},
                                    .tick_rate = SYS_ENGINE_TICK_RATE,
                                    .fs = motech_fs_host()};
    MoTechEngine *engine = motech_engine_create(&cfg);
    Test_Check(engine != nullptr, "engine created");
    Sys_EngineBind(engine);
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "cvars registered");
    UI_ScreensRegisterAll();
    Test_Check(PlayerSelect_Begin(4) == MOTECH_OK, "four players pick");
    Window windows[TEST_MATRIX_SIZE_COUNT][2];
    for (size_t z = 0; z < TEST_MATRIX_SIZE_COUNT; ++z) {
        for (int bars = 0; bars < 2; ++bars)
            window_of(&test_matrix_sizes[z], bars != 0, &windows[z][bars]);
        check(windows[z][1].bars, "the bars window of %s has bars", test_matrix_sizes[z].label);
    }
    size_t turns[GESTURE_COUNT] = {0};
    long swept = 0;
    for (size_t s = 0; s < sizeof k_owners / sizeof k_owners[0]; ++s) {
        const int owner = k_owners[s];
        check(UI_ScreenOpen(owner) == MOTECH_OK, "screen %d is registered and opens", owner);
        const int layer = layer_of(owner);
        check(layer >= 0, "screen %d is the top of its layer", owner);
        UI_SceneRow rows[UI_SCENE_MAX_BOXES];
        const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
        if (is_press_page(owner)) {
            g_calls = 0;
            check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.5f, 0.5f) == MOTECH_OK, "screen %d takes the accept input", owner);
        } else {
            check(count > 0, "screen %d solves", owner);
            int focusable = 0;
            for (int i = 0; i < count; ++i)
                focusable += rows[i].focusable ? 1 : 0;
            check(focusable > 0, "screen %d has a row to click", owner);
        }
        for (int i = 0; i < count; ++i) {
            if (!rows[i].focusable)
                continue;
            if (!(rows[i].x1 > rows[i].x0)) {
                check_press_alone(owner, &rows[i]);
                ++swept;
                continue;
            }
            const Gesture gesture = gesture_of(&rows[i]);
            const size_t turn = turns[gesture]++;
            const size_t sizes = turn == 0 ? TEST_MATRIX_SIZE_COUNT : 1;
            for (size_t z = 0; z < sizes; ++z)
                for (int bars = 0; bars < 2; ++bars)
                    check_row(owner, layer, &rows[i], &windows[(turn + z) % TEST_MATRIX_SIZE_COUNT][bars]);
            ++swept;
        }
        const size_t back_sizes = s == 0 ? TEST_MATRIX_SIZE_COUNT : 1;
        for (size_t z = 0; z < back_sizes; ++z)
            for (int bars = 0; bars < 2; ++bars)
                check_back(owner, &windows[(s + z) % TEST_MATRIX_SIZE_COUNT][bars]);
        check(UI_ScreenClose(owner) == MOTECH_OK, "screen %d closes", owner);
        /* Settle layers between screens since this test never steps the transition ticker. */
        UI_ScreenReset();
        check_every_pad(owner);
    }
    for (int gesture = 0; gesture < GESTURE_COUNT; ++gesture)
        check(turns[gesture] > 0, "a row of pointer kind %d was swept", gesture);
    (void)printf("widget_click: %zu screens, %zu sizes, %ld rows swept (%zu button, %zu turn, %zu slider)\n",
                 sizeof k_owners / sizeof k_owners[0], (size_t)TEST_MATRIX_SIZE_COUNT, swept, turns[GESTURE_BUTTON],
                 turns[GESTURE_TURN], turns[GESTURE_SLIDER]);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
