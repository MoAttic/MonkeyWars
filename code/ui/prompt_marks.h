/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Marks on the game's menu strings. The text holds no marker for an input it names ("PRESS THE 'A' BUTTON") and none for
 * the "=" that joins a bar's words to its glyph, so the port keeps both as data, by cart, language and string id: the
 * span of the string a prompt cap replaces, or a connector the menu leaves out. The menu reads a mark where it reads the
 * string, so it never reads the text to find one. tools/gen_prompt_marks.c writes the table from the carts' string
 * tables. */
#ifndef PROMPT_MARKS_H
#define PROMPT_MARKS_H

#include <stddef.h>

#include "button_icons.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The glyph field of a mark that is no prompt. CONNECTOR: the span is a connector the menu does not draw. PROMPT_WORD:
 * the string opens with the button word of a prompt whose input another line of the same panel names, as the
 * Controller Pak page splits "PRESS THE 'A' " over "BUTTON TO". */
enum { MARK_CONNECTOR = -1, MARK_PROMPT_WORD = -2 };

/* The span [from, to) of string `string` of language `language`: a prompt (glyph is an PromptGlyph) the menu draws
 * as that prompt's cap, or a connector (glyph is MARK_CONNECTOR) it leaves out. A prompt's span is the input name
 * alone. [word_from, word_to) is the button word that names it ("BUTTON"), empty when the string has none, and key_word
 * the word a keyboard key reads in its place ("KEY"), NULL where the language keeps its word. A prompt word mark
 * (MARK_PROMPT_WORD) has an empty span and only the word. A string has one mark. */
typedef struct {
    int language, string, glyph, from, to, word_from, word_to;
    const char *key_word;
} PromptMark;

/* The marks of one cart, sorted by language then string. */
typedef struct {
    const char *cart;
    const PromptMark *marks;
    size_t count;
} PromptMarkSet;

/* Every cart's marks, the cart NULL ending the list (prompt_marks_table.c). */
extern const PromptMarkSet prompt_mark_sets[];

/* The mark of a string, or 0 when the string has none or the cart is not in sets (the list ends on a NULL cart). */
int prompt_mark_find(const PromptMarkSet *sets, const char *cart, int language, int string_id,
                          PromptMark *out);

#ifdef __cplusplus
}
#endif
#endif
