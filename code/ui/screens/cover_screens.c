/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The covers. See cover_screens.h.
 */
#include "ui/screens/cover_screens.h"

#include <stdio.h>
#include <stdlib.h>

#include "motech/status.h"
#include "ui/ui_screen.h"

const MwuiNode *UI_CoverTree(MenuCover cover) {
#define COVER_SWEEP(name) [(name)] = {.kind = MWUI_FILL, .weight = 1.0f, .sweep = (name) + 1}
#define COVER_ROOT(name) [(name)] = {.kind = MWUI_VBOX, .children = &sweeps[(name)], .child_count = 1}
    static const MwuiNode sweeps[MENU_COVERS] = {COVER_SWEEP(MENU_COVER_MAIN), COVER_SWEEP(MENU_COVER_MATCH),
                                                 COVER_SWEEP(MENU_COVER_RESULTS), COVER_SWEEP(MENU_COVER_BOOT)};
    static const MwuiNode roots[MENU_COVERS] = {COVER_ROOT(MENU_COVER_MAIN), COVER_ROOT(MENU_COVER_MATCH),
                                                COVER_ROOT(MENU_COVER_RESULTS), COVER_ROOT(MENU_COVER_BOOT)};
#undef COVER_SWEEP
#undef COVER_ROOT
    return &roots[cover];
}

/** What each cover screen stands for. */
static const MenuCover k_match = MENU_COVER_MATCH, k_results = MENU_COVER_RESULTS, k_boot = MENU_COVER_BOOT;

/**
 * Builds a cover screen.
 * @param state The MenuCover of the screen.
 * @param focus_id Receives no row: a cover takes every press and answers none.
 * @return The root of the tree.
 */
static const MwuiNode *cover_build(void *state, int *focus_id) {
    const MenuCover *cover = state;
    *focus_id = 0;
    return UI_CoverTree(*cover);
}

/**
 * Answers a text key.
 * @param state Unused.
 * @param key Unused, a cover has no words.
 * @return nullptr.
 */
static const char *cover_words(void *state, const char *key) {
    (void)state;
    (void)key;
    return nullptr;
}

void UI_ScreensCovers(void) {
    static const struct {
        int owner;
        const char *name;
        const MenuCover *cover;
    } covers[] = {{COVER_OWNER_MATCH, "Match start wipe", &k_match},
                  {COVER_OWNER_RESULTS, "Match results wipe", &k_results},
                  {COVER_OWNER_BOOT, "Unpack hold wipe", &k_boot}};
    for (size_t i = 0; i < sizeof covers / sizeof covers[0]; ++i) {
        const UI_ScreenDef def = {.owner = covers[i].owner,
                                  .backdrop = UI_BACKDROP_CLEAR,
                                  .layer = UI_LAYER_COVER,
                                  .name = covers[i].name,
                                  .build = cover_build,
                                  .text = cover_words,
                                  .state = (void *)covers[i].cover,
                                  .type = &UI_SCREEN_COVER};
        const int status = UI_ScreenRegister(&def);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "cover screen %d refused: status %d\n", def.owner, status);
            abort();
        }
    }
}
