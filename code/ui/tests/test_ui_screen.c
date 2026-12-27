/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_screen.c
 * @brief The screen registry: definitions, layers, the stack of open screens and the route from input to G_MenuAction.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../game/include/COMMON/FIXED_STEP.H"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../ui_screen.h"

enum { OWNER_MAIN = 101, OWNER_SIDE = 102, OWNER_NOTICE = 103, OWNER_HUD = 104, OWNER_BROKEN = 105, OWNER_BAR = 106,
       OWNER_FLAKY = 107, OWNER_SILENT_BOOT = 108, OWNER_SILENT_BACKDROP = 109,
       OWNER_SILENT_PROMPT = 110, OWNER_UNTYPED = 111, OWNER_PAUSE = 112, OWNER_HUSHED = 113,
       OWNER_EVERY = 200 };

static int g_actions, g_opened_count, g_closed_count;
static int g_last_owner = -1;
static MwuiAction g_last_action;
static int g_opened_log[16], g_closed_log[16];
static int g_builds;

/**
 * Records the action the registry routes.
 * @param owner the screen owner
 * @param action the solved action
 * @return MOTECH_OK
 */
int G_MenuAction(int owner, const MwuiAction *action)
{
    ++g_actions;
    g_last_owner = owner;
    g_last_action = *action;
    return MOTECH_OK;
}

/**
 * Records one screen opening.
 * @param owner the screen owner
 */
void G_MenuOpened(int owner)
{
    if (g_opened_count < 16)
        g_opened_log[g_opened_count] = owner;
    ++g_opened_count;
}

/**
 * Records one screen closing.
 * @param owner the screen owner
 */
void G_MenuClosed(int owner)
{
    if (g_closed_count < 16)
        g_closed_log[g_closed_count] = owner;
    ++g_closed_count;
}

static const MwuiNode k_main_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "title"},
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "play"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "quit"},
};
static const MwuiNode k_main = {.kind = MWUI_PANEL, .id = 100, MWUI_CHILDREN(k_main_rows)};
static const MwuiNode k_side_rows[] = {{.kind = MWUI_BUTTON, .id = 11, .text_key = "yes"},
                                       {.kind = MWUI_BUTTON, .id = 12, .text_key = "no"}};
static const MwuiNode k_side = {.kind = MWUI_PANEL, .id = 110, MWUI_CHILDREN(k_side_rows)};
static const MwuiNode k_bar_rows[] = {{.kind = MWUI_BAR, .id = 21, .text_key = "title"},
                                      {.kind = MWUI_IMAGE, .id = 22, .text_key = "portrait"},
                                      {.kind = MWUI_BUTTON, .id = 23, .text_key = "play"}};
static const MwuiNode k_bar = {.kind = MWUI_PANEL, .id = 120, MWUI_CHILDREN(k_bar_rows)};

/**
 * Builds the main screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_main(void *state, int *focus)
{
    (void)state;
    ++g_builds;
    (void)focus;
    return &k_main;
}

/**
 * Builds the side screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_side(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return &k_side;
}

/**
 * Builds the bar screen.
 * @param state unused
 * @param focus the starting focus, kept
 * @return the tree
 */
static const MwuiNode *build_bar(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return &k_bar;
}

/**
 * Builds nothing, as a broken screen does.
 * @param state unused
 * @param focus unused
 * @return nullptr
 */
static const MwuiNode *build_none(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return nullptr;
}

/**
 * Answers every key with itself.
 * @param state unused
 * @param key the text key
 * @return the key
 */
static const char *echo(void *state, const char *key)
{
    (void)state;
    return key;
}

/**
 * Fills every bar halfway.
 * @param state unused
 * @param id unused
 * @return one half
 */
static float half(void *state, int id)
{
    (void)state;
    (void)id;
    return 0.5f;
}

static int g_cue_open, g_cue_close, g_cue_move, g_cue_leave, g_cue_refuse;
/** The built frame the next tick is, and the frame each cue last sounded in, -1 for never. */
static int g_frame;
static int g_cue_open_frame = -1, g_cue_close_frame = -1;

/**
 * Records one cue the registry plays on a tick, or refuses it when asked to.
 * @param cue the cue id
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND while g_cue_refuse is set
 */
static int play_stub(uint32_t cue)
{
    if (cue == menu_cue(MENU_ACT_OPEN)) {
        ++g_cue_open;
        g_cue_open_frame = g_frame;
    }
    if (cue == menu_cue(MENU_ACT_CLOSE)) {
        ++g_cue_close;
        g_cue_close_frame = g_frame;
    }
    if (cue == menu_cue(MENU_ACT_MOVE))
        ++g_cue_move;
    if (cue == menu_cue(MENU_ACT_LEAVE))
        ++g_cue_leave;
    return g_cue_refuse ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

/**
 * Ticks the registry until every layer is settled, with a bound well past the longest lifecycle.
 * @return the status of the first refused tick, MOTECH_OK when every tick passed
 */
static int settle(void)
{
    int status = MOTECH_OK;
    for (int tick = 0; tick < 40; ++tick) {
        const int stepped = UI_ScreenTick(play_stub);
        if (status == MOTECH_OK)
            status = stepped;
    }
    return status;
}

/** A host that renders at its own rate over the fixed step: what it owes the simulation, in exact integers. */
typedef struct HostClock {
    unsigned owed;  /* GAME_TICK_HZ for every host frame, less the host rate for every step run */
    uint32_t since; /* steps since the last built frame */
} HostClock;

/**
 * Runs one host frame: the fixed steps that are due, the way the engine runs them.
 * @param clock the clock
 * @param hz the host rate
 * @return the game frames the steps built
 */
static int host_frame(HostClock *clock, unsigned hz)
{
    int built = 0;
    for (clock->owed += GAME_TICK_HZ; clock->owed >= hz; clock->owed -= hz)
        built += Game_StepFrame(&clock->since) ? 1 : 0;
    return built;
}

/**
 * Builds one frame of the menus and counts it.
 * @return the status of the tick
 */
static int built_frame(void)
{
    ++g_frame;
    return UI_ScreenTick(play_stub);
}

/**
 * Resets the cue counters and the frame count.
 */
static void forget_cues(void)
{
    g_cue_open = g_cue_close = g_cue_move = g_cue_leave = 0;
    g_cue_open_frame = g_cue_close_frame = -1;
    g_frame = 0;
}

/**
 * Checks one host rate: a screen change of an open screen spans 13 built frames however fast the host renders, the close
 * sound comes on the first and the open sound seven frames later, and the input of the close and the hold is dropped while
 * the queued open still fires.
 * @param rate the matrix rate
 * @param user unused
 * @return 0 when every check passes
 */
static int check_switch_at_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "the first screen opens at the rate");
    for (int i = 0; i < 20; ++i)
        Test_Check(built_frame() == MOTECH_OK, "the first screen settles");
    forget_cues();
    const int actions = g_actions;
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE,
               "the press opens the next screen on the stack");
    HostClock clock = {0};
    unsigned frames = 0;
    int dropped = 0;
    while (!(g_frame > 0 && UI_SceneSettled(UI_LAYER_MENU)) && frames < 20000u) {
        ++frames;
        for (int due = host_frame(&clock, rate->hz); due > 0 && !(g_frame > 0 && UI_SceneSettled(UI_LAYER_MENU)); --due) {
            Test_Check(built_frame() == MOTECH_OK, "a frame of the switch ticks");
            if (g_frame == 3 || g_frame == MWUI_CLOSE_TICKS + 1) {
                Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_actions == actions,
                           "a press during the close or the hold is dropped");
                ++dropped;
            }
        }
    }
    const int span = MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS;
    Test_Check(g_frame == span && span == 13, "the switch takes 13 built frames at the rate");
    Test_Check(dropped == 2 && g_cue_close == 1 && g_cue_open == 1 && g_cue_close_frame == 1 && g_cue_open_frame == 8 &&
                   g_cue_open_frame - g_cue_close_frame == 1 + MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS - 1,
               "the close sound comes first and the queued open sound fires seven frames later");
    Test_Check(g_cue_leave == 0, "the close half of a switch sounds no focus tick");
    /* the wall time: 13 frames of two steps at 60 a second, 433 ms, to within one host frame */
    const double seconds = (double)frames / (double)rate->hz;
    const double built = (double)span * (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ;
    Test_Check(seconds >= built - 1e-9 && seconds <= built + 1.0 / (double)rate->hz + 1e-9,
               "the switch lasts 433 ms at the 2 step frame, derived from the rate");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_actions == actions + 1 && g_last_owner == OWNER_SIDE,
               "the opened screen takes the input again");
    return 0;
}

/**
 * Checks that a host rate builds thirty frames a second: 984 host frames at 984 Hz and 37 at 37 Hz each build exactly 30,
 * with no drift over ten seconds.
 * @param rate the matrix rate
 * @param user unused
 * @return 0 when every check passes
 */
static int check_frames_per_second(const TestMatrixRate *rate, void *user)
{
    (void)user;
    HostClock clock = {0};
    int frames = 0;
    for (unsigned frame = 0; frame < rate->hz * 10u; ++frame) {
        frames += host_frame(&clock, rate->hz);
        if (frame + 1u == rate->hz)
            Test_Check(frames == 30, "one second of host frames builds 30 game frames");
    }
    Test_Check(frames == 300, "ten seconds build 300 frames with no drift");
    return 0;
}

/**
 * Checks the cursor cue: one 3713 for every move of the focus to another id, none for a repeat of the same id, one however
 * many moves a tick holds.
 */
static void check_move_cue(void)
{
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "the screen for the cursor opens");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    forget_cues();
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 1,
               "a pad move to another row sounds the cursor cue once");
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 1,
               "a move into the edge keeps the same id and sounds nothing");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 1,
               "an activation of the focused row sounds no cursor cue");
    Test_Check(UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 2,
               "a move back sounds the cursor cue again");
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && UI_ScreenInput(MWUI_IN_UP, 0, 0.0f, 0.0f) == MOTECH_OK &&
                   built_frame() == MOTECH_OK && g_cue_move == 3,
               "two moves inside one built frame sound the cue once");
    UI_SceneRow rows[8];
    Test_Check(UI_SceneRows(UI_LAYER_MENU, rows, 8) == 3, "the rows of the screen solve");
    const float x = (rows[2].x0 + rows[2].x1) * 0.5f, y = (rows[2].y0 + rows[2].y1) * 0.5f;
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_MOVE, 0, x, y) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 4,
               "a pointer onto another row sounds the cursor cue");
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_MOVE, 0, x, y) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_move == 4,
               "a pointer that stays on its row sounds nothing");
    UI_ScreenReset();
}

/**
 * Checks cue 3700: a screen that leaves the stack sounds it once with the close sound, and a switch to the next screen
 * never does.
 */
static void check_leave_cue(void)
{
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "the first screen opens");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK, "the second screen opens over it");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_leave == 1 && g_cue_close == 1,
               "closing the top screen sounds 3700 once and 3702 once");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    Test_Check(g_cue_leave == 1 && g_cue_close == 1 && g_cue_open == 1 && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   UI_SceneSettled(UI_LAYER_MENU),
               "the screen beneath opens with 3703 and 3700 does not sound again");
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_MAIN) == MOTECH_OK && built_frame() == MOTECH_OK && g_cue_leave == 1 && g_cue_close == 1,
               "the last screen of a layer leaves with 3700 and 3702");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    Test_Check(g_cue_leave == 1 && g_cue_open == 0 && !UI_SceneActive(), "the emptied layer opens nothing and sounds nothing");
    forget_cues();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "a screen opens on the empty layer");
    for (int i = 0; i < 20; ++i)
        (void)built_frame();
    Test_Check(g_cue_open == 1 && g_cue_close == 0 && g_cue_leave == 0, "an opening on an empty layer sounds 3703 only");
    UI_ScreenReset();
}

/** The states a layer can be in when a cut reaches it. */
typedef enum { BEFORE_EMPTY, BEFORE_SETTLED, BEFORE_OPENING, BEFORE_CLOSING, BEFORE_HOLDING, BEFORE_QUEUED, BEFORE_COUNT } Before;

/**
 * Puts the menu layer in one state.
 * @param before the state
 */
static void reach(Before before)
{
    UI_ScreenReset();
    if (before == BEFORE_EMPTY)
        return;
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "a screen opens before the cut");
    if (before == BEFORE_OPENING)
        return;
    Test_Check(settle() == MOTECH_OK, "the screen settles before the cut");
    if (before == BEFORE_SETTLED)
        return;
    if (before == BEFORE_CLOSING) {
        Test_Check(UI_ScreenClose(OWNER_MAIN) == MOTECH_OK, "the screen starts closing");
        return;
    }
    Test_Check(UI_ScreenOpen(OWNER_BAR) == MOTECH_OK, "a change queues");
    if (before == BEFORE_HOLDING)
        for (int i = 0; i < MWUI_CLOSE_TICKS + 1; ++i)
            (void)built_frame();
}

/**
 * Checks a cut from every state: the layer holds only the new screen at once, SETTLED sounds nothing and stands open,
 * OPENING sounds 3703 once, and the game hears every close and the open.
 */
static void check_cut(void)
{
    static const UI_CutHow hows[] = {UI_CUT_SETTLED, UI_CUT_OPENING};
    for (int h = 0; h < 2; ++h) {
        for (int b = BEFORE_EMPTY; b < BEFORE_COUNT; ++b) {
            reach((Before)b);
            const int held = b == BEFORE_EMPTY || b == BEFORE_CLOSING ? 0 : (b >= BEFORE_HOLDING ? 2 : 1);
            const int closed = g_closed_count, opened = g_opened_count;
            forget_cues();
            Test_Check(UI_ScreenCut(OWNER_SIDE, hows[h]) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE,
                       "a cut puts the screen on top");
            Test_Check(g_closed_count == closed + held && g_opened_count == opened + 1,
                       "the game hears each close and the open");
            UI_SceneRow rows[8];
            Test_Check(UI_SceneRows(UI_LAYER_MENU, rows, 8) == 3 && rows[0].id == 110,
                       "only the new root stands at once");
            Test_Check(UI_SceneSettled(UI_LAYER_MENU) == (hows[h] == UI_CUT_SETTLED),
                       "SETTLED stands open and OPENING has to open");
            /* 3700 of a screen that left before the cut is that close's own cue */
            const int leave = b == BEFORE_CLOSING ? 1 : 0;
            Test_Check(settle() == MOTECH_OK && g_cue_close == 0 && g_cue_move == 0 && g_cue_leave == leave &&
                           g_cue_open == (hows[h] == UI_CUT_OPENING ? 1 : 0),
                       "a cut sounds no close and only OPENING sounds 3703, once");
            Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1,
                       "nothing lies beneath the cut screen");
        }
    }
    reach(BEFORE_SETTLED);
    const int closed = g_closed_count;
    Test_Check(UI_ScreenCut(OWNER_BROKEN, UI_CUT_SETTLED) == MOTECH_ERR_CONTRACT &&
                   UI_ScreenCut(OWNER_BROKEN, UI_CUT_OPENING) == MOTECH_ERR_CONTRACT &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN && UI_SceneSettled(UI_LAYER_MENU) && g_closed_count == closed,
               "a failed build leaves the old screen open");
    Test_Check(UI_ScreenCut(999, UI_CUT_SETTLED) == MOTECH_ERR_NOT_FOUND &&
                   UI_ScreenCut(OWNER_SIDE, (UI_CutHow)2) == MOTECH_ERR_INVALID,
               "an unknown owner and an unknown way are refused");
    UI_ScreenReset();
}

/**
 * Checks that a definition the check accepts also opens: every backdrop on every layer, opened, cut to and refreshed.
 */
static void check_every_backdrop(void)
{
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
        for (int backdrop = 0; backdrop < UI_BACKDROP_COUNT; ++backdrop) {
            const int owner = OWNER_EVERY + layer * UI_BACKDROP_COUNT + backdrop;
            const UI_ScreenDef def = {.owner = owner, .backdrop = backdrop, .layer = layer, .name = "every",
                                      .build = build_side, .text = echo, .type = &UI_SCREEN_MENU};
            Test_Check(UI_ScreenRegister(&def) == MOTECH_OK, "a definition with any backdrop registers");
            Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "a registered screen opens");
            Test_Check(UI_ScreenCut(owner, UI_CUT_SETTLED) == MOTECH_OK && UI_ScreenRefresh(owner) == MOTECH_OK,
                       "a registered screen can be cut to and refreshed");
            UI_ScreenReset();
        }
    }
}

static bool g_flaky_fails;

/**
 * Builds the main screen until told to fail.
 * @param state unused
 * @param focus unused
 * @return the tree, or nullptr while g_flaky_fails is set
 */
static const MwuiNode *build_flaky(void *state, int *focus)
{
    (void)state;
    (void)focus;
    return g_flaky_fails ? nullptr : &k_main;
}

/** Checks that a missing seam, a negative seat and a point that is no finite number are refused and route nothing. */
static void check_refused_input(void)
{
    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && settle() == MOTECH_OK, "a screen stands open");
    const int actions = g_actions;
    static const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, bad[i], 0.5f) == MOTECH_ERR_INVALID &&
                       UI_ScreenInput(MWUI_IN_POINTER_PRESS, 0, 0.5f, bad[i]) == MOTECH_ERR_INVALID,
                   "a point that is no finite number is refused");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0.0f, 0.0f) == MOTECH_ERR_INVALID && g_actions == actions,
               "a negative seat is refused and nothing is routed");
    Test_Check(UI_ScreenTick(nullptr) == MOTECH_ERR_INVALID, "a tick with no seam is refused");
    char why[4] = "zzz";
    Test_Check(UI_ScreenCheck(nullptr, why, sizeof why) == MOTECH_ERR_INVALID && strcmp(why, "scr") == 0,
               "a reason is cut to its buffer");
    Test_Check(UI_ScreenCheck(nullptr, why, 0) == MOTECH_ERR_INVALID && strcmp(why, "scr") == 0,
               "a buffer of no room is left alone");
    UI_ScreenReset();
}

/**
 * Checks a close over a screen that refuses to rebuild: the close reports the refusal and the layer closes all the same, so
 * the closed screen's tree takes no input for the screen beneath.
 */
static void check_close_over_broken(void)
{
    UI_ScreenReset();
    g_flaky_fails = false;
    const UI_ScreenDef flaky = {.owner = OWNER_FLAKY, .layer = UI_LAYER_MENU, .name = "flaky", .build = build_flaky,
                                .text = echo, .type = &UI_SCREEN_MENU};
    Test_Check(UI_ScreenRegister(&flaky) == MOTECH_OK && UI_ScreenOpen(OWNER_FLAKY) == MOTECH_OK &&
                   settle() == MOTECH_OK && UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK,
               "a screen opens over one that will not rebuild");
    g_flaky_fails = true;
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_ERR_CONTRACT && UI_ScreenTop(UI_LAYER_MENU) == OWNER_FLAKY,
               "the close reports the refused build");
    Test_Check(settle() == MOTECH_OK && !UI_SceneActive() && g_cue_close == 1 && g_cue_leave == 1,
               "the closed screen's tree leaves the layer with its cues");
    const int actions = g_actions;
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_ERR_NOT_FOUND && g_actions == actions,
               "no input reaches the screen beneath through a stale tree");
    g_flaky_fails = false;
    UI_ScreenReset();
}

/**
 * Checks that the silent screen types sound nothing through a whole boot: the probe opens and closes, the backdrop and the
 * press page stand, and the start of the demo takes both down.
 */
static void check_boot_is_silent(void)
{
    const UI_ScreenDef probe = {.owner = OWNER_SILENT_BOOT, .layer = UI_LAYER_MENU, .name = "probe", .build = build_side,
                                .text = echo, .type = &UI_SCREEN_BOOT};
    const UI_ScreenDef backdrop = {.owner = OWNER_SILENT_BACKDROP, .layer = UI_LAYER_HUD, .name = "backdrop",
                                   .build = build_side, .text = echo, .type = &UI_SCREEN_BACKDROP};
    const UI_ScreenDef prompt = {.owner = OWNER_SILENT_PROMPT, .layer = UI_LAYER_MENU, .name = "prompt",
                                 .build = build_main, .text = echo, .type = &UI_SCREEN_PROMPT};
    Test_Check(UI_ScreenRegister(&probe) == MOTECH_OK && UI_ScreenRegister(&backdrop) == MOTECH_OK &&
                   UI_ScreenRegister(&prompt) == MOTECH_OK,
               "the silent screens register");
    UI_ScreenReset();
    forget_cues();
    Test_Check(UI_ScreenOpen(OWNER_SILENT_BOOT) == MOTECH_OK && settle() == MOTECH_OK &&
                   UI_ScreenClose(OWNER_SILENT_BOOT) == MOTECH_OK && settle() == MOTECH_OK,
               "the boot probe opens and closes");
    Test_Check(UI_ScreenOpen(OWNER_SILENT_BACKDROP) == MOTECH_OK &&
                   UI_ScreenCut(OWNER_SILENT_PROMPT, UI_CUT_SETTLED) == MOTECH_OK && settle() == MOTECH_OK &&
                   UI_ScreenClose(OWNER_SILENT_PROMPT) == MOTECH_OK &&
                   UI_ScreenClose(OWNER_SILENT_BACKDROP) == MOTECH_OK && settle() == MOTECH_OK,
               "the press page and its backdrop close for the demo");
    Test_Check(g_cue_open == 0 && g_cue_close == 0 && g_cue_leave == 0 && g_cue_move == 0,
               "a silent boot sounds no cue");
    UI_ScreenReset();
}

/**
 * Checks that the pause panel opens in silence, over the match and again when the page it opened closes, and that every other
 * change of it sounds.
 */
static void check_pause_opens_in_silence(void)
{
    const UI_ScreenDef pause = {.owner = OWNER_PAUSE, .backdrop = UI_BACKDROP_PAUSE, .layer = UI_LAYER_MENU, .name = "pause",
                                .build = build_main, .text = echo, .type = &UI_SCREEN_PAUSE};
    Test_Check(UI_ScreenTypeMuted(&UI_SCREEN_PAUSE) == (unsigned)MWUI_EVENT_OPEN_SOUND, "the pause mutes its opening alone");
    Test_Check(UI_ScreenRegister(&pause) == MOTECH_OK, "the pause registers");
    UI_ScreenReset();
    forget_cues();
    Test_Check(UI_ScreenOpen(OWNER_PAUSE) == MOTECH_OK && settle() == MOTECH_OK, "the pause opens");
    Test_Check(g_cue_open == 0 && g_cue_close == 0 && g_cue_leave == 0 && g_cue_move == 0, "and nothing sounds");
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK && g_cue_close == 1 && g_cue_open == 1,
               "a page chosen from it sounds its change");
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_PAUSE &&
                   g_cue_close == 1 && g_cue_open == 0,
               "going back sounds the page that closes alone");
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_PAUSE) == MOTECH_OK && settle() == MOTECH_OK && g_cue_close == 1 && g_cue_open == 0,
               "the pause sounds as it closes");
    UI_ScreenReset();
}

/**
 * Checks that a screen of a hushed type arrives with no cue, over a standing screen with a cursor move still to sound and
 * behind a screen that closes in the same tick, and that leaving it sounds.
 */
static void check_hushed_arrival(void)
{
    const UI_ScreenDef hushed = {.owner = OWNER_HUSHED, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                 .name = "hushed", .build = build_side, .text = echo, .type = &UI_SCREEN_NOTICE};
    Test_Check(UI_ScreenRegister(&hushed) == MOTECH_OK, "the hushed screen registers");

    UI_ScreenReset();
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && settle() == MOTECH_OK, "a screen stands");
    forget_cues();
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && UI_ScreenOpen(OWNER_HUSHED) == MOTECH_OK &&
                   settle() == MOTECH_OK,
               "the hushed screen opens over it");
    Test_Check(g_cue_open == 0 && g_cue_close == 0 && g_cue_leave == 0 && g_cue_move == 0, "and nothing sounds");
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_HUSHED) == MOTECH_OK && settle() == MOTECH_OK && g_cue_leave == 1 && g_cue_close == 1 &&
                   g_cue_open == 1,
               "leaving it sounds, and the screen beneath opens with its cue");

    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK, "a second screen stands");
    forget_cues();
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenOpen(OWNER_HUSHED) == MOTECH_OK &&
                   settle() == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_HUSHED,
               "a screen closes and the hushed one takes its place");
    Test_Check(g_cue_open == 0 && g_cue_close == 0 && g_cue_leave == 0, "with no cue for either");

    UI_ScreenReset();
    forget_cues();
    Test_Check(UI_ScreenOpen(OWNER_HUSHED) == MOTECH_OK && settle() == MOTECH_OK && g_cue_open == 0,
               "it opens in silence on an empty layer");
    UI_SceneHush(-1);
    UI_SceneHush(UI_LAYER_COUNT);
    UI_ScreenReset();
}

/**
 * Checks the declarations of the screen types and the nine regions they cut.
 */
static void check_screen_types(void)
{
    const UI_ScreenType *const types[] = {&UI_SCREEN_BOOT,  &UI_SCREEN_BACKDROP, &UI_SCREEN_PROMPT, &UI_SCREEN_MENU,
                                          &UI_SCREEN_PAUSE, &UI_SCREEN_CONSOLE, &UI_SCREEN_DIALOG,   &UI_SCREEN_WIPE,
                                          &UI_SCREEN_NOTICE};
    MoTechRect cells[MOTECH_UI_REGION_COUNT];
    for (size_t i = 0; i < sizeof types / sizeof types[0]; ++i)
        Test_Check(UI_ScreenTypeCheck(types[i]) == MOTECH_OK &&
                       UI_ScreenTypeRegions(types[i], 3840.0f, 2160.0f, cells) == MOTECH_OK,
                   "every screen type passes and cuts its regions");
    Test_Check(UI_ScreenTypeRegions(&UI_SCREEN_CONSOLE, 568.0f, 444.0f, cells) == MOTECH_OK &&
                   cells[MOTECH_UI_REGION_LEFT].w == 200.0f && cells[MOTECH_UI_REGION_RIGHT].w == 52.0f,
               "the console rails scale with the surface");
    UI_ScreenType bad = UI_SCREEN_MENU;
    bad.sounds |= UI_SOUNDS(MENU_ACT_WHOOSH);
    Test_Check(UI_ScreenTypeCheck(&bad) == MOTECH_ERR_INVALID, "a sound that is no act of a screen is refused");
    Test_Check(UI_ScreenTypeMuted(&UI_SCREEN_MENU) == 0u && UI_ScreenTypeMuted(&UI_SCREEN_PAUSE) == (unsigned)MWUI_EVENT_OPEN_SOUND,
               "the pause bay is silent as it opens and sounds as every menu after that");
    bad = UI_SCREEN_MENU;
    bad.slot_count = 0;
    Test_Check(UI_ScreenTypeCheck(&bad) == MOTECH_ERR_INVALID, "a type with no slot is refused");
    Test_Check(UI_ScreenTypeRegions(&UI_SCREEN_MENU, 0.0f, 1.0f, cells) == MOTECH_ERR_INVALID &&
                   UI_ScreenTypeCheck(nullptr) == MOTECH_ERR_INVALID,
               "no surface and no type are refused");
    const UI_ScreenDef untyped = {.owner = OWNER_UNTYPED, .layer = UI_LAYER_MENU, .name = "untyped", .build = build_side,
                                  .text = echo};
    Test_Check(UI_ScreenRegister(&untyped) == MOTECH_ERR_INVALID, "a definition with no screen type is refused");
}

/**
 * Runs the registry checks.
 * @return 0 when every check passes
 */
int main(void)
{
    char why[96];
    const UI_ScreenDef good = {.owner = OWNER_MAIN, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "main",
                               .build = build_main, .text = echo, .type = &UI_SCREEN_MENU};
    Test_Check(UI_ScreenCheck(&good, why, sizeof why) == MOTECH_OK, "a whole definition passes the check");
    UI_ScreenDef bad = good;
    bad.name = "";
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "name"), "no name is refused");
    bad = good;
    bad.backdrop = UI_BACKDROP_COUNT;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "backdrop"),
               "a backdrop out of range is refused");
    bad = good;
    bad.layer = UI_LAYER_COUNT;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "layer"),
               "a layer out of range is refused");
    bad = good;
    bad.build = nullptr;
    Test_Check(UI_ScreenCheck(&bad, nullptr, 0) == MOTECH_ERR_INVALID, "no build callback is refused");
    bad = good;
    bad.text = nullptr;
    Test_Check(UI_ScreenCheck(&bad, why, sizeof why) == MOTECH_ERR_INVALID && strstr(why, "text"),
               "no text callback is refused");
    Test_Check(UI_ScreenCheck(nullptr, why, sizeof why) == MOTECH_ERR_INVALID, "a missing definition is refused");

    Test_Check(UI_ScreenRegister(&bad) == MOTECH_ERR_INVALID, "a registry refuses a definition the check refuses");
    Test_Check(UI_ScreenRegister(&good) == MOTECH_OK, "a definition registers");
    Test_Check(UI_ScreenRegister(&good) == MOTECH_ERR_EXISTS, "a second definition of one owner is refused");
    const UI_ScreenDef side = {.owner = OWNER_SIDE, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_MENU, .name = "side",
                               .build = build_side, .text = echo, .type = &UI_SCREEN_MENU};
    const UI_ScreenDef notice = {.owner = OWNER_NOTICE, .layer = UI_LAYER_NOTICE, .name = "notice", .build = build_side,
                                 .text = echo, .type = &UI_SCREEN_MENU};
    const UI_ScreenDef hud = {.owner = OWNER_HUD, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_HUD, .name = "hud",
                              .build = build_main, .text = echo, .type = &UI_SCREEN_MENU};
    const UI_ScreenDef broken = {.owner = OWNER_BROKEN, .layer = UI_LAYER_MENU, .name = "broken", .build = build_none,
                                 .text = echo, .type = &UI_SCREEN_MENU};
    const UI_ScreenDef bar = {.owner = OWNER_BAR, .layer = UI_LAYER_MENU, .name = "bar", .build = build_bar, .text = echo,
                              .level = half, .type = &UI_SCREEN_MENU};
    Test_Check(UI_ScreenRegister(&side) == MOTECH_OK && UI_ScreenRegister(&notice) == MOTECH_OK &&
                   UI_ScreenRegister(&hud) == MOTECH_OK && UI_ScreenRegister(&broken) == MOTECH_OK &&
                   UI_ScreenRegister(&bar) == MOTECH_OK,
               "the other definitions register");

    Test_Check(UI_ScreenOpen(999) == MOTECH_ERR_NOT_FOUND, "an owner with no definition does not open");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1 && UI_ScreenTop(42) == -1, "no screen is open at the start");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.5f, 0.5f) == MOTECH_ERR_NOT_FOUND && g_actions == 0,
               "input with no screen open is refused and routes nothing");

    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   UI_SceneActive() && g_opened_count == 1 && g_opened_log[0] == OWNER_MAIN,
               "a screen opens, becomes the top of its layer and tells the game");
    Test_Check(UI_ScreenOpen(OWNER_BROKEN) == MOTECH_ERR_CONTRACT && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   g_opened_count == 1,
               "a build that answers no tree fails and the layer keeps its screen");

    /* Pad input reaches G_MenuAction with the owner of the top screen. */
    Test_Check(UI_ScreenInput(MWUI_IN_DOWN, 0, 0.0f, 0.0f) == MOTECH_OK && g_actions == 1 && g_last_owner == OWNER_MAIN &&
                   g_last_action.kind == MWUI_ACT_FOCUS && g_last_action.id == 2,
               "a pad direction routes a focus action to the game");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_action.kind == MWUI_ACT_ACTIVATE &&
                   g_last_action.id == 2,
               "accept routes an activate action");
    Test_Check(UI_ScreenInput(MWUI_IN_BACK, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_action.kind == MWUI_ACT_BACK,
               "back routes a back action");

    /* A pointer press at the centre of a row activates that row. */
    UI_SceneRow rows[8];
    const int row_count = UI_SceneRows(UI_LAYER_MENU, rows, 8);
    Test_Check(row_count == 3, "the main screen solves to its panel and two buttons");
    const int before = g_actions;
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_PRESS, 0, (rows[1].x0 + rows[1].x1) * 0.5f, (rows[1].y0 + rows[1].y1) * 0.5f) ==
                       MOTECH_OK &&
                   g_actions == before + 1 && g_last_action.kind == MWUI_ACT_ACTIVATE && g_last_action.id == 1,
               "a pointer press on a row routes an activate action with that row's id");
    const int quiet = g_actions;
    Test_Check(UI_ScreenInput(MWUI_IN_POINTER_PRESS, 0, 0.001f, 0.001f) == MOTECH_OK && g_actions == quiet,
               "a pointer press on nothing routes nothing");

    /* Refresh keeps the focus, keeps the layer settled and rebuilds the tree without replaying the open sound. */
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU), "the main screen settles before refresh");
    const int focus_before = UI_SceneFocus(UI_LAYER_MENU);
    const int builds_before = g_builds;
    const int open_cues_before = g_cue_open;
    Test_Check(UI_ScreenRefresh(OWNER_MAIN) == MOTECH_OK && g_builds == builds_before + 1 &&
                   UI_SceneFocus(UI_LAYER_MENU) == focus_before && UI_SceneSettled(UI_LAYER_MENU) &&
                   UI_ScreenTick(play_stub) == MOTECH_OK && g_cue_open == open_cues_before,
               "a refresh rebuilds the tree in place, keeps the focus and stays settled");
    Test_Check(UI_ScreenRefresh(OWNER_SIDE) == MOTECH_ERR_NOT_FOUND, "a refresh of a screen that is not open is refused");

    /* A second screen on the same layer covers the first and gives it back on close. */
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_SIDE &&
                   g_last_action.id == 11,
               "a screen opened over another takes the input");
    Test_Check(UI_ScreenOpen(OWNER_NOTICE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_NOTICE) == OWNER_NOTICE &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE && UI_SceneTopLayer() == UI_LAYER_NOTICE,
               "a notice sits on its own layer over the menu");
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_NOTICE,
               "the notice layer takes the input before the menu");
    Test_Check(UI_ScreenClose(OWNER_NOTICE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_NOTICE) == -1 &&
                   !UI_SceneSettled(UI_LAYER_NOTICE),
               "a closed notice leaves the stack at once and its scene plays the closing");
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_NOTICE) && UI_SceneTopLayer() == UI_LAYER_MENU,
               "when the closing ends the notice is gone and the menu has the input");
    Test_Check(g_cue_close >= 1, "the closing played the close sound through the seam");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN &&
                   !UI_SceneSettled(UI_LAYER_MENU),
               "closing the side screen puts the main screen on top of the stack while the closing plays");
    Test_Check(settle() == MOTECH_OK && UI_SceneSettled(UI_LAYER_MENU) &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_MAIN,
               "when the closing ends the main screen shows and takes the input");
    Test_Check(g_cue_open >= 1, "an opening played the open sound through the seam");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_ERR_NOT_FOUND, "a screen that is not open does not close");
    const int opened_once = g_opened_count;
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && g_opened_count == opened_once,
               "opening a screen that is already open does not tell the game twice");
    Test_Check(g_closed_count == 2 && g_closed_log[0] == OWNER_NOTICE && g_closed_log[1] == OWNER_SIDE,
               "the game heard of each close in order");

    /* A refresh of the top screen rebuilds it, also while a screen change is queued, and never rebuilds a screen under it. */
    const int builds_refresh = g_builds;
    Test_Check(UI_ScreenRefresh(OWNER_MAIN) == MOTECH_OK && g_builds == builds_refresh + 1 &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_MAIN,
               "a refresh of a screen queued behind a closing rebuilds it and keeps it on top");
    Test_Check(UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK && UI_ScreenRefresh(OWNER_MAIN) == MOTECH_OK &&
                   g_builds == builds_refresh + 1,
               "a refresh of a screen under the top builds nothing");
    Test_Check(settle() == MOTECH_OK, "a screen opened over another settles");

    /* A screen opened while the one above closes takes the layer back and nothing is shown late. */
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && UI_ScreenOpen(OWNER_SIDE) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE,
               "a screen reopened during its closing is the top again");
    Test_Check(settle() == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == OWNER_SIDE &&
                   UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && g_last_owner == OWNER_SIDE,
               "the reopened screen is not replaced when the old closing would have ended");
    Test_Check(UI_ScreenClose(OWNER_SIDE) == MOTECH_OK && settle() == MOTECH_OK, "the side screen closes again");

    /* A refused cue reaches the caller of the tick. */
    g_cue_refuse = 1;
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK && settle() == MOTECH_ERR_NOT_FOUND,
               "a seam that refuses a cue fails the tick with its status");
    g_cue_refuse = 0;

    /* The HUD layer lies under the menu. */
    Test_Check(UI_ScreenOpen(OWNER_HUD) == MOTECH_OK && UI_ScreenTop(UI_LAYER_HUD) == OWNER_HUD &&
                   UI_SceneTopLayer() == UI_LAYER_MENU,
               "a HUD screen sits under the menu and does not take its input");

    /* A bar, an image and the asset binding. */
    Test_Check(UI_ScreenOpen(OWNER_BAR) == MOTECH_OK, "a screen with a bar and an image opens with no assets bound");
    void *stand_in = why;
    Test_Check(UI_ScreenBind(stand_in, nullptr) == MOTECH_ERR_INVALID &&
                   UI_ScreenBind(nullptr, stand_in) == MOTECH_ERR_INVALID,
               "a half bound asset pair is refused");
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the pair unbinds");

    /* Reset closes everything, newest layer first. */
    const int closed_before = g_closed_count;
    UI_ScreenReset();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1 && UI_ScreenTop(UI_LAYER_HUD) == -1 && !UI_SceneActive() &&
                   g_closed_count == closed_before + 3,
               "a reset closes every open screen and empties every layer");
    Test_Check(UI_ScreenOpen(OWNER_MAIN) == MOTECH_OK, "the registry keeps its definitions across a reset");
    UI_ScreenReset();

    /* The screen change of the cartridge, at every rate, with the cursor cue and the cue of a screen that leaves. */
    Test_Check(TestMatrix_EachRate(check_switch_at_rate, nullptr) == 0, "the switch holds at every matrix rate");
    Test_Check(TestMatrix_EachRate(check_frames_per_second, nullptr) == 0, "every matrix rate builds the cartridge's frames");
    check_move_cue();
    check_leave_cue();
    check_cut();
    check_every_backdrop();
    check_refused_input();
    check_close_over_broken();
    check_boot_is_silent();
    check_pause_opens_in_silence();
    check_hushed_arrival();
    check_screen_types();
    puts("ui_screen: ok");
    return 0;
}
