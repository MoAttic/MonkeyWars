/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The trial catalog, trial options, Trials submenu, Trials notice and Badges screens as UI_Scene trees
 * registered into the screen registry. Screen 16 is the cartridge's Badges screen that Player Stats opens: the player
 * the page shows and her KILLS, DEATHS, WINS and MEDALS out of 50, every label a cartridge string.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The most words one screen asks for at once, each formatted into its own buffer. */
constexpr int TRIALS_TEXT_SLOTS = 8;
constexpr int TRIALS_TEXT_SIZE = 64;

/* Level button keys, one per catalog row, in catalog order. */
static const char *const trials_level_keys[TRIALS_LEVEL_COUNT] = {
    "trials.level.0", "trials.level.1", "trials.level.2", "trials.level.3", "trials.level.4", "trials.level.5",
    "trials.level.6", "trials.level.7", "trials.level.8", "trials.level.9", "trials.level.10"};

#define TRIALS_LEVEL_ROW(index) \
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_LEVEL_FIRST + (index), .text_key = "trials.level." #index}

static const MwuiNode catalog_children[] = {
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

/* Trial catalog (10) and trial map (15) wear the asymmetric Machine Console Frame: the rows are the panel in the screen,
 * the two 3D bays are MWUI_VIEWPORT nodes that take the left console's upper and lower openings in this order. */
#define TRIALS_BAYS                                                                                                    \
    {.kind = MWUI_VIEWPORT, .id = TRIALS_ID_VIEW_UPPER, .skin = MWUI_SKIN_FRAME_INSET},                                \
    {                                                                                                                  \
        .kind = MWUI_VIEWPORT, .id = TRIALS_ID_VIEW_LOWER, .skin = MWUI_SKIN_FRAME_INSET                               \
    }

static const MwuiNode catalog_body[] = {
    {.kind = MWUI_PANEL, .weight = 1.0f, .stretch = 1, MWUI_CHILDREN(catalog_children)},
    TRIALS_BAYS,
};
static const MwuiNode catalog_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(catalog_body)};

static const MwuiNode options_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.options.level"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_START, .text_key = "trials.start"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode options_body[] = {
    {.kind = MWUI_PANEL, .weight = 1.0f, .stretch = 1, MWUI_CHILDREN(options_children)},
    TRIALS_BAYS,
};
static const MwuiNode options_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(options_body)};

static const MwuiNode submenu_children[] = {
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_ONE_PLAYER, .text_key = "trials.one"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_TWO_PLAYER, .text_key = "trials.two"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode submenu_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(submenu_children)};

static const MwuiNode notice_children[] = {
    {.kind = MWUI_LABEL, .text_key = "trials.notice.message"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_OK, .text_key = "trials.ok"},
};
static const MwuiNode notice_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(notice_children)};

static const MwuiNode badges_children[] = {
    {.kind = MWUI_CHOICE, .id = BADGES_ID_PLAYER, .text_key = "badges.players", .value_key = "badges.player"},
    {.kind = MWUI_LABEL, .text_key = "badges.kills"},
    {.kind = MWUI_LABEL, .text_key = "badges.deaths"},
    {.kind = MWUI_LABEL, .text_key = "badges.wins"},
    {.kind = MWUI_LABEL, .text_key = "badges.medals"},
    {.kind = MWUI_BUTTON, .id = TRIALS_ID_BACK, .text_key = "trials.back"},
};
static const MwuiNode badges_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(badges_children)};

/**
 * Gives the Badges tree and focuses the player row.
 * @param state Unused.
 * @param focus_id Receives the first focused node id.
 * @return The constant root.
 */
static const MwuiNode *trials_build_badges(void *state, int *focus_id) {
    (void)state;
    *focus_id = BADGES_ID_PLAYER;
    return &badges_root;
}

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

/**
 * Words of one Badges key: the cartridge label with the live count of the player the page shows.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key the Badges page does not own or a count the game refuses.
 */
static const char *badges_text(const char *key) {
    static char ring[TRIALS_TEXT_SLOTS][TRIALS_TEXT_SIZE];
    static int next;
    static const struct {
        const char *key;
        int rom_id;
        int stat;
    } rows[] = {{"badges.kills", ROM_TEXT_KILLS, BADGES_STAT_KILLS},
                {"badges.deaths", ROM_TEXT_DEATHS, BADGES_STAT_DEATHS},
                {"badges.wins", ROM_TEXT_WINS, BADGES_STAT_WINS},
                {"badges.medals", ROM_TEXT_MEDALS, BADGES_STAT_MEDALS}};
    int player = 0;
    if (G_BadgesChoices(&player) != MOTECH_OK) {
        return nullptr;
    }
    if (strcmp(key, "badges.players") == 0) {
        return RomText(ROM_TEXT_PLAYERS_EQ);
    }
    if (strcmp(key, "badges.player") == 0) {
        return trials_format("%d", player + 1);
    }
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        int value = 0;
        if (strcmp(key, rows[i].key) != 0) {
            continue;
        }
        if (G_BadgesStat(player, rows[i].stat, &value) != MOTECH_OK) {
            return nullptr;
        }
        char *slot = ring[next];
        next = (next + 1) % TRIALS_TEXT_SLOTS;
        (void)snprintf(slot, TRIALS_TEXT_SIZE, "%s %d%s", RomText(rows[i].rom_id), value,
                       rows[i].stat == BADGES_STAT_MEDALS ? RomText(ROM_TEXT_OUT_OF_50) : "");
        return slot;
    }
    return nullptr;
}

/** One fixed word of a key. */
typedef struct TrialsWord {
    const char *key;
    int rom_id;
} TrialsWord;

static const TrialsWord trials_fixed[] = {
    {"trials.back", ROM_TEXT_GO_BACK},
    {"trials.start", ROM_TEXT_START_GAME},
    {"trials.ok", ROM_TEXT_GO_BACK},
    {"trials.one", ROM_TEXT_TRIALS_1P},
    {"trials.two", ROM_TEXT_TRIALS_2P},
    {"trials.notice.message", ROM_TEXT_NO_CONTROLLER},
};

/**
 * Words of one key of any trials screen.
 * @param state Unused.
 * @param key Text key of a node.
 * @return The words, or nullptr for a key no trials screen knows, which the scene reports as an error.
 */
static const char *trials_text(void *state, const char *key) {
    (void)state;
    int level = 0;
    if (!key) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof trials_fixed / sizeof trials_fixed[0]; ++i) {
        if (strcmp(key, trials_fixed[i].key) == 0) {
            return RomText(trials_fixed[i].rom_id);
        }
    }
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i) {
        if (strcmp(key, trials_level_keys[i]) == 0) {
            /* Trial catalog (10): the cartridge has no per trial name string, only TRIAL OF [CHARACTER] (105). */
            return trials_format("TRIAL %d", i + 1);
        }
    }
    if (strncmp(key, "badges.", 7) == 0) {
        return badges_text(key);
    }
    if (G_TrialsChoices(&level) != MOTECH_OK) {
        return nullptr;
    }
    /* Trial map (15): the same port word as the catalog row, the cartridge has none. */
    if (strcmp(key, "trials.options.level") == 0) return trials_format("TRIAL %d", level + 1);
    return nullptr;
}

/** The four screens of this slice, registered in owner order. */
static const UI_ScreenDef trials_defs[] = {
    {.owner = TRIALS_OWNER_CATALOG, .backdrop = UI_BACKDROP_CONSOLE, .layer = UI_LAYER_MENU, .name = "Trial catalog",
     .build = trials_build_catalog, .text = trials_text},
    {.owner = TRIALS_OWNER_OPTIONS, .backdrop = UI_BACKDROP_CONSOLE, .layer = UI_LAYER_MENU,
     .name = "Trial map and options", .build = trials_build_options, .text = trials_text},
    {.owner = BADGES_OWNER, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Badges",
     .build = trials_build_badges, .text = trials_text},
    {.owner = TRIALS_OWNER_SUBMENU, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Trials",
     .build = trials_build_submenu, .text = trials_text},
    {.owner = TRIALS_OWNER_NOTICE, .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_NOTICE,
     .name = "Trials input notice", .build = trials_build_notice, .text = trials_text},
};

/**
 * Registers the four trials screens.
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
