/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Walks the focus graph of every screen the registry holds. Each tree is built for one to four
 * players, solved by the real layout in ordinary, odd and degenerate windows, and every input is
 * applied from every focusable row. From the first row every row must be reachable and lead back,
 * every answer must name a row of the tree, and the same input must give the same answer. The same
 * screens then take a long input sequence through the real router, and open and close at several
 * frame rates. Only the game side of the menu seam is faked. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "../../code/ui/screens/player_select.h"
#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "../../code/sys/sys_cvars.h"
#include "../../code/sys/sys_engine.h"
#include "../../code/sys/sys_public.h"
#include "../../code/ui/mwui_theme.h"
#include "../../code/ui/screens/match_ids.h"
#include "../../code/ui/screens/results_screens.h"
#include "../../code/ui/screens/select_state.h"
#include "../../code/ui/screens/trials_screens.h"
#include "../fake_trials.h"
#include "../../code/ui/ui_screen.h"
#include "in_test_support.h"
#include "motech/engine.h"
#include "test_check.h"
#include "test_matrix.h"
#include "../test_text.h"

enum {
    MAX_SCREENS = 96,
    MAX_PLAYERS = 4,
    WALK_INPUTS = 40,
    TICK_LIMIT = 400,
    TICKS_PER_SECOND = 60
};
/* Fewest screens the game registers: the ones its menu router names. */
enum { SCREENS_AT_LEAST = 47 };
/* A window smaller than this folds rows onto each other, so only the validity of the answers is
 * held there. */
static const float k_walkable_w = 320.0f, k_walkable_h = 240.0f;

static UI_ScreenDef g_screens[MAX_SCREENS];
static int g_screen_count;
static int g_players = 1;
static MwuiAction g_action;
static int g_actions;

int real_register(const UI_ScreenDef *def) __asm__("__real_UI_ScreenRegister");
int wrap_register(const UI_ScreenDef *def) __asm__("__wrap_UI_ScreenRegister");

/**
 * Keeps each definition the registry accepts, so the test can build its tree.
 * @param def the definition
 * @return the status of the registry
 */
int wrap_register(const UI_ScreenDef *def) {
    const int status = real_register(def);
    if (status == MOTECH_OK && g_screen_count < MAX_SCREENS)
        g_screens[g_screen_count++] = *def;
    return status;
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    g_action = *action;
    ++g_actions;
    return MOTECH_OK;
}

void G_ResultsSnapshot(ResultsView *view) {
    memset(view, 0, sizeof *view);
    view->seats = g_players;
    view->goal = RESULTS_GOAL_DEATHMATCH;
    view->rows = 2;
    view->row[0] = RESULTS_ROW_CONTINUE;
    view->row[1] = RESULTS_ROW_QUIT;
    for (int i = 0; i < g_players; ++i) {
        view->seat[i].portrait = RESULTS_PORTRAIT_FIRST;
        view->seat[i].team = RESULTS_TEAM_NONE;
        Test_Text(view->seat[i].name, sizeof view->seat[i].name, "PLAYER %d", i + 1);
    }
    Test_Text(view->level, sizeof view->level, "LEVEL");
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    for (int i = 0; i < g_players; ++i) {
        state->open[i] = true;
        state->seat[i] = (UI_SelectSeat){.seated = true, .choosing = true, .costumes = 1};
        state->loadout[i] = (UI_SelectLoadout){.seated = true, .choosing = true};
    }
    for (int i = 0; i < UI_SELECT_PLAYERS; ++i)
        state->drives[i] = i;
}

int G_TrialsCatalog(TrialsCatalog *catalog) {
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i)
        catalog->stage[i] = TRIAL_STAGE_PENDING;
    /* The game names the neighbours of each stage. Here they form one chain through every stage. */
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        const int next = i + 1 < TRIALS_LEVEL_COUNT ? i + 1 : -1;
        catalog->next[i] =
            (TrialNeighbours){.right = next, .left = i - 1, .up = next, .down = i - 1};
    }
    catalog->focus = 0;
    catalog->fighters = g_players;
    return MOTECH_OK;
}

const char *G_TrialsGoal(void) {
    return "ACQUIRE 5 FRAGS";
}

const char *G_TrialsMode(void) {
    return "BLOODLUST";
}

const char *G_TrialsHeading(void) {
    return "TRIAL OF";
}

const char *G_TrialsName(void) {
    return "LEVEL";
}

/** No level is loaded, so every arena has one name here. */
const char *G_MatchArenaName(int place) {
    (void)place;
    return "PROVING GROUNDS";
}

/** The mode and its arenas are those of set_arena. */
int Setup_Prepare(void) {
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

/**
 * Checks a condition and names it only when it fails.
 * @param ok the condition
 * @param format the printf format of the description
 */
__attribute__((format(printf, 2, 3))) static void check(bool ok, const char *format, ...) {
    if (ok)
        return;
    char what[200];
    va_list args;
    va_start(args, format);
    Test_TextList(what, sizeof what, format, args);
    va_end(args);
    Test_Check(false, what);
}

/**
 * Solves a tree in a window the way the scene does.
 * @param root the tree
 * @param w the window width
 * @param h the window height
 * @param boxes receives the boxes, MWUI_HIT_MAX_BOXES of room
 * @return the box count
 */
static int solve(const MwuiNode *root, float w, float h, MwuiBox *boxes) {
    const MwuiTheme *theme = mwui_theme_shared();
    const float scale = root->kind == MWUI_PAGE ? 3.0f * fminf(w / 4.0f, h / 3.0f) / theme->design_h
                                                : fminf(w / theme->design_w, h / theme->design_h);
    float bw, bh;
    check(mwui_measure(root, theme, scale, &bw, &bh), "a tree measures at %g by %g", (double)w,
          (double)h);
    if (root->kind == MWUI_PANEL) {
        bw = mwui_panel_cross(root, theme, scale, bw, w);
        bh = fminf(bh, h);
    } else {
        bw = w;
        bh = h;
    }
    const float x = (w - bw) * 0.5f, y = (h - bh) * 0.5f;
    return mwui_layout(root, theme, (MwuiRect){x, y, x + bw, y + bh}, scale, boxes,
                       MWUI_HIT_MAX_BOXES);
}

/** The focusable rows of one cursor, as indices into the boxes. */
typedef struct Rows {
    int box[MWUI_HIT_MAX_BOXES];
    int count;
} Rows;

/**
 * Finds a row by id.
 * @param rows the rows
 * @param boxes the boxes
 * @param id the id
 * @return the index into rows, or -1
 */
static int row_of(const Rows *rows, const MwuiBox *boxes, int id) {
    for (int i = 0; i < rows->count; ++i)
        if (boxes[rows->box[i]].node->id == id)
            return i;
    return -1;
}

/**
 * Tells whether no direction takes a row. The turning item of equipment select turns as its slot does, and the directions
 * turn it on that slot. The DEFAULT buttons are on the straps, which the options input and the pointer press.
 * @param owner the screen
 * @param id the row
 * @return true for a row no direction leads to
 */
static bool pointer_alone(int owner, int id) {
    const bool item = id >= UI_SELECT_ID_EQUIP_ITEM_TURN && id < UI_SELECT_ID_EQUIP_ITEM_TURN + SELECT_CORNERS;
    const bool strap = id == UI_SELECT_ID_EQUIP_DEFAULT || id == UI_SELECT_ID_EQUIP_DEFAULT + 1;
    return owner == UI_SELECT_OWNER_EQUIPMENT && (item || strap);
}

/**
 * Applies every input to every row of one cursor and checks the graph the moves make.
 * @param owner the screen
 * @param boxes the boxes of that cursor
 * @param n the box count
 * @param walkable whether the window is large enough to hold the rows apart
 */
static void walk_graph(int owner, const MwuiBox *boxes, int n, bool walkable) {
    static Rows rows;
    static int edge[MWUI_HIT_MAX_BOXES][4];
    rows.count = 0;
    for (int i = 0; i < n; ++i) {
        if (!boxes[i].focusable)
            continue;
        const int id = boxes[i].node->id;
        check(id > 0, "screen %d: a focusable row has id %d", owner, id);
        check(row_of(&rows, boxes, id) < 0, "screen %d: two focusable rows share id %d", owner, id);
        rows.box[rows.count++] = i;
    }
    const int first = mwui_focus_first(boxes, n);
    check(rows.count == 0 ? first == 0 : first == boxes[rows.box[0]].node->id,
          "screen %d: the first row", owner);
    int strap = 0;
    for (int r = rows.count - 1; r >= 0; --r)
        if (boxes[rows.box[r]].node->strap)
            strap = boxes[rows.box[r]].node->id;

    for (int r = 0; r < rows.count; ++r) {
        const MwuiBox *from = &boxes[rows.box[r]];
        const int id = from->node->id;
        const MwuiKind kind = from->node->kind;
        const bool turns = kind == MWUI_SLIDER || kind == MWUI_CHOICE || kind == MWUI_TABS;
        for (int in = MWUI_IN_UP; in <= MWUI_IN_NEXT_PAGE; ++in) {
            const bool pointer = in == MWUI_IN_POINTER_MOVE || in == MWUI_IN_POINTER_PRESS;
            const float x = pointer ? (from->rect.x0 + from->rect.x1) * 0.5f : 0.0f;
            const float y = pointer ? (from->rect.y0 + from->rect.y1) * 0.5f : 0.0f;
            MwuiNav nav = {.focus = id}, again = {.focus = id};
            const MwuiAction a = mwui_nav_input(&nav, boxes, n, (MwuiInput)in, x, y);
            const MwuiAction b = mwui_nav_input(&again, boxes, n, (MwuiInput)in, x, y);
            check(a.kind == b.kind && a.id == b.id && a.delta == b.delta &&
                      nav.focus == again.focus,
                  "screen %d row %d input %d answers twice alike", owner, id, in);
            check(row_of(&rows, boxes, nav.focus) >= 0,
                  "screen %d row %d input %d leaves focus on %d", owner, id, in, nav.focus);
            check((((unsigned)mwui_nav_take_events(&nav) & (unsigned)MWUI_EVENT_MOVE_SOUND) != 0) == (nav.focus != id),
                  "screen %d row %d input %d sounds exactly when the focus moves", owner, id, in);
            switch ((MwuiInput)in) {
            case MWUI_IN_UP:
            case MWUI_IN_DOWN:
            case MWUI_IN_LEFT:
            case MWUI_IN_RIGHT:
                if (turns && (in == MWUI_IN_LEFT || in == MWUI_IN_RIGHT)) {
                    check(a.kind == MWUI_ACT_ADJUST && a.id == id &&
                              a.delta == (in == MWUI_IN_LEFT ? -1 : 1) && nav.focus == id,
                          "screen %d row %d turns", owner, id);
                    edge[r][in] = r;
                } else {
                    check((a.kind == MWUI_ACT_NONE && nav.focus == id) ||
                              (a.kind == MWUI_ACT_FOCUS && a.id == nav.focus && a.id != id),
                          "screen %d row %d input %d moves or stays", owner, id, in);
                    edge[r][in] = row_of(&rows, boxes, nav.focus);
                }
                break;
            case MWUI_IN_ACCEPT:
                check(a.kind == MWUI_ACT_ACTIVATE && a.id == id, "screen %d row %d accepts", owner,
                      id);
                break;
            case MWUI_IN_BACK:
                check(a.kind == MWUI_ACT_BACK && nav.focus == id, "screen %d row %d goes back",
                      owner, id);
                break;
            case MWUI_IN_OPTIONS:
                check(strap ? a.kind == MWUI_ACT_ACTIVATE && a.id == strap
                            : a.kind == MWUI_ACT_NONE,
                      "screen %d row %d presses the strap", owner, id);
                break;
            case MWUI_IN_PREV_PAGE:
            case MWUI_IN_NEXT_PAGE:
                check(boxes[0].node->scrolls == MWUI_SCROLLS_SIDEWAYS
                          ? a.kind == MWUI_ACT_PAGE && a.delta == (in == MWUI_IN_NEXT_PAGE ? 1 : -1) && nav.focus == id
                          : a.kind == MWUI_ACT_NONE && nav.focus == id,
                      "screen %d row %d shifts a sideways page alone", owner, id);
                break;
            case MWUI_IN_POINTER_MOVE:
            case MWUI_IN_POINTER_PRESS:
                /* A row scrolled off its pane keeps its place in the walk and has no area to point at. */
                if (walkable && from->rect.x1 > from->rect.x0)
                    check(mwui_hit(boxes, n, x, y) != 0, "screen %d row %d is under its own middle",
                          owner, id);
                break;
            }
        }
        /* A focus on a row the tree does not hold starts again from the first row. */
        MwuiNav lost = {.focus = INT32_MAX};
        (void)mwui_nav_input(&lost, boxes, n, MWUI_IN_BACK, 0.0f, 0.0f);
        check(lost.focus == first, "screen %d: a lost focus returns to the first row", owner);
    }
    if (!walkable || rows.count == 0)
        return;
    /* Every row is reached from the first one, and the first one from every row: no dead end and no
     * orphan. */
    for (int backward = 0; backward < 2; ++backward) {
        static bool seen[MWUI_HIT_MAX_BOXES];
        memset(seen, 0, sizeof seen);
        seen[0] = true;
        for (bool grew = true; grew;) {
            grew = false;
            for (int r = 0; r < rows.count; ++r)
                for (int d = 0; d < 4; ++d) {
                    const int at = backward ? edge[r][d] : r, to = backward ? r : edge[r][d];
                    if (seen[at] && !seen[to])
                        seen[to] = grew = true;
                }
        }
        /* The strap button has its own input, so the directions need not lead to it or from it. */
        const bool from_strap = boxes[rows.box[0]].node->strap;
        for (int r = 0; r < rows.count; ++r) {
            const MwuiNode *node = boxes[rows.box[r]].node;
            const bool apart = from_strap || node->strap;
            const bool unled = !backward && pointer_alone(owner, node->id);
            check(seen[r] || apart || unled, "screen %d: row %d %s the first row", owner, node->id,
                  backward ? "cannot get back to" : "cannot be reached from");
        }
    }
}

/**
 * Checks every box of a solved tree is finite and not inside out.
 * @param owner the screen
 * @param boxes the boxes
 * @param n the box count
 */
static void check_boxes(int owner, const MwuiBox *boxes, int n) {
    for (int i = 0; i < n; ++i) {
        const MwuiRect r = boxes[i].rect;
        check(isfinite(r.x0) && isfinite(r.y0) && isfinite(r.x1) && isfinite(r.y1) &&
                  r.x1 >= r.x0 - 0.01f && r.y1 >= r.y0 - 0.01f,
              "screen %d: box %d is %g %g %g %g", owner, i, (double)r.x0, (double)r.y0,
              (double)r.x1, (double)r.y1);
    }
}

/**
 * Builds one screen and walks it in every window and for every seat.
 * @param def the screen
 */
static void walk_screen(const UI_ScreenDef *def) {
    static const float windows[][2] = {{426.0f, 240.0f},  {1.0f, 1.0f},         {1337.0f, 777.0f},
                                       {419.0f, 1999.0f}, {20000.0f, 10984.0f}, {640.0f, 480.0f}};
    int focus = 0;
    const MwuiNode *root = def->build(def->state, &focus);
    Test_Check(root != nullptr, "every screen builds");
    for (size_t z = 0; z < sizeof windows / sizeof windows[0]; ++z) {
        static MwuiBox boxes[MWUI_HIT_MAX_BOXES], mine[MWUI_HIT_MAX_BOXES];
        const float w = windows[z][0], h = windows[z][1];
        const bool walkable = w >= k_walkable_w && h >= k_walkable_h;
        const int n = solve(root, w, h, boxes);
        check(n > 0, "screen %d solves at %g by %g", def->owner, (double)w, (double)h);
        check_boxes(def->owner, boxes, n);
        const int cursors = def->seat_focus ? g_players : 1;
        for (int seat = 0; seat < cursors; ++seat) {
            int kept = 0;
            for (int i = 0; i < n; ++i)
                if (!def->seat_focus || boxes[i].node->seat == 0 || boxes[i].node->seat == seat + 1)
                    mine[kept++] = boxes[i];
            walk_graph(def->owner, mine, kept, walkable);
        }
    }
}

/**
 * Takes a menu cue and plays nothing.
 * @param cue the cue
 * @return MOTECH_OK
 */
static int silent(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

/**
 * Sends a fixed pseudo random input sequence through the router and folds every answer and focus
 * into one number.
 * @param def the screen
 * @return the fold
 */
static uint32_t route(const UI_ScreenDef *def) {
    UI_ScreenReset();
    check(UI_ScreenOpen(def->owner) == MOTECH_OK, "screen %d opens", def->owner);
    check(UI_ScreenTop(def->layer) == def->owner, "screen %d is on top", def->owner);
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(def->layer, rows, UI_SCENE_MAX_BOXES);
    check(count >= 0, "screen %d solves in the scene", def->owner);
    uint32_t random = 0x2545F491u, fold = 2166136261u;
    for (int step = 0; step < WALK_INPUTS; ++step) {
        random = random * 1664525u + 1013904223u;
        const MwuiInput input = (MwuiInput)((random >> 16u) % ((unsigned)MWUI_IN_BACK + 1u));
        const int seat = (int)((random >> 8u) % (unsigned)g_players);
        g_actions = 0;
        check(UI_ScreenInput(input, seat, 0.5f, 0.5f) == MOTECH_OK, "screen %d takes input %d",
              def->owner, (int)input);
        check(g_actions <= 1, "screen %d: one input makes at most one action", def->owner);
        const int focus = UI_SceneFocus(def->layer);
        if (g_actions) {
            check(g_action.seat == seat, "screen %d: the action carries its seat", def->owner);
            bool named = g_action.kind == MWUI_ACT_BACK;
            for (int i = 0; i < count; ++i)
                named = named || (rows[i].focusable && rows[i].id == g_action.id);
            check(named, "screen %d: action %d names row %d", def->owner, (int)g_action.kind,
                  g_action.id);
            fold = (fold ^ ((uint32_t)g_action.kind * 31u + (uint32_t)g_action.id)) * 16777619u;
        }
        fold = (fold ^ (uint32_t)focus) * 16777619u;
    }
    return fold;
}

/**
 * Opens and closes a screen while frames at one rate drive the menu ticks.
 * @param def the screen
 * @param hz the frame rate
 * @param opened receives the ticks to stand open
 * @param closed receives the ticks to leave
 */
static void cadence(const UI_ScreenDef *def, unsigned hz, int *opened, int *closed) {
    UI_ScreenReset();
    check(UI_ScreenOpen(def->owner) == MOTECH_OK, "screen %d opens at %u Hz", def->owner, hz);
    unsigned owed = 0;
    int ticks = 0;
    *opened = -1;
    *closed = -1;
    while (*closed < 0 && ticks < TICK_LIMIT) {
        owed += TICKS_PER_SECOND;
        for (; owed >= hz && *closed < 0 && ticks < TICK_LIMIT; owed -= hz) {
            check(UI_ScreenStep(MENU_STEP, silent) == MOTECH_OK, "screen %d ticks", def->owner);
            ++ticks;
            if (*opened < 0 && UI_SceneSettled(def->layer)) {
                *opened = ticks;
                check(UI_ScreenClose(def->owner) == MOTECH_OK, "screen %d closes", def->owner);
                ticks = 0;
            } else if (*opened >= 0 && !UI_SceneHeld(def->layer)) {
                *closed = ticks;
            }
        }
        menu_lag_set((1.0 - ((double)owed / (double)hz)) * MENU_STEP);
    }
    check(*opened > 0 && *closed > 0, "screen %d opens and leaves at %u Hz", def->owner, hz);
}

/**
 * Refusals of the router with nothing open and with arguments out of range.
 */
static void check_refusals(void) {
    UI_ScreenReset();
    check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_ERR_NOT_FOUND,
          "input with no screen");
    check(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0.0f, 0.0f) == MOTECH_ERR_INVALID, "a negative seat");
    check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, NAN, 0.0f) == MOTECH_ERR_INVALID,
          "a point that is no number");
    check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, INFINITY) == MOTECH_ERR_INVALID,
          "an infinite point");
    check(UI_ScreenTop(-1) == -1 && UI_ScreenTop(UI_LAYER_COUNT) == -1,
          "a layer out of range is empty");
    check(UI_ScreenOpen(-1) == MOTECH_ERR_NOT_FOUND &&
              UI_ScreenOpen(INT32_MAX) == MOTECH_ERR_NOT_FOUND,
          "an unregistered owner");
    check(UI_ScreenClose(3) == MOTECH_ERR_NOT_FOUND && UI_ScreenRefresh(3) == MOTECH_ERR_NOT_FOUND,
          "a screen that is not open");
    check(UI_ScreenStep(MENU_STEP, nullptr) == MOTECH_ERR_INVALID, "a tick with no seam");
}

/** Gives the match setup screens Blood Lust and its first arena. */
static void set_arena(void) {
    /* As many arenas as the page shows at once: a walk over one tree does not scroll it. */
    *Match_StateGet() = (MatchState){.count = {1, 3}, .arena = "PROVING GROUNDS", .mode = {.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"}, .mode_count = 7,
                                     .entry = MATCH_ENTRY_ARENA, .arenas = 12};
}

int main(void) {
    MoTechEngine *engine = InTest_Engine();
    Test_Check(engine != nullptr, "engine created");
    Sys_EngineBind(engine);
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "cvars registered");
    UI_ScreensRegisterAll();
    check(g_screen_count >= SCREENS_AT_LEAST && g_screen_count < MAX_SCREENS,
          "%d screens registered", g_screen_count);
    check_refusals();
    static const unsigned rates[] = {1, 37, 60, 984};
    for (int s = 0; s < g_screen_count; ++s) {
        const UI_ScreenDef *def = &g_screens[s];
        set_arena();
        for (g_players = 1; g_players <= MAX_PLAYERS; ++g_players) {
            check(PlayerSelect_Begin(g_players) == MOTECH_OK, "%d players pick", g_players);
            walk_screen(def);
            const uint32_t once = route(def);
            check(route(def) == once, "screen %d routes the same inputs the same way", def->owner);
        }
        g_players = 1;
        int opened = 0, closed = 0;
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
            int o, c;
            cadence(def, rates[r], &o, &c);
            if (r == 0) {
                opened = o;
                closed = c;
            }
            check(o == opened && c == closed, "screen %d takes the same ticks at %u Hz", def->owner,
                  rates[r]);
        }
    }
    UI_ScreenReset();
    (void)printf("ui_nav_graph: %d screens\n", g_screen_count);
    Sys_EngineBind(nullptr);
    InTest_Destroy();
    return 0;
}
