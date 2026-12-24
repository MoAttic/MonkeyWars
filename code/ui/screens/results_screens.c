/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI_Scene trees for screens 17 (match results) and 18 (results model preview).
 *
 * Screen 17 is the cartridge results page: the level name, the winner model in an MWUI_VIEWPORT box the game renders into,
 * one row per seated player with the rank badge, the name and the kills and deaths, the status line and CONTINUE. The
 * Controller Pak row exists only on the trial path. Opening the page plays the image 103 sweep first: one node a tick,
 * twelve black pictures and a solid black fill.
 * The model preview transform {0.3, 0.009, 3.0, -5.0, -100, -30} and the fill {150, 255} belong to the game side render.
 * No pixel size, inset or design size is written here: the scene supplies the design size and the solved boxes place
 * everything.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"

/** Design units of the winner model box. 4 to 3 is the aspect of the cartridge model preview. */
enum { RESULTS_VIEW_W = 64, RESULTS_VIEW_H = 48 };

/** Rows of the page: heading, model, seats, status, continue and the trial Controller Pak row. */
enum { RESULTS_MAX_CHILDREN = 1 + 1 + RESULTS_MAX_SEATS + 2 + 2, RESULTS_STATS_CAPACITY = 48 };

static ResultsView s_view;
static int s_sweep_active;
static int s_sweep_frame;
static char s_level_text[RESULTS_LEVEL_CAPACITY];
static char s_stats_text[RESULTS_MAX_SEATS][RESULTS_STATS_CAPACITY];

static const char *const s_badge_keys[RESULTS_RANK_COUNT] = {"rank_badge_5F", "rank_badge_60", "rank_badge_61",
                                                             "rank_badge_62", "rank_badge_63"};
static const char *const s_name_keys[RESULTS_MAX_SEATS] = {"results.name.0", "results.name.1", "results.name.2",
                                                           "results.name.3"};
static const char *const s_stats_keys[RESULTS_MAX_SEATS] = {"results.stats.0", "results.stats.1", "results.stats.2",
                                                            "results.stats.3"};

/**
 * Names the badge frame of a rank.
 * @param rank A rank from 0 to RESULTS_RANK_COUNT - 1.
 * @return The frame from RESULTS_BADGE_FIRST to RESULTS_BADGE_LAST, or -1 for a rank outside the range.
 */
int Results_BadgeFrame(int rank) {
    if (rank < 0 || rank >= RESULTS_RANK_COUNT) {
        return -1;
    }
    return RESULTS_BADGE_FIRST + rank;
}

void ResultsSweep_Start(void) {
    s_sweep_active = 1;
    s_sweep_frame = 0;
}

void ResultsSweep_Reset(void) {
    s_sweep_active = 0;
    s_sweep_frame = 0;
}

int ResultsSweep_Step(void) {
    if (!s_sweep_active) {
        return 0;
    }
    if (++s_sweep_frame >= RESULTS_SWEEP_FRAMES) {
        ResultsSweep_Reset();
        return 0;
    }
    return 1;
}

int ResultsSweep_Active(void) {
    return s_sweep_active;
}

int ResultsSweep_Frame(void) {
    return s_sweep_frame;
}

/* Screen 18: the results model preview. A viewport over the save line, a continue row and a back row. */
static const MwuiNode s_preview_rows[] = {
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_CONTINUE, .text_key = "results.continue"},
    {.kind = MWUI_BUTTON, .id = RESULTS_PREVIEW_ROW_BACK, .text_key = "results.back"},
};

static const MwuiNode s_preview_children[] = {
    {.kind = MWUI_VIEWPORT, .id = RESULTS_PREVIEW_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(s_preview_rows)},
};

static const MwuiNode s_preview_saved_children[] = {
    {.kind = MWUI_VIEWPORT, .id = RESULTS_PREVIEW_VIEW_MODEL, .weight = 1.0f},
    {.kind = MWUI_LABEL, .text_key = "results.save", .alpha = RESULTS_ALPHA_STATUS},
    {.kind = MWUI_VBOX, MWUI_CHILDREN(s_preview_rows)},
};

static const MwuiNode s_preview_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_preview_children)};
static const MwuiNode s_preview_saved_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(s_preview_saved_children)};

/**
 * Builds the sweep tree: the current frame of the image 103 sweep over the whole target with one uniform scale, in black
 * through its own alpha, or the solid black last frame.
 * @return The constant cover root.
 */
static const MwuiNode *results_sweep_tree(void) {
#define SWEEP_FRAME(name) \
    {.kind = MWUI_IMAGE, .text_key = (name), .weight = 1.0f, .fit = MWUI_FIT_COVER, .silhouette = 1}
    static const MwuiNode sweep[RESULTS_SWEEP_FRAMES] = {
        SWEEP_FRAME("whoosh_00"), SWEEP_FRAME("whoosh_01"), SWEEP_FRAME("whoosh_02"), SWEEP_FRAME("whoosh_03"),
        SWEEP_FRAME("whoosh_04"), SWEEP_FRAME("whoosh_05"), SWEEP_FRAME("whoosh_06"), SWEEP_FRAME("whoosh_07"),
        SWEEP_FRAME("whoosh_08"), SWEEP_FRAME("whoosh_09"), SWEEP_FRAME("whoosh_10"), SWEEP_FRAME("whoosh_11"),
        {.kind = MWUI_FILL, .weight = 1.0f},
    };
#undef SWEEP_FRAME
    static MwuiNode cover;
    cover = (MwuiNode){.kind = MWUI_VBOX, .children = &sweep[s_sweep_frame], .child_count = 1};
    return &cover;
}

/**
 * Builds the results page tree from the game snapshot, or the sweep while it runs.
 * @param state Unused screen state.
 * @param focus_id Receives the row the focus starts on, or 0 during the sweep.
 * @return The root of the tree, or nullptr for a snapshot the page cannot show.
 */
static const MwuiNode *results_build(void *state, int *focus_id) {
    static MwuiNode seat_cells[RESULTS_MAX_SEATS][3];
    static MwuiNode seat_rows[RESULTS_MAX_SEATS];
    static MwuiNode view_cells[3];
    static MwuiNode buttons[2];
    static MwuiNode children[RESULTS_MAX_CHILDREN];
    static MwuiNode root;
    int count = 0;

    (void)state;
    if (!focus_id) {
        return nullptr;
    }
    if (s_sweep_active) {
        *focus_id = 0;
        return results_sweep_tree();
    }
    G_ResultsSnapshot(&s_view);
    if (s_view.seats < 1 || s_view.seats > RESULTS_MAX_SEATS) {
        fprintf(stderr, "results: %d seats\n", s_view.seats);
        return nullptr;
    }
    children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "results.level"};
    view_cells[0] = (MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f};
    view_cells[1] = (MwuiNode){.kind = MWUI_VIEWPORT, .id = RESULTS_VIEW_MODEL, .min_w = RESULTS_VIEW_W, .min_h = RESULTS_VIEW_H};
    view_cells[2] = (MwuiNode){.kind = MWUI_SPACER, .weight = 1.0f};
    children[count++] = (MwuiNode){.kind = MWUI_HBOX, MWUI_CHILDREN(view_cells)};
    for (int i = 0; i < s_view.seats; i++) {
        const int rank = s_view.seat[i].rank;
        if (rank != RESULTS_RANK_NONE && Results_BadgeFrame(rank) < 0) {
            fprintf(stderr, "results: seat %d rank %d\n", i, rank);
            return nullptr;
        }
        seat_cells[i][0] = rank == RESULTS_RANK_NONE ? (MwuiNode){.kind = MWUI_SPACER, .min_w = 12.0f}
                                                      : (MwuiNode){.kind = MWUI_IMAGE, .text_key = s_badge_keys[rank], .min_w = 12.0f,
                                                                   .fit = MWUI_FIT_CONTAIN, .alpha = RESULTS_ALPHA_BADGE};
        seat_cells[i][1] = (MwuiNode){.kind = MWUI_LABEL, .text_key = s_name_keys[i], .weight = 1.0f};
        seat_cells[i][2] = (MwuiNode){.kind = MWUI_LABEL, .text_key = s_stats_keys[i]};
        seat_rows[i] = (MwuiNode){.kind = MWUI_HBOX, MWUI_CHILDREN(seat_cells[i])};
        children[count++] = seat_rows[i];
    }
    if (s_view.status[0] != '\0') {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "results.status", .alpha = RESULTS_ALPHA_STATUS};
    }
    if (s_view.save[0] != '\0') {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "results.save", .alpha = RESULTS_ALPHA_STATUS};
    }
    int button_count = 0;
    buttons[button_count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = RESULTS_ROW_CONTINUE, .text_key = "results.continue"};
    if (s_view.trial) {
        buttons[button_count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = RESULTS_ROW_PAK, .text_key = "results.pak"};
    }
    for (int i = 0; i < button_count; i++) {
        children[count++] = buttons[i];
    }
    root = (MwuiNode){.kind = MWUI_PANEL, .children = children, .child_count = count};
    *focus_id = RESULTS_ROW_CONTINUE;
    return &root;
}

/**
 * Builds the results model preview tree.
 * @param state Unused screen state.
 * @param focus_id Receives the row the focus starts on.
 * @return The constant root of the tree, with the save line when a player of a card took part.
 */
static const MwuiNode *preview_build(void *state, int *focus_id) {
    (void)state;
    if (focus_id) {
        *focus_id = RESULTS_PREVIEW_ROW_CONTINUE;
    }
    G_ResultsSnapshot(&s_view);
    return s_view.save[0] != '\0' ? &s_preview_saved_root : &s_preview_root;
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
        return nullptr;
    }
    if (strcmp(key, "results.pak") == 0) {
        return RomText(ROM_TEXT_CONTROLLER_PAK);
    }
    if (strcmp(key, "results.continue") == 0) {
        return RomText(ROM_TEXT_CONTINUE);
    }
    if (strcmp(key, "results.back") == 0) {
        return RomText(ROM_TEXT_GO_BACK);
    }
    if (strcmp(key, "results.level") == 0) {
        size_t i = 0;
        for (; s_view.level[i] != '\0' && i + 1 < sizeof s_level_text; i++) {
            s_level_text[i] = (char)toupper((unsigned char)s_view.level[i]);
        }
        s_level_text[i] = '\0';
        return s_level_text;
    }
    if (strcmp(key, "results.status") == 0) {
        return s_view.status;
    }
    /* A port word: the cartridge says how a save went on its Controller Pak page only. */
    if (strcmp(key, "results.save") == 0) {
        return s_view.save;
    }
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        if (strcmp(key, s_name_keys[i]) == 0) {
            return s_view.seat[i].name;
        }
        if (strcmp(key, s_stats_keys[i]) == 0) {
            (void)snprintf(s_stats_text[i], sizeof s_stats_text[i], "%s %d  %s %d", RomText(ROM_TEXT_KILLS),
                           s_view.seat[i].kills, RomText(ROM_TEXT_DEATHS), s_view.seat[i].deaths);
            return s_stats_text[i];
        }
    }
    return nullptr;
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
