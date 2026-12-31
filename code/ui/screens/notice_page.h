/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lines of a notice page, for the match entry screen (25) and the intro of The Netherscape (20057). The
 * sentence stands in the middle of the glass of the setup console, and the prompt always stands in the same place below it.
 * Any button answers the prompt.
 */
#ifndef UI_SCREENS_NOTICE_PAGE_H
#define UI_SCREENS_NOTICE_PAGE_H

#include "ui/mwui_menu.h"

/** The two lines of the prompt, as text keys that hold their own words. */
#define NOTICE_PRESS_KEY "=PRESS ANY BUTTON"
#define NOTICE_CONTINUE_KEY "=TO CONTINUE"

/** The cell rows of a notice: its first line, the first line of its prompt and the step from one line to the next. */
enum { NOTICE_TOP = 65, NOTICE_PROMPT_TOP = 156, NOTICE_LINE_STEP = 13 };

/** One line at the light of an idle row. Its box is centred on the glass and clears the steel at both sides. */
#define NOTICE_WORDS(node_kind, row, key, y)                                                                            \
    {.kind = (node_kind), .id = (row), .text_key = (key), .bare = 1, .caption = 1, .align = MWUI_ALIGN_CENTRE,          \
     .anywhere = (node_kind) == MWUI_BUTTON, .cells = {103, (y), 161, 12}}

/** A line of the sentence, counted from 0. */
#define NOTICE_LINE(line, key) NOTICE_WORDS(MWUI_LABEL, 0, key, NOTICE_TOP + (line) * NOTICE_LINE_STEP)

/** A line in the light of a chosen row, for a name of any length: one wider than its box shrinks into it. */
#define NOTICE_NAME(line, key)                                                                                          \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .caption = 1, .lit = 1, .fits = 1, .align = MWUI_ALIGN_CENTRE,   \
     .cells = {103, NOTICE_TOP + (line) * NOTICE_LINE_STEP, 161, 12}}

/** The prompt that ends every notice. Its first line is the one row of the page, which a click anywhere presses. */
#define NOTICE_PROMPT(row)                                                                                              \
    NOTICE_WORDS(MWUI_BUTTON, row, NOTICE_PRESS_KEY, NOTICE_PROMPT_TOP),                                                \
        NOTICE_WORDS(MWUI_LABEL, 0, NOTICE_CONTINUE_KEY, NOTICE_PROMPT_TOP + NOTICE_LINE_STEP)

#endif
