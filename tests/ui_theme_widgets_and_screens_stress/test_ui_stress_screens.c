/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every registered screen under hostile use, through the real registry and the real layout: odd and
 * degenerate targets, random menu inputs and pointer events at odd frame rates, focus walks in
 * every direction, rapid rebuilds, cuts and closes, and the refusals of the registry. Only the game
 * side of the seam is faked. */
#include <limits.h>

#include "../test_menu_steps.h"
#include "PORT/MENU_SEAM.H"
#include "motech/engine.h"
#include "motech/pointer.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "../fake_trials.h"
#include "ui/steel_pack.h"
#include "ui/ui_screen.h"
#include "ui_stress.h"
#include "../test_text.h"
#include "../source_tree.h"
#include "ui/screens/player_select.h"

/* The owners ROUTER.c routes, then the pages registered beside them. */
static const int k_owners[] = {
    0,     2,     3,     9,     24,    33, /* title */
    1,     14,    23,    25,    31,    32, /* pause */
    20001, 20002, 20005, 20028, 20032, 20033, 20046, /* options */
    5,     20003, 20013, 20022, 20023, 20024,        /* players */
    7,     8,                                        /* select */
    20,    21,    20018,                             /* match */
    26,                                              /* who plays */
    10,    15,    20020, 20021,                      /* trials */
    17,    18,                                       /* results */
    19,                                              /* player select */
    30,    20035, 20037,
};
#define OWNER_COUNT (sizeof k_owners / sizeof k_owners[0])

static long g_actions;

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    check(action && action->kind != MWUI_ACT_NONE, "the game hears a real action");
    ++g_actions;
    return MOTECH_OK;
}

void G_ResultsSnapshot(ResultsView *view) {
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

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    state->open[0] = true;
    state->seat[0] = (UI_SelectSeat){.seated = true, .choosing = true, .costumes = 1};
    state->loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true};
}

int G_TrialsCatalog(TrialsCatalog *catalog) {
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        catalog->stage[i] = TRIAL_STAGE_PENDING;
        catalog->next[i] =
            (TrialNeighbours){i + 1 < TRIALS_LEVEL_COUNT ? i + 1 : -1, i - 1, -1, -1};
    }
    catalog->focus = 0;
    catalog->fighters = 1;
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

static int g_open_screens;

/** No level is loaded, so the page has the arenas of the cartridge with no names. */
int Setup_Prepare(void) {
    MatchState *match = Match_StateGet();
    if (match->mode_count == 0) {
        match->mode = (MatchMode){.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"};
        match->mode_count = 7;
        match->arenas = 36;
    }
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
    ++g_open_screens;
}

void G_MenuClosed(int owner) {
    (void)owner;
    --g_open_screens;
}

static long g_cues;

static int play(uint32_t cue) {
    static const MenuSound cues[] = {MENU_SOUND_LEVEL, MENU_SOUND_TICK,  MENU_SOUND_STATIC, MENU_SOUND_CLOSE, MENU_SOUND_OPEN,
                                     MENU_SOUND_SLIDE, MENU_SOUND_LAND,  MENU_SOUND_ITEM,   MENU_SOUND_STRAP, MENU_SOUND_PLACE,
                                     MENU_SOUND_MEDAL, MENU_SOUND_FIGHTER, MENU_SOUND_TURN,  MENU_SOUND_WHOOSH};
    bool known = false;
    for (size_t i = 0; i < sizeof cues / sizeof cues[0]; ++i)
        known = known || cue == (uint32_t)cues[i];
    check(known, "a known cue, got %u", cue);
    ++g_cues;
    return MOTECH_OK;
}

static int refuse_cue(uint32_t cue) {
    (void)cue;
    return MOTECH_ERR_FULL;
}

static int layer_of(int owner) {
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer)
        if (UI_ScreenTop(layer) == owner)
            return layer;
    return -1;
}

static bool row_of(const UI_SceneRow *rows, int count, int id) {
    for (int i = 0; i < count; ++i)
        if (rows[i].focusable && rows[i].id == id)
            return true;
    return false;
}

static UI_Assets *g_assets;
static MoTechRendererApi g_renderer;
static Drawn g_drawn;
static long g_emits[3]; /* drawn, refused for a picture, refused otherwise */

/* Emits the open screens into a target. The screens name archive pictures no test holds, so a
 * refusal is an answer. */
static void emit(float w, float h) {
    const int status = UI_SceneEmit(g_assets, &g_renderer, w, h);
    check(status <= MOTECH_OK, "emit answers a status, got %d", status);
    ++g_emits[status == MOTECH_OK ? 0 : status == MOTECH_ERR_NOT_FOUND ? 1 : 2];
}

static void check_rows(int owner, int layer, const char *what) {
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    check(count >= 0, "screen %d solves %s", owner, what);
    for (int i = 0; i < count; ++i)
        check(isfinite(rows[i].x0) && isfinite(rows[i].y0) && isfinite(rows[i].x1) &&
                  isfinite(rows[i].y1) && rows[i].x1 >= rows[i].x0 && rows[i].y1 >= rows[i].y0,
              "row %d of screen %d is a rectangle %s", rows[i].id, owner, what);
    if (count > 0) {
        check(UI_SceneRows(layer, rows, 0) == -1, "screen %d with no room", owner);
        const int focus = UI_SceneFocus(layer);
        check(focus == 0 || row_of(rows, count, focus), "the focus %d of screen %d is a row %s",
              focus, owner, what);
    }
}

static void sweep_targets(int owner, int layer) {
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        emit((float)test_matrix_sizes[s].width, (float)test_matrix_sizes[s].height);
        check_rows(owner, layer, test_matrix_sizes[s].label);
    }
    static const float tiny[][2] = {{1, 1}, {1, 20000}, {20000, 1}};
    for (size_t i = 0; i < 3; ++i) {
        emit(tiny[i][0], tiny[i][1]);
        check_rows(owner, layer, "of one pixel");
        (void)UI_ScreenInput(MWUI_IN_POINTER_PRESS, 0, 0.5f, 0.5f);
        (void)UI_SceneHitAt(0.5f, 0.5f);
    }
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        if (v > 0.0f)
            continue;
        check(UI_SceneEmit(g_assets, &g_renderer, v, 480) == MOTECH_ERR_INVALID &&
                  UI_SceneEmit(g_assets, &g_renderer, 640, v) == MOTECH_ERR_INVALID,
              "no target of %g", (double)v);
    }
    static const float extremes[] = {INFINITY, 1.0e6f, FLT_MIN, 1.0e-45f};
    /* Rects of a degenerate target need not be finite, so they stay out of the count. */
    const long unfinite = g_drawn.unfinite;
    for (size_t i = 0; i < 4; ++i) {
        emit(extremes[i], extremes[i]);
        MwuiAction out;
        (void)UI_SceneInput(MWUI_IN_DOWN, 0, 0, &out);
        (void)UI_SceneHitAt(0.5f, 0.5f);
        float x0, x1;
        (void)UI_SceneTrack(1, &x0, &x1);
    }
    g_drawn.unfinite = unfinite;
    emit(1337, 777);
}

/* Every direction from every row lands on a row, and a walk from the focus reaches every row. */
static void walk_focus(int owner, int layer) {
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    int reached[UI_SCENE_MAX_BOXES];
    int n = 0;
    const int start = UI_SceneFocus(layer);
    if (count <= 0 || !row_of(rows, count, start))
        return;
    reached[n++] = start;
    for (int at = 0; at < n; ++at)
        for (int dir = MWUI_IN_UP; dir <= MWUI_IN_RIGHT; ++dir) {
            MwuiAction out;
            int raised = 0;
            check(UI_SceneSeatInput((MwuiInput)dir, 0, reached[at], &out, &raised), "a seat walks screen %d",
                  owner);
            if (out.kind != MWUI_ACT_FOCUS)
                continue;
            check(row_of(rows, count, out.id), "a walk from %d of screen %d lands on a row, got %d",
                  reached[at], owner, out.id);
            bool seen = false;
            for (int i = 0; i < n; ++i)
                seen = seen || reached[i] == out.id;
            if (!seen && n < UI_SCENE_MAX_BOXES)
                reached[n++] = out.id;
        }
    for (int i = 0; i < count; ++i) {
        if (!rows[i].focusable)
            continue;
        bool seen = false;
        for (int j = 0; j < n; ++j)
            seen = seen || reached[j] == rows[i].id;
        /* The pointer alone takes the turning items of equipment select. The directions turn them on their slots. */
        const int item = rows[i].id - UI_SELECT_ID_EQUIP_ITEM_TURN;
        if (owner == UI_SELECT_OWNER_EQUIPMENT && item >= 0 && item < SELECT_CORNERS)
            continue;
        /* The DEFAULT buttons of equipment select are strap buttons too. */
        if (owner == UI_SELECT_OWNER_EQUIPMENT &&
            (rows[i].id == UI_SELECT_ID_EQUIP_DEFAULT || rows[i].id == UI_SELECT_ID_EQUIP_DEFAULT + 1))
            continue;
        /* And so are those of character select, which turn the category. */
        if (owner == UI_SELECT_OWNER_CHARACTER && (rows[i].id == UI_SELECT_ID_CATEGORY || rows[i].id == UI_SELECT_ID_CATEGORY + 1))
            continue;
        /* Row 8 of the trial screens and row 320 of the bot page are strap buttons, which the options input presses. */
        check(seen || ((owner == 10 || owner == 15) && rows[i].id == 8) || (owner == 12 && rows[i].id == 320),
              "the directions reach row %d of screen %d", rows[i].id, owner);
    }
}

/* Holding one direction far past the end of the list stays on rows: a wrap or a stop, never a lost
 * focus. */
static void hold_directions(int owner, int layer) {
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    for (int dir = MWUI_IN_UP; dir <= MWUI_IN_RIGHT; ++dir)
        for (int i = 0; i < 80; ++i) {
            const int status = UI_ScreenInput((MwuiInput)dir, 0, 0.0f, 0.0f);
            check(status == MOTECH_OK, "screen %d holds direction %d: %d", owner, dir, status);
            const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
            const int focus = UI_SceneFocus(layer);
            check(focus == 0 || row_of(rows, count, focus),
                  "screen %d keeps the focus on a row, got %d", owner, focus);
        }
}

/* Random inputs and pointer events at every rate of the matrix and at 1 Hz, with the menu ticking
 * at 30. */
static void drive(int owner, int layer) {
    static uint64_t serial;
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT + 1; ++r) {
        const unsigned hz = r < TEST_MATRIX_RATE_COUNT ? test_matrix_rates[r].hz : 1u;
        double since = 0.0;
        for (int frame = 0; frame < 12; ++frame) {
            since += 30.0 / (double)hz;
            while (since >= 1.0) {
                since -= 1.0;
                check(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK, "screen %d ticks at %u Hz", owner, hz);
            }
            menu_lag_set((1.0 - (since)) * MENU_STEP);
            if (frame % 4 == 0)
                emit(419, 1999);
            const MwuiInput input = (MwuiInput)random_below((uint32_t)MWUI_IN_OPTIONS + 1u);
            const float x = (float)random_below(1000) / 1000.0f,
                        y = (float)random_below(1000) / 1000.0f;
            const int status = UI_ScreenInput(input, (int)random_below(4), x, y);
            check(status == MOTECH_OK, "screen %d takes input %d: %d", owner, (int)input, status);
            const MoTechPointerEvent event = {
                .serial = ++serial,
                .kind = (MoTechPointerEventKind)random_below((uint32_t)MOTECH_POINTER_BACK + 1u),
                .button = MOTECH_POINTER_PRIMARY,
                .point = {x * 1600.0f - 100.0f, y * 900.0f - 50.0f},
                .wheel = (int)random_below(3) - 1};
            const int pointed = UI_ScreenPointer(&event, 1337, 777);
            check(pointed <= MOTECH_OK, "screen %d takes pointer event %d: %d", owner,
                  (int)event.kind, pointed);
        }
    }
    menu_lag_set((double)NAN);
    emit(1337, 777);
    menu_lag_set(INFINITY);
    emit(1337, 777);
    menu_lag_set(0.0);
    for (size_t i = 0; i < HOSTILE_COUNT; ++i) {
        const float v = k_hostile[i];
        const int status = UI_ScreenInput(MWUI_IN_POINTER_MOVE, 0, v, v);
        check(isfinite(v) ? status == MOTECH_OK : status == MOTECH_ERR_INVALID, "pointer at %g: %d",
              (double)v, status);
        const MoTechPointerEvent event = {
            .serial = ++serial, .kind = MOTECH_POINTER_PRESS, .point = {v, v}};
        check(UI_ScreenPointer(&event, 1337, 777) <= MOTECH_OK, "event at %g", (double)v);
        const MoTechPointerEvent inside = {
            .serial = ++serial, .kind = MOTECH_POINTER_MOVE, .point = {1, 1}};
        check(UI_ScreenPointer(&inside, v, 777) <= MOTECH_OK &&
                  UI_ScreenPointer(&inside, 777, v) <= MOTECH_OK,
              "window of %g", (double)v);
        (void)UI_SceneHitAt(v, v);
    }
    check(UI_ScreenPointer(nullptr, 1337, 777) == MOTECH_ERR_INVALID, "no event");
    check(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0, 0) == MOTECH_ERR_INVALID &&
              UI_ScreenInput(MWUI_IN_ACCEPT, INT_MIN, 0, 0) == MOTECH_ERR_INVALID,
          "a negative seat");
    check_rows(owner, layer, "after the drive");
}

static void every_screen(void) {
    size_t opened = 0;
    for (size_t s = 0; s < OWNER_COUNT; ++s) {
        const int owner = k_owners[s];
        const int status = UI_ScreenOpen(owner);
        if (status != MOTECH_OK) {
            (void)printf("note: screen %d does not open here, status %d\n", owner, status);
            continue;
        }
        ++opened;
        const int layer = layer_of(owner);
        check(layer >= 0, "screen %d tops its layer", owner);
        emit(1337, 777);
        for (int i = 0; i < 40; ++i)
            check(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK, "screen %d settles", owner);
        sweep_targets(owner, layer);
        walk_focus(owner, layer);
        hold_directions(owner, layer);
        drive(owner, layer);
        for (int i = 0; i < 100; ++i)
            check(UI_ScreenRefresh(owner) == MOTECH_OK, "screen %d rebuilds", owner);
        check_rows(owner, layer, "after 100 rebuilds");
        check(UI_ScreenClose(owner) == MOTECH_OK, "screen %d closes", owner);
        check(UI_ScreenClose(owner) == MOTECH_ERR_NOT_FOUND &&
                  UI_ScreenRefresh(owner) == MOTECH_ERR_NOT_FOUND,
              "screen %d is gone", owner);
        for (int i = 0; i < 20; ++i)
            (void)UI_ScreenStep(MENU_STEP, play);
        check(!UI_SceneHeld(layer), "the layer of screen %d empties", owner);
        UI_ScreenReset();
    }
    check(opened == OWNER_COUNT - 1, "the routed screens open, got %zu", opened);
}

/* Screens opened, cut and closed over each other faster than any transition ends. */
static void churn(void) {
    static const int menu[] = {3, 5, 20001, 20002, 20005, 20028, 20032, 20033, 20046};
    enum { MENU = sizeof menu / sizeof menu[0] };
    int refused = 0;
    for (int i = 0; i < MENU; ++i) {
        const int status = UI_ScreenOpen(menu[i]);
        check(status == MOTECH_OK || status == MOTECH_ERR_NOMEM, "open %d: %d", menu[i], status);
        refused += status == MOTECH_ERR_NOMEM;
    }
    check(refused == MENU - 8, "a layer holds eight screens, refused %d", refused);
    UI_ScreenReset();
    check(g_open_screens == 0, "every opening has its close, %d left", g_open_screens);
    for (int i = 0; i < 6000; ++i) {
        const int owner = k_owners[random_below((uint32_t)OWNER_COUNT)];
        int status = MOTECH_OK;
        switch (random_below(7)) {
        case 0:
            status = UI_ScreenOpen(owner);
            break;
        case 1:
            status = UI_ScreenClose(owner);
            break;
        case 2:
            status = UI_ScreenRefresh(owner);
            break;
        case 3:
            status = UI_ScreenCut(owner, random_below(2) ? UI_CUT_SETTLED : UI_CUT_OPENING);
            break;
        case 4:
            status = UI_ScreenStep(MENU_STEP, play);
            break;
        case 5:
            status = UI_ScreenInput((MwuiInput)random_below(9), 0, 0.5f, 0.5f);
            break;
        default:
            emit((float)(1 + random_below(2000)), (float)(1 + random_below(2000)));
            break;
        }
        check(status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND || status == MOTECH_ERR_NOMEM,
              "churn step %d on screen %d: %d", i, owner, status);
        if (i % 997 == 0)
            UI_ScreenReset();
    }
    UI_ScreenReset();
    check(g_open_screens == 0, "the churn balances, %d left", g_open_screens);
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer)
        check(UI_ScreenTop(layer) == -1 && !UI_SceneHeld(layer), "layer %d is empty", layer);
    check(!UI_SceneActive(), "no scene is left");
}

static const MwuiNode *null_build(void *state, int *focus_id) {
    (void)state, (void)focus_id;
    return nullptr;
}

static const char *words(void *state, const char *key) {
    (void)state;
    return key;
}

static void registry_refusals(void) {
    const UI_ScreenDef good = {.owner = 90001,
                               .backdrop = UI_BACKDROP_BLACK,
                               .layer = UI_LAYER_HUD,
                               .name = "stress",
                               .build = null_build,
                               .text = words,
                               .type = &UI_SCREEN_MENU};
    UI_ScreenDef bad[8];
    for (int i = 0; i < 8; ++i)
        bad[i] = good;
    bad[0].owner = INT_MIN;
    bad[1].name = nullptr;
    bad[2].name = "";
    bad[3].backdrop = UI_BACKDROP_COUNT;
    bad[4].layer = -1;
    bad[5].layer = UI_LAYER_COUNT;
    bad[6].build = nullptr;
    bad[7].text = nullptr;
    for (int i = 0; i < 8; ++i) {
        char why[2] = {'x', 'x'};
        check(UI_ScreenRegister(&bad[i]) == MOTECH_ERR_INVALID, "definition %d is refused", i);
        check(UI_ScreenCheck(&bad[i], why, 1) == MOTECH_ERR_INVALID && why[0] == '\0' &&
                  why[1] == 'x',
              "a one byte reason");
        check(UI_ScreenCheck(&bad[i], nullptr, 100) == MOTECH_ERR_INVALID, "no reason buffer");
    }
    check(UI_ScreenRegister(nullptr) == MOTECH_ERR_INVALID &&
              UI_ScreenCheck(nullptr, nullptr, 0) == MOTECH_ERR_INVALID,
          "no definition");
    check(UI_ScreenRegister(&good) == MOTECH_OK && UI_ScreenRegister(&good) == MOTECH_ERR_EXISTS,
          "one owner once");
    check(UI_ScreenOpen(90001) == MOTECH_ERR_CONTRACT && UI_ScreenTop(UI_LAYER_HUD) == -1,
          "a build of nothing");
    check(UI_ScreenCut(90001, UI_CUT_SETTLED) == MOTECH_ERR_CONTRACT, "a cut to nothing");
    check(UI_ScreenCut(3, (UI_CutHow)7) == MOTECH_ERR_INVALID, "no such cut");
    static const int missing[] = {INT_MIN, -1, 34, 90002, INT_MAX};
    for (size_t i = 0; i < sizeof missing / sizeof missing[0]; ++i)
        check(UI_ScreenOpen(missing[i]) == MOTECH_ERR_NOT_FOUND &&
                  UI_ScreenClose(missing[i]) == MOTECH_ERR_NOT_FOUND &&
                  UI_ScreenRefresh(missing[i]) == MOTECH_ERR_NOT_FOUND &&
                  UI_ScreenCut(missing[i], UI_CUT_OPENING) == MOTECH_ERR_NOT_FOUND,
              "owner %d is not registered", missing[i]);
    static const int layers[] = {INT_MIN, -1, UI_LAYER_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof layers / sizeof layers[0]; ++i) {
        const int l = layers[i];
        UI_SceneRow row;
        check(UI_ScreenTop(l) == -1 && UI_SceneFocus(l) == 0 && !UI_SceneHeld(l) &&
                  !UI_SceneSettled(l) && !UI_SceneDismiss(l) && UI_SceneRows(l, &row, 1) == -1 &&
                  !UI_SceneSet(l, nullptr) && !UI_SceneShow(l, nullptr) &&
                  !UI_SceneUpdate(l, nullptr) && !UI_SceneQueue(l, nullptr),
              "layer %d is out of range", l);
        UI_SceneClear(l);
    }
    UI_Scene none = {0};
    check(!UI_SceneSet(0, &none) && !UI_SceneShow(0, &none) && !UI_SceneQueue(0, &none),
          "an empty scene");
    check(UI_ScreenStep(MENU_STEP, nullptr) == MOTECH_ERR_INVALID, "no cue seam");
    check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0, 0) == MOTECH_ERR_NOT_FOUND, "input with no screen");
    const MoTechPointerEvent event = {.serial = 1, .kind = MOTECH_POINTER_MOVE};
    check(UI_ScreenPointer(&event, 640, 480) == MOTECH_ERR_NOT_FOUND, "a pointer with no screen");
    check(UI_ScreenOpen(3) == MOTECH_OK && UI_ScreenStep(MENU_STEP, refuse_cue) == MOTECH_ERR_FULL,
          "a refused cue is reported");
    check(UI_ScreenBind(g_assets, nullptr) == MOTECH_ERR_INVALID, "a half bound pair");
    check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "unbound");
    UI_SceneClearAll();
    UI_ScreenReset();
}

int main(void) {
    const MoTechEngineConfig cfg = {
        .table = {(uint32_t)sizeof(MoTechEngineConfig),
                  ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
        .tick_rate = SYS_ENGINE_TICK_RATE,
        .fs = motech_fs_host()};
    MoTechEngine *engine = motech_engine_create(&cfg);
    check(engine != nullptr, "engine created");
    Sys_EngineBind(engine);
    check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "cvars registered");
    MoTechVfs *vfs = motech_vfs_create();
    check(motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK &&
              SteelPack_Load(vfs) == MOTECH_OK,
          "the cap pack");
    g_assets = borrowed_assets();
    g_renderer = fake_renderer(&g_drawn);
    UI_ScreensRegisterAll();
    check(PlayerSelect_Begin(1) == MOTECH_OK, "one player picks, whose cursor walks the whole page");
    every_screen();
    churn();
    registry_refusals();
    check(g_actions > 0 && g_cues > 0 && g_emits[0] > 0, "actions, cues and frames happened");
    check(g_drawn.unfinite == 0, "every draw of a finite target is finite, %ld were not",
          g_drawn.unfinite);
    (void)printf("ui_stress_screens: %zu screens, %ld actions, frames %ld drawn %ld without a "
                 "picture %ld refused\n",
                 OWNER_COUNT, g_actions, g_emits[0], g_emits[1], g_emits[2]);
    UI_ScreenReset();
    UI_AssetsFree(g_assets);
    SteelPack_Unload();
    motech_vfs_destroy(vfs);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return finish("ui_stress_screens");
}
