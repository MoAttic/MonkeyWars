/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scenario, arena, match options, multiplayer and quickmatch setup screens as UI_Scene trees.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match_ids.h"
#include "ui/ui_screen.h"

static MatchState match_state = {.players = 1};

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void) {
    return &match_state;
}

static const MwuiNode multiplayer_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "match.multiplayer.title"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_QUICKMATCH, .text_key = "match.multiplayer.quickmatch"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_VERSUS, .text_key = "match.multiplayer.versus"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode multiplayer_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(multiplayer_rows)};

static const MwuiNode players_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "match.players.title"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode players_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(players_rows)};

static const MwuiNode quickmatch_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "match.quickmatch.title"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode quickmatch_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(quickmatch_rows)};

static const MwuiNode scenario_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "match.scenario.title"},
    {.kind = MWUI_TABS, .id = MATCH_ROW_CATEGORY, .text_key = "match.scenario.category"},
    {.kind = MWUI_CHOICE, .id = MATCH_ROW_ARENA, .text_key = "match.scenario.arena", .value_key = "match.scenario.arena.value"},
    {.kind = MWUI_VIEWPORT, .weight = 1.0f, .stretch = 1},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_CONFIRM, .text_key = "match.confirm"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode scenario_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(scenario_rows)};

static const MwuiNode options_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "match.options.title"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_START, .text_key = "match.options.start"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode options_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(options_rows)};

/**
 * Builds the multiplayer screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_multiplayer(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_QUICKMATCH;
    return &multiplayer_root;
}

/**
 * Builds the multiplayer player count screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_players(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_PLAYERS_1;
    return &players_root;
}

/**
 * Builds the quickmatch player count screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_quickmatch(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_HUMANS_1;
    return &quickmatch_root;
}

/**
 * Builds the scenario and arena screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_scenario(void *state, int *focus_id) {
    (void)state;
    if (Setup_Prepare() != MOTECH_OK) {
        return nullptr;
    }
    *focus_id = MATCH_ROW_ARENA;
    return &scenario_root;
}

/**
 * Builds the match options screen tree.
 * @param state Unused.
 * @param focus_id Receives the first focused row.
 * @return The tree root.
 */
static const MwuiNode *build_options(void *state, int *focus_id) {
    (void)state;
    *focus_id = MATCH_ROW_START;
    return &options_root;
}

/** One fixed word of a match setup screen. */
typedef struct MatchWord {
    const char *key;
    const char *text;
} MatchWord;

static const MatchWord match_words[] = {
    {"match.back", "Back"},
    {"match.confirm", "Confirm"},
    {"match.multiplayer.title", "Arcade Mode"},
    {"match.multiplayer.versus", "Create Match"},
    {"match.multiplayer.quickmatch", "Quickmatch"},
    {"match.players.title", "Players"},
    {"match.players.row", "Players"},
    {"match.quickmatch.title", "Quickmatch"},
    {"match.quickmatch.humans1", "1 Player"},
    {"match.quickmatch.humans2", "2 Players"},
    {"match.quickmatch.humans3", "3 Players"},
    {"match.quickmatch.humans4", "4 Players"},
    {"match.scenario.title", "Arena"},
    {"match.scenario.arena", "Arena"},
    {"match.options.title", "Match Options"},
    {"match.options.start", "Start"},
};

/**
 * Answers the words of every match setup screen, formatting the live counts into fixed buffers.
 * @param state The MatchState of the screens.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no screen of this slice names.
 */
static const char *match_text(void *state, const char *key) {
    static char players[16];
    static char category[24];
    static char arena[24];
    const MatchState *match = state;

    if (strcmp(key, "match.players.value") == 0) {
        snprintf(players, sizeof players, "%d", match->players);
        return players;
    }
    if (strcmp(key, "match.scenario.category") == 0) {
        snprintf(category, sizeof category, "Cup %d of %d", match->category + 1, match->category_count);
        return category;
    }
    if (strcmp(key, "match.scenario.arena.value") == 0) {
        snprintf(arena, sizeof arena, "%d of %d", match->selection + 1, match->selection_count);
        return arena;
    }
    for (size_t i = 0; i < sizeof match_words / sizeof match_words[0]; i++) {
        if (strcmp(key, match_words[i].key) == 0) {
            return match_words[i].text;
        }
    }
    return nullptr;
}

/**
 * Registers one match setup screen and stops the process on a refusal.
 * @param def Screen descriptor.
 */
static void match_register(const UI_ScreenDef *def) {
    int status = UI_ScreenRegister(def);

    if (status != MOTECH_OK) {
        fprintf(stderr, "match screen %d refused with status %d\n", def->owner, status);
        abort();
    }
}

/** Registers scenario, arena, match options, multiplayer and quickmatch setup screens. */
void UI_ScreensMatch(void) {
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_SCENARIO, .backdrop = UI_BACKDROP_LOADOUT,
                                         .layer = UI_LAYER_MENU, .name = "Scenario and arena setup",
                                         .build = build_scenario, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_OPTIONS, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Match options",
                                         .build = build_options, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_PLAYERS, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer player count",
                                         .build = build_players, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_MULTIPLAYER, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Multiplayer",
                                         .build = build_multiplayer, .text = match_text, .state = &match_state});
    match_register(&(const UI_ScreenDef){.owner = MATCH_SCREEN_QUICKMATCH, .backdrop = UI_BACKDROP_ROCK,
                                         .layer = UI_LAYER_MENU, .name = "Quickmatch player count",
                                         .build = build_quickmatch, .text = match_text, .state = &match_state});
}
