/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The support screen as a UI_Scene tree: one pane of glass on the rock that thanks the player, two rows that each
 *         open a web address outside the game, CONTINUE and a small last line. The third start shows it once, after the press of
 *         the title.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/screens/support_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/* The room inside the pane in design units. With the pad of the theme on every side the pane is 279 by 187. */
#define PANE_W 263.0f
#define PANE_H 171.3f

/* A box in design units from the top left corner of that room, as cells of the page that fills it. */
#define PANE_BOX(left, top, wide, tall)                                                                                 \
    .cells = {(left) * (float)MWUI_PAGE_COLUMNS / PANE_W, (top) * (float)MWUI_PAGE_ROWS / PANE_H,                         \
              (wide) * (float)MWUI_PAGE_COLUMNS / PANE_W, (tall) * (float)MWUI_PAGE_ROWS / PANE_H}

/* The rows of the links: their size, and in each the left edge of the words and the room they have before the icon. */
#define LINK_X 27.0f
#define LINK_W 209.3f
#define LINK_H 33.4f
#define LINK_TOP 30.6f
#define MORE_WORK_TOP 73.0f
#define WORDS_X (LINK_X + 11.3f)
#define WORDS_W 171.0f

/* How many times larger the words are than those of a row of glass. No line has to shrink to its room, so the labels of the two
 * rows are of one size, and so are the lines under them. */
#define LETTERS_HEADING 0.845f
#define LETTERS_LINK 0.83f
#define LETTERS_HELPER 0.61f
#define LETTERS_CONTINUE 1.34f
#define LETTERS_FOOTER 0.73f

/* The alpha of the last line, which stands back behind the rows. */
enum { FOOTER_ALPHA = 170 };

/* A row of a link: its ground with the sign, the button over all of it, its label and the line that names the address. The words and
 * the sign carry the id of the button, so they light up with it. */
#define LINK_ROW(row, top, label, helper)                                                                                \
    {.kind = MWUI_MARK, .id = (row), .mark = MWUI_MARK_LINK, PANE_BOX(LINK_X, top, LINK_W, LINK_H)},                      \
        {.kind = MWUI_BUTTON, .id = (row), PANE_BOX(LINK_X, top, LINK_W, LINK_H)},                                       \
        {.kind = MWUI_LABEL, .id = (row), .text_key = (label), .letters = LETTERS_LINK, .align = MWUI_ALIGN_LEFT,         \
         PANE_BOX(WORDS_X, (top) + 2.7f, WORDS_W, 16.0f)},                                                               \
    {                                                                                                                    \
        .kind = MWUI_LABEL, .id = (row), .text_key = (helper), .letters = LETTERS_HELPER, .align = MWUI_ALIGN_LEFT,       \
        PANE_BOX(WORDS_X, (top) + 16.4f, WORDS_W, 12.0f)                                                                 \
    }

/**
 * The words of a text key of the support screen.
 * @param state Unused, the copy is the armed one.
 * @param key Text key of a node.
 * @return The words, or NULL for a key the screen does not own.
 */
static const char *support_words(void *state, const char *key) {
    (void)state;
    const SupportCopy *copy = Support_Copy();
    const struct {
        const char *key, *words;
    } table[] = {
        {"heading", copy->splash.heading},           {"link", copy->splash.link_label},
        {"link_helper", copy->link_helper},          {"more_work", copy->splash.more_work_label},
        {"more_work_helper", copy->more_work_helper}, {"continue", copy->splash.continue_label},
        {"footer", copy->splash.footer},
    };
    for (size_t i = 0; key && i < sizeof table / sizeof table[0]; ++i) {
        if (strcmp(table[i].key, key) == 0) {
            return table[i].words;
        }
    }
    return NULL;
}

/**
 * Builds the support screen.
 * @param state Unused.
 * @param focus_id Receives the CONTINUE row.
 * @return The root of the tree.
 */
static const MwuiNode *support_pane(void *state, int *focus_id) {
    static const MwuiNode parts[] = {
        {.kind = MWUI_LABEL, .text_key = "heading", .letters = LETTERS_HEADING, PANE_BOX(0.0f, 4.3f, PANE_W, 16.0f)},
        LINK_ROW(SUPPORT_ID_LINK, LINK_TOP, "link", "link_helper"),
        LINK_ROW(SUPPORT_ID_MORE_WORK, MORE_WORK_TOP, "more_work", "more_work_helper"),
        {.kind = MWUI_BUTTON, .id = SUPPORT_ID_CONTINUE, .text_key = "continue", .letters = LETTERS_CONTINUE,
         PANE_BOX(LINK_X, 115.0f, LINK_W, 26.0f)},
        {.kind = MWUI_LABEL, .text_key = "footer", .letters = LETTERS_FOOTER, .alpha = FOOTER_ALPHA,
         PANE_BOX(0.0f, 152.6f, PANE_W, 14.0f)},
    };
    static const MwuiNode page = {.kind = MWUI_PAGE, .min_w = PANE_W, .min_h = PANE_H, MWUI_CHILDREN(parts)};
    static const MwuiNode column[] = {
        {.kind = MWUI_SPACER, .weight = 1.0f},
        {.kind = MWUI_PANEL, .children = &page, .child_count = 1},
        {.kind = MWUI_SPACER, .weight = 1.0f},
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    *focus_id = SUPPORT_ID_CONTINUE;
    return &root;
}

/** Registers the support screen. A screen that fails to register is a defect, so it stops the process. */
void UI_ScreensSupport(void) {
    static const UI_ScreenDef def = {.owner = TITLE_OWNER_SUPPORT,
                                     .backdrop = UI_BACKDROP_ROCK,
                                     .layer = UI_LAYER_MENU,
                                     .name = "Support",
                                     .build = support_pane,
                                     .text = support_words,
                                     .type = &UI_SCREEN_MENU};
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "support screen refused: status %d\n", status);
        abort();
    }
}
