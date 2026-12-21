/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes declarative UI menu actions by screen owner ID to the owning slice handler.
 */
#include "PORT/MENU_SEAM.H"

#include "motech/status.h"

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
        return G_MenuOptionsAction(owner, action);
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
    case 30:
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
 * Default hook invoked when a declarative screen opens.
 * @param owner Screen owner identifier.
 */
void G_MenuOpened(int owner) {
    (void)owner;
}

/**
 * Default hook invoked when a declarative screen closes.
 * @param owner Screen owner identifier.
 */
void G_MenuClosed(int owner) {
    (void)owner;
}
