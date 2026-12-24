/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scenario, arena, match options, multiplayer and quickmatch setup screens as UI_Scene trees.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "match_ids.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"

static MatchState match_state = {.players = 1};

static int s_overlay_active;
static int s_overlay_tick;
static int s_overlay_winner = -1;
static char s_overlay_name[MATCH_RESULTS_NAME_CAPACITY];

static const MwuiNode *build_results_overlay(void);

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void) {
    return &match_state;
}

static const MwuiNode multiplayer_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_QUICKMATCH, .text_key = "match.multiplayer.quickmatch"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_VERSUS, .text_key = "match.multiplayer.versus"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode multiplayer_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(multiplayer_rows)};

static const MwuiNode players_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_PLAYERS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode players_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(players_rows)};

static const MwuiNode quickmatch_rows[] = {
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_1, .text_key = "match.quickmatch.humans1"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_2, .text_key = "match.quickmatch.humans2"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_3, .text_key = "match.quickmatch.humans3"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_HUMANS_4, .text_key = "match.quickmatch.humans4"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode quickmatch_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(quickmatch_rows)};

static const MwuiNode scenario_rows[] = {
    {.kind = MWUI_TABS, .id = MATCH_ROW_CATEGORY, .text_key = "match.scenario.category"},
    {.kind = MWUI_CHOICE, .id = MATCH_ROW_ARENA, .text_key = "match.scenario.arena", .value_key = "match.scenario.arena.value"},
    {.kind = MWUI_VIEWPORT, .weight = 1.0f, .stretch = 1},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_CONFIRM, .text_key = "match.confirm"},
    {.kind = MWUI_BUTTON, .id = MATCH_ROW_BACK, .text_key = "match.back"},
};
static const MwuiNode scenario_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(scenario_rows)};

static const MwuiNode options_rows[] = {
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
    if (s_overlay_active) {
        *focus_id = MATCH_ROW_RESULTS_QUIT;
        return build_results_overlay();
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
    int rom_id;       /* the cartridge string, or 0 for a port label the cartridge has no words for */
    const char *text; /* the port label, only when rom_id is 0 */
} MatchWord;

static const MatchWord match_words[] = {
    {"match.back", ROM_TEXT_GO_BACK, nullptr},
    /* Port literals below: the cartridge has no Confirm, Create Match, Quickmatch or Arena string. */
    /* Confirm button of the match setup screens. */
    {"match.confirm", 0, "Confirm"},
    /* Create Match row of the multiplayer menu. */
    {"match.multiplayer.versus", 0, "Create Match"},
    /* Quickmatch row of the multiplayer menu. */
    {"match.multiplayer.quickmatch", 0, "Quickmatch"},
    {"match.players.row", ROM_TEXT_PLAYERS_EQ, nullptr},
    {"match.quickmatch.humans1", ROM_TEXT_PLAYER_1, nullptr},
    {"match.quickmatch.humans2", ROM_TEXT_PLAYER_2, nullptr},
    {"match.quickmatch.humans3", ROM_TEXT_PLAYER_3, nullptr},
    {"match.quickmatch.humans4", ROM_TEXT_PLAYER_4, nullptr},
    /* Arena choice row of the scenario screen. */
    {"match.scenario.arena", 0, "Arena"},
    {"match.options.start", ROM_TEXT_START_GAME, nullptr},
    {"match.results.tie", 0, "TIE"},
    {"match.results.quit", ROM_TEXT_QUIT_GAME, nullptr},
};

int Match_BannerAlpha(int tick) {
    if (tick < MATCH_RESULTS_BANNER_FRAME) {
        return 0;
    }
    if (tick <= MATCH_RESULTS_FADE_FRAME) {
        return 255;
    }
    const int alpha = 255 - MATCH_RESULTS_FADE_STEP * (tick - MATCH_RESULTS_FADE_FRAME);
    return alpha > 0 ? alpha : 0;
}

void Match_ResultsOverlayBegin(int winner, const char *name) {
    s_overlay_active = 1;
    s_overlay_tick = 0;
    s_overlay_winner = winner;
    s_overlay_name[0] = '\0';
    if (winner >= 0 && name) {
        snprintf(s_overlay_name, sizeof s_overlay_name, "%s", name);
    }
}

void Match_ResultsOverlayEnd(void) {
    s_overlay_active = 0;
    s_overlay_tick = 0;
    s_overlay_winner = -1;
}

int Match_ResultsOverlayActive(void) {
    return s_overlay_active;
}

int Match_ResultsOverlayStep(void) {
    int steps = 0;

    if (!s_overlay_active) {
        return 0;
    }
    s_overlay_tick++;
    if (s_overlay_winner >= 0 && s_overlay_tick == MATCH_RESULTS_BANNER_FRAME) {
        steps |= MATCH_RESULTS_STEP_VOICE | MATCH_RESULTS_STEP_REFRESH;
    }
    if (s_overlay_winner >= 0 && s_overlay_tick > MATCH_RESULTS_FADE_FRAME && Match_BannerAlpha(s_overlay_tick) == 0 &&
        Match_BannerAlpha(s_overlay_tick - 1) > 0) {
        steps |= MATCH_RESULTS_STEP_REFRESH;
    }
    return steps;
}

int Match_ResultsOverlayBannerAlpha(void) {
    return s_overlay_winner >= 0 ? Match_BannerAlpha(s_overlay_tick) : 0;
}

/**
 * Builds the screen 20 results overlay: four character model panels, the tie label or the winner banner, and QUIT GAME.
 * The banner exists from its first frame until its alpha reaches 0, and the tie label while no winner is set.
 * @return The root of the overlay tree.
 */
static const MwuiNode *build_results_overlay(void) {
    static MwuiNode panels[MATCH_RESULTS_PANELS];
    static MwuiNode children[3];
    static MwuiNode quit_row = {.kind = MWUI_BUTTON, .id = MATCH_ROW_RESULTS_QUIT, .text_key = "match.results.quit"};
    static MwuiNode root;
    int count = 0;

    for (int i = 0; i < MATCH_RESULTS_PANELS; i++) {
        panels[i] = (MwuiNode){.kind = MWUI_VIEWPORT, .id = MATCH_VIEW_RESULTS_1 + i, .weight = 1.0f, .stretch = 1,
                                .alpha = MATCH_RESULTS_PANEL_ALPHA};
    }
    children[count++] = (MwuiNode){.kind = MWUI_HBOX, .weight = 1.0f, MWUI_CHILDREN(panels)};
    if (s_overlay_winner < 0) {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "match.results.tie"};
    } else if (Match_ResultsOverlayBannerAlpha() > 0) {
        children[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "match.results.banner",
                                         .alpha = Match_ResultsOverlayBannerAlpha()};
    }
    children[count++] = quit_row;
    root = (MwuiNode){.kind = MWUI_VBOX, .children = children, .child_count = count};
    return &root;
}

/**
 * Answers the words of every match setup screen, formatting the live counts into fixed buffers.
 * @param state The MatchState of the screens.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no screen of this slice names.
 */
static const char *match_text(void *state, const char *key) {
    static char players[16];
    static char banner[MATCH_RESULTS_NAME_CAPACITY + 16];
    const MatchState *match = state;

    if (strcmp(key, "match.results.banner") == 0) {
        snprintf(banner, sizeof banner, "%s %s", s_overlay_name, RomText(ROM_TEXT_WINS));
        return banner;
    }
    if (strcmp(key, "match.players.value") == 0) {
        snprintf(players, sizeof players, "%d", match->players);
        return players;
    }
    if (strcmp(key, "match.scenario.category") == 0) {
        /* The match type of each category, in category order, by the names the match intro shows. */
        static const char *const types[] = {"BLOOD LUST", "TEAM BLOOD LUST", "FRAG TAG", "CAPTURE THE FLAG"};
        return match->category >= 0 && (size_t)match->category < sizeof types / sizeof types[0] ? types[match->category]
                                                                                                : nullptr;
    }
    if (strcmp(key, "match.scenario.arena.value") == 0) {
        return match->arena;
    }
    for (size_t i = 0; i < sizeof match_words / sizeof match_words[0]; i++) {
        if (strcmp(key, match_words[i].key) == 0) {
            return match_words[i].rom_id ? RomText(match_words[i].rom_id) : match_words[i].text;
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
