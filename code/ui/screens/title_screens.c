/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The title screens as UI_Scene trees: boot and legal, title backdrop, press any button, main menu with its
 *         whoosh, new game or continue, six choice and paired choices. Each screen builds its tree in its own function.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/* The spacer that centres a column of rows. */
#define TITLE_SPACER {.kind = MWUI_SPACER, .weight = 1.0f}

/** The words of the title screens. Image nodes name pictures, not words, and have no entry. */
static const struct {
    const char *key;
    int rom_id;        /* the cartridge string, or 0 for a port notice the cartridge has no words for */
    const char *words; /* the port notice, only when rom_id is 0 */
} words_table[] = {
    {"legal_text", 0, "MonkeyWars is a fan project and is not affiliated with the original rights holders."},
    {"continue", ROM_TEXT_CONTINUE, nullptr},
    /* Port literal for the press page: the cartridge has no PRESS ANY BUTTON string. */
    {"press_any_button", 0, "PRESS ANY BUTTON"},
    /* Port literal for the main menu arcade row: the cartridge has no ARCADE MODE string. */
    {"arcade_mode", 0, "ARCADE MODE"},
    /* Port literal for the main menu trials row: the cartridge has no ENTER TRIALS string. */
    {"trials", 0, "ENTER TRIALS"},
    /* Port literal for the main menu honors row: the cartridge has no HONORS string. */
    {"honors", 0, "HONORS"},
    {"options", ROM_TEXT_OPTIONS, nullptr},
    {"quit_game", ROM_TEXT_QUIT_GAME, nullptr},
    {"new_game", ROM_TEXT_NEW_GAME, nullptr},
    /* Port literal for the reset prompt: the cartridge has no RESET THE PLAYED LEVELS? string. */
    {"reset_question", 0, "RESET THE PLAYED LEVELS?"},
    /* Port literals for a Trial whose map keeps a run, which the cartridge does not have. */
    {"new_run", 0, "NEW RUN"},
    {"continue_run", 0, "CONTINUE RUN"},
    {"replace_question", 0, "REPLACE THE KEPT RUN?"},
    {"reset", ROM_TEXT_YES, nullptr},
    {"keep", ROM_TEXT_NO, nullptr},
    {"back", ROM_TEXT_GO_BACK, nullptr},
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
            return words_table[i].rom_id ? RomText(words_table[i].rom_id) : words_table[i].words;
        }
    }
    return NULL;
}

/**
 * The level of a node. The title screens hold no bar; the press prompt alone asks for its breathing opacity.
 * @param state Unused.
 * @param id Node id.
 * @return The prompt opacity for TITLE_ID_PRESS, zero for any other id.
 */
static float title_level(void *state, int id) {
    (void)state;
    return id == TITLE_ID_PRESS ? TitlePrompt_Alpha() : 0.0f;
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
        {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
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
 * The logo stands in the middle of the page and the prompt under it, by the weights of title_state.h.
 * Menu pixels display kTitlePixelAspect times as wide as tall (284x222 frame shown at 4:3).
 */
#define TITLE_PIXEL_ASPECT ((4.0f * 222.0f) / (3.0f * 284.0f))
#define TITLE_LOGO_NODE(w) \
    {.kind = MWUI_IMAGE, .text_key = "logo", .weight = (w), .fit = MWUI_FIT_CONTAIN, .pixel_aspect = TITLE_PIXEL_ASPECT}

/**
 * Builds the title backdrop tree: the logo where the press page shows it. Nothing here takes focus.
 * @param state Unused.
 * @param focus_id Receives zero.
 * @return The root of the tree.
 */
static const MwuiNode *logo_screen(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_SPACER, .weight = TITLE_BACKDROP_TOP},
        TITLE_LOGO_NODE(TITLE_BACKDROP_HEIGHT),
        {.kind = MWUI_SPACER, .weight = TITLE_BACKDROP_BOTTOM},
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    (void)state;
    *focus_id = TITLE_ID_NONE;
    return &root;
}

/**
 * Builds the press any button tree: the logo and the borderless floating prompt under it.
 * @param state Unused.
 * @param focus_id Receives the prompt row.
 * @return The root of the tree.
 */
static const MwuiNode *prompt_lines(void *state, int *focus_id) {
    static const MwuiNode prompt_row[] = {
        TITLE_SPACER,
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PRESS, .text_key = "press_any_button", .min_w = TITLE_PROMPT_W,
         .min_h = TITLE_PROMPT_H, .letters = TITLE_PROMPT_LETTERS, .plain = 1},
        TITLE_SPACER,
    };
    static const MwuiNode rows[] = {
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TOP},
        TITLE_LOGO_NODE(TITLE_LOGO_HEIGHT),
        {.kind = MWUI_SPACER, .weight = TITLE_LOGO_TO_PROMPT},
        {.kind = MWUI_HBOX, MWUI_CHILDREN(prompt_row)},
        {.kind = MWUI_SPACER, .weight = TITLE_PROMPT_BOTTOM},
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    (void)state;
    *focus_id = TITLE_ID_PRESS;
    return &root;
}

/* The main menu in design units: a pane of glass 780 by 616 pixels large at 1080 lines, the share of the picture the original
 * gives it, 40 percent of the width and 57 of the height. Its five rows stand 108 pixels apart, in letters 1.18 times larger
 * than those of a page of settings. */
#define MAIN_PANEL_W 173.3f
#define MAIN_ROW_H 22.1f
#define MAIN_PAD_Y 9.2f
#define MAIN_LETTERS 1.18f
#define MAIN_ROW(row, key) {.kind = MWUI_BUTTON, .id = (row), .text_key = (key), .min_h = MAIN_ROW_H, .letters = MAIN_LETTERS}

/**
 * Builds the main menu tree, a pane of scanline glass on the bare rock, or its cover while that is up.
 * @param state Unused.
 * @param focus_id Receives the first row, or zero under the cover.
 * @return The root of the tree.
 */
static const MwuiNode *menu_layout(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        MAIN_ROW(TITLE_ID_MAIN_TRIALS, "trials"),
        MAIN_ROW(TITLE_ID_MAIN_ARCADE, "arcade_mode"),
        MAIN_ROW(TITLE_ID_MAIN_HONORS, "honors"),
        MAIN_ROW(TITLE_ID_MAIN_OPTIONS, "options"),
        MAIN_ROW(TITLE_ID_MAIN_QUIT, "quit_game"),
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, .min_w = MAIN_PANEL_W, .pad_y = MAIN_PAD_Y, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    if (menu_sweep_stage(MENU_COVER_MAIN) != MENU_SWEEP_IDLE) {
        *focus_id = TITLE_ID_NONE;
        return UI_CoverTree(MENU_COVER_MAIN);
    }
    *focus_id = TITLE_ID_MAIN_TRIALS;
    return &root;
}

/**
 * Tells whether the Trial chosen from the list keeps a run on a map, as The Netherscape does.
 * @return True for such a Trial, false for the Trials of the cartridge.
 */
static bool keeps_run(void) {
    return UI_SelectStateGet()->trial.campaign.graph[0] != '\0';
}

/**
 * Builds the page the loaded players of a Trial start from: the two ways to play and, apart from them, GO BACK.
 * @param state Unused.
 * @param focus_id Receives CONTINUE, the row the page opens on.
 * @return The root of the tree.
 */
static const MwuiNode *new_game_choice(void *state, int *focus_id) {
    static MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_GAME},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_CONTINUE},
        {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_BACK, .text_key = "back"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    rows[0].text_key = keeps_run() ? "new_run" : "new_game";
    rows[1].text_key = keeps_run() ? "continue_run" : "continue";
    *focus_id = TITLE_ID_NEW_CONTINUE;
    return &root;
}

/**
 * Builds the paired choices tree: give up the played levels or the kept run, or keep them.
 * @param state Unused.
 * @param focus_id Receives the Keep row, the safe answer.
 * @return The root of the tree.
 */
static const MwuiNode *confirm_box(void *state, int *focus_id) {
    static MwuiNode rows[] = {
        {.kind = MWUI_LABEL},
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
    rows[0].text_key = keeps_run() ? "replace_question" : "reset_question";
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
        (void)fprintf(stderr, "title screen %d (%s) refused: status %d %s\n", def->owner, def->name, status, why);
        abort();
    }
}

/** Registers the title, boot, legal and main menu screens. */
void UI_ScreensTitle(void) {
    static const UI_ScreenDef defs[] = {
        {.owner = TITLE_OWNER_BOOT, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Boot and legal",
         .build = legal_notice, .text = title_words, .level = title_level, .type = &UI_SCREEN_BOOT},
        {.owner = TITLE_OWNER_BACKDROP, .backdrop = UI_BACKDROP_TITLE, .layer = UI_LAYER_HUD, .name = "Title backdrop",
         .build = logo_screen, .text = title_words, .level = title_level, .type = &UI_SCREEN_BACKDROP},
        {.owner = TITLE_OWNER_MAIN, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Main menu",
         .build = menu_layout, .text = title_words, .level = title_level, .type = &UI_SCREEN_MAIN},
        {.owner = TITLE_OWNER_NEW_GAME, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "New game or continue",
         .build = new_game_choice, .text = title_words, .level = title_level, .type = &UI_SCREEN_MENU},
        {.owner = TITLE_OWNER_PRESS, .backdrop = UI_BACKDROP_TITLE, .layer = UI_LAYER_MENU, .name = "Press any button",
         .build = prompt_lines, .text = title_words, .level = title_level, .type = &UI_SCREEN_PROMPT},
        {.owner = TITLE_OWNER_PAIR, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Paired choices",
         .build = confirm_box, .text = title_words, .level = title_level, .type = &UI_SCREEN_DIALOG},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; ++i) {
        title_register(&defs[i]);
    }
}
