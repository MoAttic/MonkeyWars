/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI_Scene trees for screens 17 (match results) and 18 (results model preview).
 *
 * Each screen is a constant MwuiNode tree. The model preview is an MWUI_VIEWPORT box the game renders into, the next game
 * countdown is a label whose words come from the text callback, and every screen holds focusable rows that widget_click
 * can press. No pixel size, inset or design size is written here: the scene supplies the design size and the solved
 * boxes place everything.
 */
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

/** Longest countdown line, in bytes with the terminator. */
enum { RESULTS_COUNTDOWN_CAPACITY = 48 };

static int s_countdown_seconds = -1;
static char s_countdown_text[RESULTS_COUNTDOWN_CAPACITY];

/* Screen 17: the results page. A title, the model preview beside the rows, the countdown under both. */
static const MwuiNode s_results_rows[] = {
    {.kind = MWUI_BUTTON, .id = RESULTS_ROW_NEXT, .text_key = "results.next"},
    {.kind = MWUI_BUTTON, .id = RESULTS_ROW_PAK, .text_key = "results.pak"},
    {.kind = MWUI_BUTTON, .id = RESULTS_ROW_EXIT, .text_key = "results.exit"},
};

static const MwuiNode s_results_body[] = {
    {.kind = MWUI_VIEWPORT, .id = RESULTS_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_VBOX, .weight = 1.0f, MWUI_CHILDREN(s_results_rows)},
};

static const MwuiNode s_results_children[] = {
    {.kind = MWUI_LABEL, .text_key = "results.title"},
    {.kind = MWUI_HBOX, .weight = 1.0f, MWUI_CHILDREN(s_results_body)},
    {.kind = MWUI_LABEL, .text_key = "results.countdown"},
};

static const MwuiNode s_results_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_results_children)};

/* Screen 18: the results model preview. A viewport over a continue row and a back row, with the countdown. */
static const MwuiNode s_preview_rows[] = {
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_CONTINUE, .text_key = "results.continue"},
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_BACK, .text_key = "results.back"},
};

static const MwuiNode s_preview_children[] = {
    {.kind = MWUI_LABEL, .text_key = "results.preview_title"},
    {.kind = MWUI_VIEWPORT, .id = RESULTS_PREVIEW_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_LABEL, .text_key = "results.countdown"},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(s_preview_rows)},
};

static const MwuiNode s_preview_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_preview_children)};

void UI_ResultsCountdownSet(int seconds) {
    s_countdown_seconds = seconds;
}

int UI_ResultsCountdownGet(void) {
    return s_countdown_seconds;
}

/**
 * Builds the results page tree.
 * @param state Unused screen state.
 * @param focus_id Receives the row the focus starts on.
 * @return The constant root of the tree.
 */
static const MwuiNode *results_build(void *state, int *focus_id) {
    (void)state;
    if (focus_id) {
        *focus_id = RESULTS_ROW_NEXT;
    }
    return &s_results_root;
}

/**
 * Builds the results model preview tree.
 * @param state Unused screen state.
 * @param focus_id Receives the row the focus starts on.
 * @return The constant root of the tree.
 */
static const MwuiNode *preview_build(void *state, int *focus_id) {
    (void)state;
    if (focus_id) {
        *focus_id = RESULTS_PREVIEW_ROW_CONTINUE;
    }
    return &s_preview_root;
}

/**
 * Answers the words of a text key of either results screen.
 * @param state Unused screen state.
 * @param key String table key of the node text.
 * @return The words, or NULL for a key this slice does not own.
 */
static const char *results_text(void *state, const char *key) {
    (void)state;
    if (!key) {
        return NULL;
    }
    if (strcmp(key, "results.title") == 0) {
        return "Match Results";
    }
    if (strcmp(key, "results.preview_title") == 0) {
        return "Results Preview";
    }
    if (strcmp(key, "results.next") == 0) {
        return "Next Game";
    }
    if (strcmp(key, "results.pak") == 0) {
        return "Controller Pak";
    }
    if (strcmp(key, "results.exit") == 0) {
        return "Exit";
    }
    if (strcmp(key, "results.continue") == 0) {
        return "Continue";
    }
    if (strcmp(key, "results.back") == 0) {
        return "Back";
    }
    if (strcmp(key, "results.countdown") == 0) {
        if (s_countdown_seconds < 0) {
            return "";
        }
        (void)snprintf(s_countdown_text, sizeof s_countdown_text, "Next game in %d", s_countdown_seconds);
        return s_countdown_text;
    }
    return NULL;
}

/** Registers the match results and results model preview screens. */
void UI_ScreensResults(void) {
    const UI_ScreenDef results = {.owner = RESULTS_OWNER_RESULTS,
                                  .backdrop = UI_BACKDROP_ROCK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results",
                                  .build = results_build,
                                  .text = results_text};
    const UI_ScreenDef preview = {.owner = RESULTS_OWNER_PREVIEW,
                                  .backdrop = UI_BACKDROP_ROCK,
                                  .layer = UI_LAYER_MENU,
                                  .name = "results_preview",
                                  .build = preview_build,
                                  .text = results_text};
    int status = UI_ScreenRegister(&results);
    if (status != MOTECH_OK) {
        fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_RESULTS, status);
    }
    status = UI_ScreenRegister(&preview);
    if (status != MOTECH_OK) {
        fprintf(stderr, "results: screen %d refused: %d\n", RESULTS_OWNER_PREVIEW, status);
    }
}
