/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The trial catalog, trial options, player stats, profile reset, Trials submenu and Trials notice screens as
 * UI_Scene trees registered into the screen registry.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The most words one screen asks for at once, each formatted into its own buffer. */
constexpr int TRIALS_TEXT_SLOTS = 8;
constexpr int TRIALS_TEXT_SIZE = 64;

static const char *const trials_rules_words[TRIALS_RULES_COUNT] = {"Rule Set 1", "Rule Set 2", "Rule Set 3",
                                                                   "Rule Set 4"};

/* Level button keys, one per catalog row, in catalog order. */
static const char *const trials_level_keys[TRIALS_LEVEL_COUNT] = {
    "trials.level.0", "trials.level.1", "trials.level.2", "trials.level.3", "trials.level.4", "trials.level.5",
    "trials.level.6", "trials.level.7", "trials.level.8", "trials.level.9", "trials.level.10"};

#define TRIALS_LEVEL_ROW(index) \
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_LEVEL_FIRST + (index), .text_key = "trials.level." #index}

static const MwuiNode catalog_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.catalog.title"},
    TRIALS_LEVEL_ROW(0),
    TRIALS_LEVEL_ROW(1),
    TRIALS_LEVEL_ROW(2),
    TRIALS_LEVEL_ROW(3),
    TRIALS_LEVEL_ROW(4),
    TRIALS_LEVEL_ROW(5),
    TRIALS_LEVEL_ROW(6),
    TRIALS_LEVEL_ROW(7),
    TRIALS_LEVEL_ROW(8),
    TRIALS_LEVEL_ROW(9),
    TRIALS_LEVEL_ROW(10),
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode catalog_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(catalog_children)};

static const MwuiNode options_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.options.title"},
    {.kind = MWUI_LABEL, .text_key = "trials.options.level"},
    {.kind = MWUI_CHOICE, .id = TRIALS_ID_RULES, .text_key = "trials.rules", .value_key = "trials.rules.value"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_START, .text_key = "trials.start"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode options_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(options_children)};

static const MwuiNode stats_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.stats.title"},
    {.kind = MWUI_TABS, .id = TRIALS_ID_PLAYER, .text_key = "trials.player.value"},
    {.kind = MWUI_LABEL, .text_key = "trials.stats.kills"},
    {.kind = MWUI_LABEL, .text_key = "trials.stats.deaths"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_RESET, .text_key = "trials.reset"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode stats_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(stats_children)};

static const MwuiNode reset_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.reset.title"},
    {.kind = MWUI_LABEL, .text_key = "trials.reset.message"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_YES, .text_key = "trials.yes"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_NO, .text_key = "trials.no"},
};
static const MwuiNode reset_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(reset_children)};

static const MwuiNode submenu_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.submenu.title"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_ONE_PLAYER, .text_key = "trials.one"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_TWO_PLAYER, .text_key = "trials.two"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode submenu_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(submenu_children)};

static const MwuiNode notice_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.notice.title"},
    {.kind = MWUI_LABEL, .text_key = "trials.notice.message"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_OK, .text_key = "trials.ok"},
};
static const MwuiNode notice_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(notice_children)};

/**
 * Gives the catalog tree and focuses the first trial.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_catalog(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_LEVEL_FIRST;
    return &catalog_root;
}

/**
 * Gives the trial options tree and focuses Start.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_options(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_START;
    return &options_root;
}

/**
 * Gives the player stats tree and focuses the player tabs.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_stats(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_PLAYER;
    return &stats_root;
}

/**
 * Gives the profile reset confirmation tree and focuses No, so an accept press resets nothing.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_reset(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_NO;
    return &reset_root;
}

/**
 * Gives the Trials submenu tree and focuses the one player row.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_submenu(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_ONE_PLAYER;
    return &submenu_root;
}

/**
 * Gives the Trials controller notice tree and focuses its only row.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_notice(void *state, int *focus_id) {
    (void)state;
    *focus_id = TRIALS_ID_OK;
    return &notice_root;
}

/**
 * Formats words into the next of a ring of buffers, so one frame can hold several live words.
 * @param format printf format with one integer argument.
 * @param number The integer argument.
 * @return The formatted words, valid for the next TRIALS_TEXT_SLOTS calls.
 */
static const char *trials_format(const char *format, int number) {
    static char ring[TRIALS_TEXT_SLOTS][TRIALS_TEXT_SIZE];
    static int next;
    char *slot = ring[next];
    next = (next + 1) % TRIALS_TEXT_SLOTS;
    (void)snprintf(slot, TRIALS_TEXT_SIZE, format, number);
    return slot;
}

/** One fixed word of a key. */
typedef struct TrialsWord {
    const char *key;
    const char *words;
} TrialsWord;

static const TrialsWord trials_fixed[] = {
    {"trials.back", "Back"},
    {"trials.start", "Start"},
    {"trials.yes", "Yes"},
    {"trials.no", "No"},
    {"trials.ok", "OK"},
    {"trials.one", "One Player Trials"},
    {"trials.two", "Two Player Trials"},
    {"trials.reset", "Reset Profile"},
    {"trials.catalog.title", "Trial Catalog"},
    {"trials.options.title", "Trial Options"},
    {"trials.stats.title", "Player Stats"},
    {"trials.reset.title", "Reset Profile"},
    {"trials.reset.message", "This erases the profile of every player."},
    {"trials.submenu.title", "Trials"},
    {"trials.notice.title", "Controller Needed"},
    {"trials.notice.message", "Two Player Trials need a second controller."},
    {"trials.rules", "Rules"},
};

/**
 * Words of one key of any trials screen.
 * @param state Unused.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no trials screen knows, which the scene reports as an error.
 */
static const char *trials_text(void *state, const char *key) {
    (void)state;
    int rules = 0, level = 0, player = 0;
    if (!key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof trials_fixed / sizeof trials_fixed[0]; ++i) {
        if (strcmp(key, trials_fixed[i].key) == 0) {
            return trials_fixed[i].words;
        }
    }
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        if (strcmp(key, trials_level_keys[i]) == 0) {
            return trials_format("Trial %d", i + 1);
        }
    }
    if (G_TrialsChoices(&rules, &level, &player) != MOTECH_OK) {
        return nullptr;
    }
    if (rules < 0 || rules >= TRIALS_RULES_COUNT) {
        return nullptr;
    }
    if (strcmp(key, "trials.rules.value") == 0) return trials_rules_words[rules];
    if (strcmp(key, "trials.options.level") == 0) return trials_format("Trial %d", level + 1);
    if (strcmp(key, "trials.player.value") == 0) return trials_format("Player %d", player + 1);
    const bool kills = strcmp(key, "trials.stats.kills") == 0;
    if (kills || strcmp(key, "trials.stats.deaths") == 0) {
        int value = 0;
        if (G_TrialsStat(player, kills ? TRIALS_STAT_KILLS : TRIALS_STAT_DEATHS, &value) != MOTECH_OK) {
            return nullptr;
        }
        return trials_format(kills ? "Kills %d" : "Deaths %d", value);
    }
    return nullptr;
}

/** The six screens of this slice, registered in owner order. */
static const UI_ScreenDef trials_defs[] = {
    {.owner = TRIALS_OWNER_CATALOG, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Trial catalog",
     .build = trials_build_catalog, .text = trials_text},
    {.owner = TRIALS_OWNER_OPTIONS, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
     .name = "Trial map and options", .build = trials_build_options, .text = trials_text},
    {.owner = TRIALS_OWNER_STATS, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
     .name = "Player stats and selection", .build = trials_build_stats, .text = trials_text},
    {.owner = TRIALS_OWNER_RESET, .backdrop = UI_BACKDROP_GLASS, .layer = UI_LAYER_NOTICE,
     .name = "Trial reset confirmation", .build = trials_build_reset, .text = trials_text},
    {.owner = TRIALS_OWNER_SUBMENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Trials",
     .build = trials_build_submenu, .text = trials_text},
    {.owner = TRIALS_OWNER_NOTICE, .backdrop = UI_BACKDROP_GLASS, .layer = UI_LAYER_NOTICE,
     .name = "Trials input notice", .build = trials_build_notice, .text = trials_text},
};

/**
 * Registers the six trials screens.
 * @behavior A refused registration is reported to stderr with the screen name and the status, never skipped silently.
 */
void UI_ScreensTrials(void) {
    for (size_t i = 0; i < sizeof trials_defs / sizeof trials_defs[0]; ++i) {
        const int status = UI_ScreenRegister(&trials_defs[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "trials screen %s refused, status %d\n", trials_defs[i].name, status);
        }
    }
}
