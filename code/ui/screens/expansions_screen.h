/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Mods page (under Options): the active mods and packs, and the refresh that loads what was added with no
 *         restart. Nothing is installed or switched here.
 */
#ifndef UI_SCREENS_EXPANSIONS_SCREEN_H
#define UI_SCREENS_EXPANSIONS_SCREEN_H

#include <stddef.h>

#include "motech/status.h"
#include "ui/mwui_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ID registered in screens.h and linked from Options (20001). */
#define EXPANSIONS_SCREEN_OWNER 20035

/** Composition-root hooks of the Mods page. */
typedef struct ExpansionsHooks {
    /** Names the active mod or pack at index from 0, nullptr past the last. */
    const char *(*active)(void *ctx, size_t index);
    /** Scans the roms folder and the packs again and loads what is new, with no restart. */
    void (*refresh)(void *ctx);
    void *ctx;
} ExpansionsHooks;

/** Binds the composition-root hooks for the Mods page. */
void Expansions_Bind(const ExpansionsHooks *hooks);

/** Registers the Mods page (owner 20035) in UI_ScreenRegister. */
void UI_ScreensExpansions(void);

/** Handles menu actions routed to owner 20035 from G_MenuAction. */
int Expansions_Action(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
