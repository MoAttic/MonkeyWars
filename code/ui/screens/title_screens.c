/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The title screens as UI_Scene trees: boot and legal, title backdrop, press any button, main menu with its
 *         whoosh, new game or continue, six choice and paired choices. Each screen builds its tree in its own function.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/rom_text.h"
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
    {"arcade_mode", ROM_TEXT_MULTIPLAYER, nullptr},
    /* Port literal for the main menu trials row: the cartridge has no ENTER TRIALS string. */
    {"trials", 0, "ENTER TRIALS"},
    {"stats", ROM_TEXT_PLAYER_STATS, nullptr},
    {"options", ROM_TEXT_OPTIONS, nullptr},
    {"quit_game", ROM_TEXT_QUIT_GAME, nullptr},
    {"new_game", ROM_TEXT_NEW_GAME, nullptr},
    {"player_profiles", ROM_TEXT_CREATE_PLAYERS, nullptr},
    {"game_profiles", ROM_TEXT_LOAD_PLAYERS, nullptr},
    {"pak_notes", ROM_TEXT_MANAGE_PAK, nullptr},
    {"copy_notes", ROM_TEXT_COPY_PLAYERS, nullptr},
    {"delete_notes", ROM_TEXT_DELETE_PLAYERS, nullptr},
    /* Port literal for the reset prompt: the cartridge has no RESET THE PLAYED LEVELS? string. */
    {"reset_question", 0, "RESET THE PLAYED LEVELS?"},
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
 * Title layout weights of the original title page (logo height ~0.38 with centre 0.435, prompt centre 0.855),
 * compensating for the theme row_h (15) and gap (2) inside VBOX on the 240-row design grid.
 * Menu pixels display kTitlePixelAspect times as wide as tall (284x222 frame shown at 4:3).
 */
#define TITLE_PIXEL_ASPECT ((4.0f * 222.0f) / (3.0f * 284.0f))
#define TITLE_LOGO_TOP 0.281f
#define TITLE_LOGO_HEIGHT 0.377f
#define TITLE_LOGO_TO_PROMPT 0.217f
#define TITLE_PROMPT_BOTTOM 0.125f
#define TITLE_BACKDROP_TOP 0.257f
#define TITLE_BACKDROP_HEIGHT 0.345f
#define TITLE_BACKDROP_BOTTOM 0.398f
#define TITLE_LOGO_NODE(w) \
    {.kind = MWUI_IMAGE, .text_key = "logo", .weight = (w), .fit = MWUI_FIT_CONTAIN, .pixel_aspect = TITLE_PIXEL_ASPECT}

/**
 * Builds the title backdrop tree: the logo at the place of the original title. Nothing here takes focus.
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
 * Builds the press any button tree: the logo and borderless floating prompt at the place of the original title.
 * @param state Unused.
 * @param focus_id Receives the prompt row.
 * @return The root of the tree.
 */
static const MwuiNode *prompt_lines(void *state, int *focus_id) {
    static const MwuiNode prompt_row[] = {
        TITLE_SPACER,
        {.kind = MWUI_BUTTON, .id = TITLE_ID_PRESS, .text_key = "press_any_button", .min_w = 136.0f, .min_h = 8.5f,
         .plain = 1},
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

/**
 * Gives one picture of the whoosh sweep. The sweep is one node a picture, thirteen: twelve pictures drawn in black
 * through their own alpha, then a solid black fill. Each picture covers the whole target with one uniform scale
 * (MWUI_FIT_COVER), so no bar shows at any aspect.
 * @param cover Receives a tree that holds the frame alone.
 * @param frame The sweep picture, 0 to MENU_SWEEP_SOLID.
 * @return The cover, or nullptr for a frame outside the sweep.
 */
static const MwuiNode *sweep_cover(MwuiNode *cover, int frame) {
#define WHOOSH_FRAME(name) \
    {.kind = MWUI_IMAGE, .text_key = (name), .weight = 1.0f, .fit = MWUI_FIT_COVER, .silhouette = 1}
    static const MwuiNode sweep[MENU_SWEEP_SOLID + 1] = {
        WHOOSH_FRAME("whoosh_00"), WHOOSH_FRAME("whoosh_01"), WHOOSH_FRAME("whoosh_02"), WHOOSH_FRAME("whoosh_03"),
        WHOOSH_FRAME("whoosh_04"), WHOOSH_FRAME("whoosh_05"), WHOOSH_FRAME("whoosh_06"), WHOOSH_FRAME("whoosh_07"),
        WHOOSH_FRAME("whoosh_08"), WHOOSH_FRAME("whoosh_09"), WHOOSH_FRAME("whoosh_10"), WHOOSH_FRAME("whoosh_11"),
        {.kind = MWUI_FILL, .weight = 1.0f},
    };
#undef WHOOSH_FRAME
    if (frame < 0 || frame > MENU_SWEEP_SOLID) {
        (void)fprintf(stderr, "title: sweep frame %d\n", frame);
        return nullptr;
    }
    *cover = (MwuiNode){.kind = MWUI_VBOX, .children = &sweep[frame], .child_count = 1};
    return cover;
}

/**
 * Builds the wipe over the match start notice: the current frame of the sweep and nothing else.
 * @param state Unused.
 * @param focus_id Receives zero.
 * @return The root of the tree.
 */
static const MwuiNode *match_wipe(void *state, int *focus_id) {
    static MwuiNode cover;
    (void)state;
    *focus_id = TITLE_ID_NONE;
    return sweep_cover(&cover, MatchWipe_Picture());
}

/**
 * Builds the sweep over the held loading bar: the current frame of the sweep and nothing else.
 * @param state Unused.
 * @param focus_id Receives zero.
 * @return The root of the tree.
 */
static const MwuiNode *unpack_wipe(void *state, int *focus_id) {
    static MwuiNode cover;
    (void)state;
    *focus_id = TITLE_ID_NONE;
    return sweep_cover(&cover, TitleWhoosh_Picture());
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
 * Builds the main menu tree, a pane of scanline glass on the bare rock, or the current whoosh frame while the sweep runs.
 * @param state Unused.
 * @param focus_id Receives the first row, or zero during the sweep.
 * @return The root of the tree.
 */
static const MwuiNode *menu_layout(void *state, int *focus_id) {
    static MwuiNode cover;
    static const MwuiNode rows[] = {
        MAIN_ROW(TITLE_ID_MAIN_TRIALS, "trials"),
        MAIN_ROW(TITLE_ID_MAIN_ARCADE, "arcade_mode"),
        MAIN_ROW(TITLE_ID_MAIN_STATS, "stats"),
        MAIN_ROW(TITLE_ID_MAIN_OPTIONS, "options"),
        MAIN_ROW(TITLE_ID_MAIN_QUIT, "quit_game"),
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, .min_w = MAIN_PANEL_W, .pad_y = MAIN_PAD_Y, .glass_kind = MENU_GLASS_MAIN, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    if (TitleWhoosh_Phase() != TITLE_WHOOSH_IDLE) {
        *focus_id = TITLE_ID_NONE;
        return sweep_cover(&cover, TitleWhoosh_Picture());
    }
    *focus_id = TITLE_ID_MAIN_TRIALS;
    return &root;
}

/** The room above GO BACK on the new game page in design units: 9 rows of the menu grid between it and CONTINUE. */
#define NEW_GAME_GAP_H (9.0f * 240.0f / 222.0f)

/**
 * Builds the page a loaded player of the trials starts from: NEW GAME, CONTINUE and, apart from them, GO BACK.
 * @param state Unused.
 * @param focus_id Receives CONTINUE, the row the page opens on.
 * @return The root of the tree.
 */
static const MwuiNode *new_game_choice(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_GAME, .text_key = "new_game"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_CONTINUE, .text_key = "continue"},
        {.kind = MWUI_SPACER, .min_h = NEW_GAME_GAP_H},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_NEW_BACK, .text_key = "back"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)},
        TITLE_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = TITLE_ID_NEW_CONTINUE;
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
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST, .text_key = "player_profiles"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 1, .text_key = "game_profiles"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 2, .text_key = "pak_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 3, .text_key = "copy_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 4, .text_key = "delete_notes"},
        {.kind = MWUI_BUTTON, .id = TITLE_ID_SIX_FIRST + 5, .text_key = "back"},
    };
    static const MwuiNode column[] = {
        TITLE_SPACER,
        {.kind = MWUI_PANEL, .glass_kind = MENU_GLASS_CALM, MWUI_CHILDREN(rows)},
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
        (void)fprintf(stderr, "title screen %d (%s) refused: status %d %s\n", def->owner, def->name, status, why);
        abort();
    }
}

/** Registers the title, boot, legal and main menu screens. */
void UI_ScreensTitle(void) {
    static const UI_ScreenDef defs[] = {
        {TITLE_OWNER_BOOT, UI_BACKDROP_BLACK, UI_LAYER_MENU, "Boot and legal", legal_notice, title_words, title_level,
         NULL, NULL, &UI_SCREEN_BOOT},
        {TITLE_OWNER_BACKDROP, UI_BACKDROP_TITLE, UI_LAYER_HUD, "Title backdrop", logo_screen, title_words,
         title_level, NULL, NULL, &UI_SCREEN_BACKDROP},
        {TITLE_OWNER_MAIN, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Main menu", menu_layout, title_words, title_level, NULL, NULL, &UI_SCREEN_MENU},
        {TITLE_OWNER_NEW_GAME, UI_BACKDROP_ROCK, UI_LAYER_MENU, "New game or continue", new_game_choice, title_words,
         title_level, NULL, NULL, &UI_SCREEN_MENU},
        {TITLE_OWNER_PRESS, UI_BACKDROP_TITLE, UI_LAYER_MENU, "Press any button", prompt_lines, title_words,
         title_level, NULL, NULL, &UI_SCREEN_PROMPT},
        {TITLE_OWNER_SIX, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Six choice", pak_menu, title_words, title_level, NULL, NULL, &UI_SCREEN_MENU},
        {TITLE_OWNER_PAIR, UI_BACKDROP_ROCK, UI_LAYER_MENU, "Paired choices", confirm_box, title_words, title_level,
         NULL, NULL, &UI_SCREEN_DIALOG},
        {TITLE_OWNER_MATCH_WIPE, UI_BACKDROP_CLEAR, UI_LAYER_COVER, "Match start wipe", match_wipe, title_words,
         title_level, NULL, NULL, &UI_SCREEN_WIPE},
        /* A boot screen: it sounds no menu cue, the hold plays its own whoosh. */
        {TITLE_OWNER_UNPACK_WIPE, UI_BACKDROP_CLEAR, UI_LAYER_COVER, "Unpack hold wipe", unpack_wipe, title_words,
         title_level, NULL, NULL, &UI_SCREEN_BOOT},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; ++i) {
        title_register(&defs[i]);
    }
}
