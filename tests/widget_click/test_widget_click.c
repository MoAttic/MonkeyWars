/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A mouse click works on every screen. Every screen the game routes in code/game/src/MENU/ROUTER/ROUTER.c is opened
 * through the real registry (UI_ScreensRegisterAll and UI_ScreenOpen), its tree is solved by the real layout, and a pointer
 * press at the centre of each focusable row must reach G_MenuAction with the owner of the screen and the id of that row. A
 * screen whose own buttons are the whole page (the boot, legal and press any button pages) is clicked with the accept input
 * instead. Only G_MenuAction and the open and close notices are faked, so the click is proved up to the seam of the game. */
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "../../code/sys/sys_cvars.h"
#include "../../code/sys/sys_engine.h"
#include "../../code/ui/ui_screen.h"
#include "motech/engine.h"
#include "test_check.h"

/* The owners ROUTER.c routes, in its order. */
static const int k_owners[] = {
    0,  2,  3,  9,  24, 27, 33,                                  /* title */
    1,  11, 14, 22, 23, 25, 31, 32,                              /* pause */
    4,  6,  13, 28, 20001, 20002, 20005, 20007, 20028, 20029, 20030, 20032, 20033, 20034, /* options */
    5,  20003, 20004, 20013, 20017, 20022, 20023, 20031,         /* players */
    7,  8,  12,                                                  /* select */
    20, 21, 26, 20018, 20027,                                    /* match */
    10, 15, 16, 30, 20020, 20021,                                /* trials */
    17, 18,                                                      /* results */
    19, 29,                                                      /* pak */
};
/* The pages that carry no button of their own: the intro and legal pages and the press any button page. */
static const int k_press_pages[] = {0, 2, 24};

static int g_calls, g_owner, g_kind, g_id;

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
    return MOTECH_OK;
}

/**
 * Stands in for the match setup cue player, since the headless run has no audio device or cue table.
 * @param cue the cue identifier
 * @return MOTECH_OK
 */
int Match_CuePlay(unsigned cue)
{
    (void)cue;
    return MOTECH_OK;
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

/**
 * Clicks every screen.
 * @return 0 when every screen takes its click
 */
int main(void)
{
    const MoTechEngineConfig cfg = {.fixed_hz = 60.0, .fs = motech_fs_posix()};
    MoTechEngine *engine = motech_engine_create(&cfg);
    Test_Check(engine != nullptr, "engine created");
    Sys_EngineBind(engine);
    Test_Check(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "cvars registered");
    UI_ScreensRegisterAll();
    int clicks = 0;
    for (size_t s = 0; s < sizeof k_owners / sizeof k_owners[0]; ++s) {
        const int owner = k_owners[s];
        char what[96];
        (void)snprintf(what, sizeof what, "screen %d is registered and opens", owner);
        Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, what);
        const int layer = layer_of(owner);
        (void)snprintf(what, sizeof what, "screen %d is the top of its layer", owner);
        Test_Check(layer >= 0, what);
        if (is_press_page(owner)) {
            g_calls = 0;
            (void)snprintf(what, sizeof what, "screen %d takes the accept input", owner);
            Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0.5f, 0.5f) == MOTECH_OK, what);
            ++clicks;
        } else {
            UI_SceneRow rows[UI_SCENE_MAX_BOXES];
            const int count = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
            (void)snprintf(what, sizeof what, "screen %d solves", owner);
            Test_Check(count > 0, what);
            int focusable = 0;
            for (int i = 0; i < count; ++i) {
                if (!rows[i].focusable)
                    continue;
                ++focusable;
                g_calls = 0;
                const float x = (rows[i].x0 + rows[i].x1) * 0.5f, y = (rows[i].y0 + rows[i].y1) * 0.5f;
                (void)snprintf(what, sizeof what, "a click on row %d of screen %d reaches the game", rows[i].id, owner);
                Test_Check(UI_ScreenInput(MWUI_IN_POINTER_PRESS, x, y) == MOTECH_OK && g_calls == 1 &&
                               g_owner == owner && g_kind == (int)MWUI_ACT_ACTIVATE && g_id == rows[i].id,
                           what);
                ++clicks;
            }
            (void)snprintf(what, sizeof what, "screen %d has a row to click", owner);
            Test_Check(focusable > 0, what);
        }
        (void)snprintf(what, sizeof what, "screen %d closes", owner);
        Test_Check(UI_ScreenClose(owner) == MOTECH_OK, what);
        /* Settle layers between screens since this test never steps the transition ticker. */
        UI_ScreenReset();
    }
    (void)printf("widget_click: %zu screens, %d clicks\n", sizeof k_owners / sizeof k_owners[0], clicks);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
