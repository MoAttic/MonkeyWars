/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Closes the top menu screen and opens another declarative screen by owner id.
 */
#ifndef PORT_SCREEN_SWITCH_H
#define PORT_SCREEN_SWITCH_H

#include <stdio.h>
#include <stdlib.h>

#include "motech/status.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/**
 * Takes down the menu screen on top and opens the screen of the given owner.
 * @param owner Owner id of the screen to open.
 * @behavior A refused close or open is reported to stderr and stops the run.
 */
static inline void G_ScreenSwitch(int owner) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    if (top >= 0) {
        const int closed = UI_ScreenClose(top);
        if (closed != MOTECH_OK) {
            (void)fprintf(stderr, "screen switch: closing screen %d refused, status %d\n", top, closed);
            abort();
        }
    }
    if (owner == 2) {
        const int hud = UI_ScreenTop(UI_LAYER_HUD);
        if (hud >= 0) {
            const int closed = UI_ScreenClose(hud);
            if (closed != MOTECH_OK) {
                (void)fprintf(stderr, "screen switch: closing hud screen %d refused, status %d\n", hud, closed);
                abort();
            }
        }
        return;
    }
    const int opened = UI_ScreenOpen(owner);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "screen switch: opening screen %d refused, status %d\n", owner, opened);
        abort();
    }
}

#endif
