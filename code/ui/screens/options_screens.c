/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Registers the options screens from their row tables.
 */
#include <stdio.h>
#include <stdlib.h>

#include "ui/screens/console_frame.h"
#include "qcommon/com_opaque.h"
#include "ui/screens/options_rows.h"
#include "ui/ui_screen.h"

/** Value text of every row of every page, kept until the next frame asks again. */
static char s_value_text[32][OPT_MAX_ROWS][OPT_VALUE_BYTES];

/**
 * Builds the node tree of one options screen, on the glass of the console when it opened over a page that has one.
 * @param state The page table.
 * @param focus_id Holds the kept row id, 0 on opening, and receives the row the cursor stands on.
 * @return The root node.
 */
static const MwuiNode *options_build(void *state, int *focus_id) {
    return ConsoleFrame_Wrap(Options_PageBuild(state, focus_id));
}

/**
 * Answers the words of a text key: a row value for a value key, otherwise the key itself.
 * @param state The page table.
 * @param key Text key of a node.
 * @return The words, or nullptr when a row value cannot be read.
 */
static const char *options_text(void *state, const char *key) {
    const OptPage *page = state;
    if (!key)
        return nullptr;
    if (key[0] == 'v' && key[1] >= '0' && key[1] <= '9') {
        char *end = nullptr;
        const long row = strtol(key + 1, &end, 10);
        int slot = (int)(page - Options_PageAt(0));
        if (*end || row >= page->count)
            return nullptr;
        char *text = s_value_text[slot][row];
        if (Options_RowValue(&page->rows[row], text, OPT_VALUE_BYTES) != MOTECH_OK)
            return nullptr;
        return text;
    }
    return key;
}

/**
 * Answers the slider level of a row.
 * @param state The page table.
 * @param id Row node id.
 * @return A level from 0 to 1.
 */
static float options_level(void *state, int id) {
    const OptPage *page = state;
    return id >= 1 && id <= page->count ? Options_RowLevel(&page->rows[id - 1]) : 0.0f;
}

void UI_ScreensOptions(void) {
    for (int i = 0; i < Options_PageCount(); ++i) {
        const OptPage *page = Options_PageAt(i);
        UI_ScreenDef def = {
            .owner = page->owner,
            .backdrop = UI_BACKDROP_ROCK, /* never the paused match */
            .layer = UI_LAYER_MENU,
            .name = page->name,
            .type = &UI_SCREEN_OPTIONS,
            .console_type = &UI_SCREEN_OPTIONS_STEEL,
            .build = options_build,
            .text = options_text,
            .level = options_level,
            .state = Com_Opaque(page),
        };
        if (UI_ScreenRegister(&def) != MOTECH_OK)
            abort();
    }
}
