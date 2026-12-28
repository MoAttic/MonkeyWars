/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes declarative UI menu actions by screen owner ID to the owning slice handler.
 */
#include "PORT/MENU_SEAM.H"
#include "../../FRONTEND/RESULTS/RESULTS_ACTION.h"
#include "MENU/MENU_MODELS.H"

#include <stdint.h>

#include "motech/status.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "sys/sys_thread.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"

/** Screen owner of the main menu, whose opening clears the previous match. */
static constexpr int ROUTER_OWNER_MAIN_MENU = 3;

/** The first owner of a port page. The pages of the cartridge have lower ones. */
static constexpr int ROUTER_PORT_PAGES = 20000;

/**
 * Dispatches an action of a page of the cartridge.
 * @param owner Screen owner identifier below ROUTER_PORT_PAGES.
 * @param action Solved menu action.
 * @return MOTECH_OK on handling or MOTECH_ERR_NOT_FOUND for an unmapped owner.
 */
static int cartridge_action(int owner, const MwuiAction *action) {
    switch (owner) {
    case 0:
    case 2:
    case 3:
    case 9:
    case 24:
    case 27:
    case 33:
        return G_MenuTitleAction(owner, action);
    case 1:
    case 14:
    case 23:
    case 25:
    case 31:
    case 32:
        return G_MenuPauseAction(owner, action);
    case 5:
        return G_MenuPlayersAction(owner, action);
    case 7:
    case 8:
    case 12:
        return G_MenuSelectAction(owner, action);
    case 20:
    case 21:
    case 26:
        return G_MenuMatchAction(owner, action);
    case 10:
    case 15:
    case 16:
        return G_MenuTrialsAction(owner, action);
    case 17:
    case 18:
        return G_MenuResultsAction(owner, action);
    case 19:
    case 29:
        return G_MenuPakAction(owner, action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Dispatches an action of a page of the Trials the cartridge has not.
 * @param owner Screen owner identifier.
 * @param action Solved menu action.
 * @return MOTECH_OK on handling or MOTECH_ERR_NOT_FOUND for another page.
 */
static int trials_port_action(int owner, const MwuiAction *action) {
    static const int pages[] = {20020, 20021, 20045, 20047, 20052, UI_SELECT_OWNER_BAG};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        if (owner == pages[i]) {
            return G_MenuTrialsAction(owner, action);
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Dispatches an action of a port page.
 * @param owner Screen owner identifier from ROUTER_PORT_PAGES.
 * @param action Solved menu action.
 * @return MOTECH_OK on handling or MOTECH_ERR_NOT_FOUND for an unmapped owner.
 */
static int port_action(int owner, const MwuiAction *action) {
    switch (owner) {
    case 20037:
    case 20038:
        return MOTECH_OK; /* the match start and results wipes take every press and answer none */
    case 20001:
    case 20002:
    case 20005:
    case 20028:
    case 20032:
    case OPT_PAGE_CREDITS:
    case OPT_PAGE_N64_RESET:
        return G_MenuOptionsAction(owner, action);
    case EXPANSIONS_SCREEN_OWNER:
        return Expansions_Action(action);
    case 20003:
    case 20013:
    case 20022:
    case 20023:
    case 20024:
        return G_MenuPlayersAction(owner, action);
    case 20018:
    case 20027:
    case 20043:
    case 20048:
    case 20050:
    case 20051:
        return G_MenuMatchAction(owner, action);
    default:
        return trials_port_action(owner, action);
    }
}

/**
 * Dispatches one declarative UI action to the slice that owns screen owner.
 * @param owner Screen owner identifier from screens.h.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK on handling or MOTECH_ERR_NOT_FOUND for an unmapped owner.
 */
int G_MenuAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    return owner < ROUTER_PORT_PAGES ? cartridge_action(owner, action) : port_action(owner, action);
}

/**
 * Tells the scene whether a live match is behind the menu: while a match stands paused, whatever options page is open over the
 * pause, and while the top screen of the menu layer is one of the pause screens, which open only over a running match.
 */
static void router_note_world(void) {
    if (G_MatchPaused()) {
        UI_SceneSetWorld(true);
        return;
    }
    switch (UI_ScreenTop(UI_LAYER_MENU)) {
    case PAUSE_SCREEN_ROOT:
    case PAUSE_SCREEN_MATCH:
    case PAUSE_SCREEN_RULES:
    case PAUSE_SCREEN_QUIT:
    case PAUSE_SCREEN_SKIP:
        UI_SceneSetWorld(true);
        break;
    default:
        UI_SceneSetWorld(false);
        break;
    }
}

/**
 * Default hook invoked when a declarative screen opens.
 * @param owner Screen owner identifier.
 */
void G_MenuOpened(int owner) {
    if (owner == ROUTER_OWNER_MAIN_MENU) {
        G_MenuTitleEnter();
    }
    if (owner == OPT_PAGE_CREDITS) {
        Options_CreditsReset();
    }
    router_note_world();
}

/**
 * Steps every menu slice that runs on time. The game tick calls it once a built cartridge frame.
 * @param seconds Time the engine ticks passed since the frame before.
 */
void G_MenuFrameTick(double seconds) {
    G_MenuTitleTick(seconds);
    G_PauseStartTick(seconds);
    G_ResultsFrameTick(seconds);
    if (UI_ScreenTop(UI_LAYER_MENU) == OPT_PAGE_CREDITS) {
        Options_CreditsTick();
    }
    Menu_StepArenaView();
}

/** Frontend mode flag set by the screens that open and close the frontend. */
static int s_frontend_mode_one;

/**
 * Reports whether any frontend screen is open on the menu layer.
 * @return True while a menu screen is open.
 */
bool G_FrontendActive(void) {
    return UI_ScreenTop(UI_LAYER_MENU) >= 0;
}

/**
 * Reads the frontend mode flag.
 * @return The flag last stored by G_FrontendSetModeOne, 0 before the first store.
 */
int G_FrontendModeOne(void) {
    return s_frontend_mode_one;
}

/**
 * Stores the frontend mode flag.
 * @param flag New flag value.
 */
void G_FrontendSetModeOne(int flag) {
    s_frontend_mode_one = flag;
}

/** Closes every open screen on the menu layer, topmost first. */
void G_FrontendRequestClose(void) {
    int top = UI_ScreenTop(UI_LAYER_MENU);

    while (top >= 0) {
        if (UI_ScreenClose(top) != MOTECH_OK) {
            break;
        }
        top = UI_ScreenTop(UI_LAYER_MENU);
    }
}

/**
 * Default hook invoked when a declarative screen closes.
 * @param owner Screen owner identifier.
 */
void G_MenuClosed(int owner) {
    /* The Options page over the mission tree takes its console off with it. The pause keeps its own until it ends. */
    if (owner == PAUSE_PAGE_OPTIONS && !G_MatchPaused()) {
        ConsoleFrame_Set(nullptr);
    }
    router_note_world();
}
