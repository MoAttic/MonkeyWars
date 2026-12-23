/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes declarative UI menu actions by screen owner ID to the owning slice handler.
 */
#include "PORT/MENU_SEAM.H"
#include "../../FRONTEND/RESULTS/RESULTS_ACTION.h"

#include <stdint.h>

#include "motech/status.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "sys/sys_thread.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/title_state.h"

/** Nanoseconds in a millisecond. */
static constexpr uint64_t ROUTER_NS_PER_MS = 1000000;

/** Monotonic clock reading of the previous menu tick, 0 before the first. */
static uint64_t s_last_tick_ns;

/** Screen owner of the main menu, whose opening clears the previous match. */
static constexpr int ROUTER_OWNER_MAIN_MENU = 3;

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
    case 11:
    case 14:
    case 22:
    case 23:
    case 25:
    case 31:
    case 32:
        return G_MenuPauseAction(owner, action);
    case 4:
    case 6:
    case 13:
    case 28:
    case 20001:
    case 20002:
    case 20005:
    case 20007:
    case 20028:
    case 20029:
    case 20030:
    case 20032:
    case 20033:
    case 20034:
        return G_MenuOptionsAction(owner, action);
    case EXPANSIONS_SCREEN_OWNER:
        return Expansions_Action(action);
    case 5:
    case 20003:
    case 20004:
    case 20013:
    case 20017:
    case 20022:
    case 20023:
    case 20031:
        return G_MenuPlayersAction(owner, action);
    case 7:
    case 8:
    case 12:
        return G_MenuSelectAction(owner, action);
    case 20:
    case 21:
    case 26:
    case 20018:
    case 20027:
        return G_MenuMatchAction(owner, action);
    case 10:
    case 15:
    case 16:
    case 20020:
    case 20021:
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
 * Tells the scene whether a live match is behind the menu. The pause screens open only over a running match, so the
 * match is live exactly while the top screen of the menu layer is one of them.
 */
static void router_note_world(void) {
    switch (UI_ScreenTop(UI_LAYER_MENU)) {
    case PAUSE_SCREEN_ROOT:
    case PAUSE_SCREEN_COMPACT:
    case PAUSE_SCREEN_MATCH:
    case PAUSE_SCREEN_TAB:
    case PAUSE_SCREEN_RULES:
    case PAUSE_SCREEN_START:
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
    router_note_world();
}

/**
 * Steps every menu slice that runs on time. The game tick calls it once a built cartridge frame. The first call steps the
 * timed slices by zero milliseconds, every later call by the monotonic time since the call before.
 */
void G_MenuFrameTick(void) {
    const uint64_t now_ns = Sys_ThreadClock();
    const uint32_t elapsed_ms = s_last_tick_ns == 0 ? 0 : (uint32_t)((now_ns - s_last_tick_ns) / ROUTER_NS_PER_MS);

    s_last_tick_ns = now_ns;
    G_MenuTitleTick();
    (void)G_ResultsCountdownTick(elapsed_ms);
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
    (void)owner;
    router_note_world();
}
