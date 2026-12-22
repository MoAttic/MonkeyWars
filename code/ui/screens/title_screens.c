/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The title screens as UI_Scene trees: boot and legal, title backdrop, press any button, main menu with its
 *         whoosh, scrolling choice, six choice and paired choices. Each screen builds its tree in its own function.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/* The spacer that centres a column of rows. */
#define TITLE_SPACER {.kind = MWUI_SPACER, .weight = 1.0f}

/** The words of the title screens. Image nodes name pictures, not words, and have no entry. */
static const struct {
    const char *key;
    const char *words;
} words_table[] = {
    {"legal_text", "MonkeyWars is a fan project and is not affiliated with the original rights holders."},
    {"continue", "Continue"},
    {"press_any_button", "Press Any Button"},
    {"press_hidden", " "},
    {"menu_caption", "Main Menu"},
    {"arcade_mode", "Arcade Mode"},
    {"trials", "Enter Trials"},
    {"stats", "Player Stats"},
    {"options", "Options"},
    {"quit_game", "Quit Game"},
    {"choose", "Choose"},
    {"cheats", "Cheats"},
    {"settings", "Settings"},
    {"pak_header", "Controller Pak"},
    {"player_profiles", "Player Profiles"},
    {"game_profiles", "Game Profiles"},
    {"pak_notes", "Pak Notes"},
    {"copy_notes", "Copy Notes"},
    {"delete_notes", "Delete Notes"},
    {"reset_question", "Reset the played levels?"},
    {"reset", "Reset"},
    {"keep", "Keep"},
    {"back", "Back"},
};

/**
 * The words of a text key of the title screens.
 * @param state Unused, the words are constant.
 * @param key Text key of a node.
 * @return The words, or NULL for a key the title screens do not own.
 */
static const char *title_words(void *state, const char *key) {
    (void)state;
    if (!key) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof words_table / sizeof words_table[0]; ++i) {
        if (strcmp(words_table[i].key, key) == 0) {
            return words_table[i].words;
        }
    }
    return NULL;
}

/**
 * The level of a bar. The title screens hold no bar, so every id is zero.
 * @param state Unused.
 * @param id Node id.
 * @return Zero.
 */
static float title_level(void *state, int id) {
    (void)state;
    (void)id;
    return 0.0f;
}

/**
 * Builds the boot and legal tree: the legal notice and one row to continue.
 * @param state Unused.
 * @param focus_id Receives the continue row.
 * @return The root of the tree.
 */
static const MwuiNode *legal_notice(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "legal_text"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_LEGAL_CONTINUE, .text_key = "continue"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = TITLE_ID_LEGAL_CONTINUE;
    return &root;
}

/*
 * Where the 1.0 title puts its art, as shares of the window height (kTitleLayout): the logo ink is 0.355 high and its
 * centre sits 0.435 down, the prompt centre sits 0.855 down. The weights below add up to one, so they are those shares.
 */
#define TITLE_LOGO_TOP 0.2575f
#define TITLE_LOGO_HEIGHT 0.355f
#define TITLE_PROMPT_HEIGHT 0.06f
#define TITLE_LOGO_TO_PROMPT 0.2125f
#define TITLE_PROMPT_BOTTOM 0.115f
#define TITLE_LOGO_BOTTOM 0.3875f
#define TITLE_LOGO_NODE {.kind = MWUI_IMAGE, .text_key = "logo", .weight = TITLE_LOGO_HEIGHT, .fit = MWUI_FIT_CONTAIN}

/**
 * Builds the title backdrop tree: the logo at the place of the 1.0 title. Nothing here takes focus.
 * @param state Unused.
 * @param focus_id Receives zero.
 * @return The root of the tree.
 */
static const MwuiNode *logo_screen(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TOP},
        TITLE_LOGO_NODE,
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_BOTTOM},
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    (void)state;
    *focus_id = TITLE_ID_NONE;
    return &root;
}

/**
 * Builds the press any button tree: the logo and the prompt at the place of the 1.0 title. The prompt blinks: its words
 * show for TITLE_PROMPT_SHOWN_TICKS and blank for TITLE_PROMPT_HIDDEN_TICKS, and the row keeps its id so a press answers
 * in either half.
 * @param state Unused.
 * @param focus_id Receives the prompt row.
 * @return The root of the tree.
 */
static const MwuiNode *prompt_lines(void *state, int *focus_id) {
    static const MwuiNode prompt_row_shown[] = {
        TITLE_SPACER,
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PRESS, .text_key = "press_any_button", .min_w = 136.0f},
        TITLE_SPACER,
    };
    static const MwuiNode prompt_row_hidden[] = {
        TITLE_SPACER,
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PRESS, .text_key = "press_hidden", .min_w = 136.0f},
        TITLE_SPACER,
    };
    static const MwuiNode shown[] = {
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TOP},
        TITLE_LOGO_NODE,
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TO_PROMPT},
        {.kind = MWUI_HBOX, .weight = TITLE_PROMPT_HEIGHT, MWUI_CHILDREN(prompt_row_shown)},
        {.kind = MWUI_SPACER, .weight = TITLE_PROMPT_BOTTOM},
    };
    static const MwuiNode hidden[] = {
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TOP},
        TITLE_LOGO_NODE,
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TO_PROMPT},
        {.kind = MWUI_HBOX, .weight = TITLE_PROMPT_HEIGHT, MWUI_CHILDREN(prompt_row_hidden)},
        {.kind = MWUI_SPACER, .weight = TITLE_PROMPT_BOTTOM},
    };
    static const MwuiNode root_shown = {.kind = MWUI_VBOX, MWUI_CHILDREN(shown)};
    static const MwuiNode root_hidden = {.kind = MWUI_VBOX, MWUI_CHILDREN(hidden)};
    (void)state;
    *focus_id = TITLE_ID_PRESS;
    return TitlePrompt_Shown() ? &root_shown : &root_hidden;
}

/**
 * Builds the main menu tree, or the current whoosh frame while the sweep runs.
 * The sweep is one image a frame, thirteen frames, the last one solid. Each frame covers the whole target with one
 * uniform scale (MWUI_FIT_COVER), so no bar shows at any aspect.
 * @param state Unused.
 * @param focus_id Receives the first row, or zero during the sweep.
 * @return The root of the tree.
 */
static const MwuiNode *menu_layout(void *state, int *focus_id) {
#define WHOOSH_FRAME(name) {.kind = MWUI_IMAGE, .text_key = (name), .weight = 1.0f, .fit = MWUI_FIT_COVER}
    static const MwuiNode sweep[TITLE_WHOOSH_LAST_FRAME + 1] = {
        WHOOSH_FRAME("whoosh_00"), WHOOSH_FRAME("whoosh_01"), WHOOSH_FRAME("whoosh_02"), WHOOSH_FRAME("whoosh_03"),
        WHOOSH_FRAME("whoosh_04"), WHOOSH_FRAME("whoosh_05"), WHOOSH_FRAME("whoosh_06"), WHOOSH_FRAME("whoosh_07"),
        WHOOSH_FRAME("whoosh_08"), WHOOSH_FRAME("whoosh_09"), WHOOSH_FRAME("whoosh_10"), WHOOSH_FRAME("whoosh_11"),
    };
#undef WHOOSH_FRAME
    static MwuiNode cover;
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "menu_caption"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_MAIN_TRIALS, .text_key = "trials"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_MAIN_ARCADE, .text_key = "arcade_mode"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_MAIN_STATS, .text_key = "stats"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_MAIN_OPTIONS, .text_key = "options"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_MAIN_QUIT, .text_key = "quit_game"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    if (TitleWhoosh_Phase() != TITLE_WHOOSH_IDLE) {
        cover = (MwuiNode){.kind = MWUI_VBOX, .children = &sweep[TitleWhoosh_Frame()], .child_count = 1};
        *focus_id = TITLE_ID_NONE;
        return &cover;
    }
    *focus_id = TITLE_ID_MAIN_TRIALS;
    return &root;
}

/**
 * Builds the scrolling choice tree.
 * @param state Unused.
 * @param focus_id Receives the first row.
 * @return The root of the tree.
 */
static const MwuiNode *choose_list(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "choose"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SCROLL_CHEATS, .text_key = "cheats"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SCROLL_SETTINGS, .text_key = "settings"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SCROLL_BACK, .text_key = "back"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = TITLE_ID_SCROLL_CHEATS;
    return &root;
}

/**
 * Builds the six choice tree: five Controller Pak pages and Back.
 * @param state Unused.
 * @param focus_id Receives the first row.
 * @return The root of the tree.
 */
static const MwuiNode *pak_menu(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "pak_header"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST, .text_key = "player_profiles"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 1, .text_key = "game_profiles"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 2, .text_key = "pak_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 3, .text_key = "copy_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 4, .text_key = "delete_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 5, .text_key = "back"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = TITLE_ID_SIX_FIRST;
    return &root;
}

/**
 * Builds the paired choices tree: reset the played levels, or keep them.
 * @param state Unused.
 * @param focus_id Receives the Keep row, the safe answer.
 * @return The root of the tree.
 */
static const MwuiNode *confirm_box(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "reset_question"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PAIR_RESET, .text_key = "reset"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PAIR_KEEP, .text_key = "keep"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = TITLE_ID_PAIR_KEEP;
    return &root;
}

/**
 * Registers one title screen or stops the process: a screen that fails to register is a defect, never skipped.
 * @param def The screen descriptor.
 */
static void title_register(const UI_ScreenDef *def) {
    char why[96] = "";
    int status = UI_ScreenCheck(def, why, sizeof why);
    if (status == MOTECH_OK) {
        status = UI_ScreenRegister(def);
    }
    if (status != MOTECH_OK) {
        fprintf(stderr, "title screen %d (%s) refused: status %d %s\n", def->owner, def->name, status, why);
        abort();
    }
}

/** Registers the title, boot, legal and main menu screens. */
void UI_ScreensTitle(void) {
    static const UI_ScreenDef defs[] = {
        {TITLE_OWNER_BOOT, UI_BACKDROP_BLACK, UI_LAYER_MENU, "Boot and legal", legal_notice, title_words, title_level,
         NULL},
        {TITLE_OWNER_BACKDROP, UI_BACKDROP_TITLE, UI_LAYER_HUD, "Title backdrop", logo_screen, title_words,
         title_level, NULL},
        {TITLE_OWNER_MAIN, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Main menu", menu_layout, title_words, title_level, NULL},
        {TITLE_OWNER_SCROLL, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Scrolling choice", choose_list, title_words,
         title_level, NULL},
        {TITLE_OWNER_PRESS, UI_BACKDROP_TITLE, UI_LAYER_MENU, "Press any button", prompt_lines, title_words,
         title_level, NULL},
        {TITLE_OWNER_SIX, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Six choice", pak_menu, title_words, title_level, NULL},
        {TITLE_OWNER_PAIR, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Paired choices", confirm_box, title_words, title_level,
         NULL},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; ++i) {
        title_register(&defs[i]);
    }
}
