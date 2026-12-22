/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module In-game EXPANSIONS menu (under Options): displays installed additive editions, active mod,
 *         loose override count, native OS file picker to add ROM expansions over the live rock backdrop,
 *         and instant zero-restart VFS/mod hot-swap.
 */
#ifndef UI_SCREENS_EXPANSIONS_SCREEN_H
#define UI_SCREENS_EXPANSIONS_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/status.h"
#include "ui/mwui_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ID registered in screens.h and linked from Options (20001). */
#define EXPANSIONS_SCREEN_OWNER 20035

/** Snapshot of installed packs and mods displayed on the EXPANSIONS screen. */
typedef struct ExpansionsStatus {
    bool has_us_rev1;
    bool has_us;
    bool has_eu;
    bool has_eu_x;
    bool has_de;
    size_t extra_pk3_count;
    size_t override_files;
    char active_mod[64];
    char active_mod_label[96];
    char notice[128];
} ExpansionsStatus;

/** Composition-root hooks driving live ROM addition, mod cycling, and zero-restart VFS reload. */
typedef struct ExpansionsHooks {
    void (*query)(void *ctx, ExpansionsStatus *out);
    /** Opens native OS ROM picker and runs extraction over the live rock backdrop, then hot-reloads VFS. */
    int (*add_rom)(void *ctx);
    /** Cycles active mod (delta = +1 or -1) and hot-reloads VFS immediately in place (zero restart). */
    int (*cycle_mod)(void *ctx, int delta);
    /** Re-scans games/, overrides/, and mods/ and hot-reloads VFS + UI/font/audio caches in place. */
    int (*refresh)(void *ctx);
    void *ctx;
} ExpansionsHooks;

/** Binds the composition-root hooks for the EXPANSIONS screen. */
void Expansions_Bind(const ExpansionsHooks *hooks);

/** Registers the EXPANSIONS screen (owner 20035) in UI_ScreenRegister. */
void UI_ScreensExpansions(void);

/** Handles menu actions routed to owner 20035 from G_MenuAction. */
int Expansions_Action(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
