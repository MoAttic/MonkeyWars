/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A player who presses anything on the menus. The screens, their router and what each row does are the game's own. */
#include "fuzz.h"
#include "headless_game.h"
#include "motech/status.h"
#include "PORT/MENU_SEAM.H"
#include "ui/screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* The inputs of the menus come first. */
enum { ACTION_WAIT = MWUI_IN_NEXT_PAGE + 1, ACTION_OPEN, ACTION_COUNT };
/* The seat of an input is a number of three buttons. */
enum { SEAT_BUTTONS = 3, SEATS = 1 << SEAT_BUTTONS };

/* The pages an input can start on. The others need a loaded arena, a run or a finished match, and open from these. */
static const int PAGES[] = {3, 5, 20, 21, 20001, 20002, 20003, 20005, 20018, 20022, 20023, 20024, 20028, 20032, 20033};
enum { PAGE_COUNT = sizeof PAGES / sizeof PAGES[0] };

static int s_world;

static void *open_menus(MoTechFuzzBytes *setup) {
    const int page = PAGES[motech_fuzz_byte(setup) % PAGE_COUNT];
    Fuzz_GameOpen();
    if (UI_ScreenOpen(page) != MOTECH_OK) {
        Fuzz_GameClose();
        return nullptr;
    }
    return &s_world;
}

static int play_nothing(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

static void step_menus(void *world, const MoTechFuzzStep *step) {
    (void)world;
    if (step->action < ACTION_WAIT) {
        (void)UI_ScreenInput((MwuiInput)step->action, (int)(step->held % SEATS), step->pointer_x, step->pointer_y);
    } else if (step->action == ACTION_OPEN) {
        (void)UI_ScreenOpen(PAGES[(size_t)(step->pointer_x * (float)(PAGE_COUNT - 1))]);
    }
    (void)UI_ScreenStep(step->seconds, play_nothing);
    G_MenuFrameTick(step->seconds, false);
}

static const char *broken_menus(const void *world) {
    (void)world;
    const int owner = UI_ScreenTop(UI_LAYER_MENU);
    if (owner >= 0 && screen_find(owner) == nullptr) {
        return "every open screen is in the table of screens";
    }
    if (UI_SceneFocus(UI_LAYER_MENU) < 0) {
        return "the cursor stands on a row or on none";
    }
    return nullptr;
}

static void close_menus(void *world) {
    (void)world;
    Fuzz_GameClose();
}

static const MoTechFuzzDriver DRIVER = {.actions = ACTION_COUNT,
                                        .buttons = SEAT_BUTTONS,
                                        .open = open_menus,
                                        .step = step_menus,
                                        .broken = broken_menus,
                                        .close = close_menus};
const MoTechFuzzTarget motech_fuzz_target = {.driver = &DRIVER};
