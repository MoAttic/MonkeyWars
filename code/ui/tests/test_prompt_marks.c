/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The marks of the menu strings: found by cart, language and string id, never by reading text, and complete for every
 * cart and language the generated table names. */
#include "ui/prompt_marks.h"
#include <stdio.h>
#include <string.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static void test_find_by_cart_language_and_id(void) {
    static const PromptMark first[] = {{0, 28, PROMPT_CONFIRM, 10, 13, 0, 0, NULL},
                                           {1, 28, PROMPT_BACK, 0, 8, 0, 0, NULL},
                                           {0, 85, MARK_CONNECTOR, 0, 2, 0, 0, NULL}};
    static const PromptMark second[] = {{0, 30, PROMPT_START, 2, 9, 0, 0, NULL}};
    static const PromptMarkSet sets[] = {{"a", first, 3}, {"b", second, 1}, {NULL, NULL, 0}};
    PromptMark mark;

    check(prompt_mark_find(sets, "a", 0, 28, &mark) && mark.glyph == PROMPT_CONFIRM && mark.from == 10 &&
              mark.to == 13,
          "a string of a cart's first language has its mark");
    check(prompt_mark_find(sets, "a", 1, 28, &mark) && mark.glyph == PROMPT_BACK && mark.to == 8,
          "the same id of another language has that language's own span");
    check(prompt_mark_find(sets, "a", 0, 85, &mark) && mark.glyph == MARK_CONNECTOR,
          "a connector is a mark with no glyph");
    check(prompt_mark_find(sets, "b", 0, 30, &mark) && mark.glyph == PROMPT_START,
          "another cart has its own ids");
    check(!prompt_mark_find(sets, "b", 0, 28, &mark), "an id of another cart is no mark");
    check(!prompt_mark_find(sets, "a", 2, 28, &mark), "a language the cart has no mark in has none");
    check(!prompt_mark_find(sets, "a", 0, 29, &mark), "a string with no mark has none");
    check(!prompt_mark_find(sets, "c", 0, 28, &mark), "a cart not in the list has none");
    check(!prompt_mark_find(sets, NULL, 0, 28, &mark), "no cart has none");
    check(!prompt_mark_find(NULL, "a", 0, 28, &mark), "no list has none");
    static const PromptMarkSet hollow[] = {{"a", NULL, 3}, {NULL, NULL, 0}};
    check(!prompt_mark_find(hollow, "a", 0, 28, &mark), "a cart with a count and no marks has none");
    check(prompt_mark_find(sets, "a", 0, 28, NULL), "a find needs no destination");
}

/* The committed table names the carts the port installs, and every mark in it lies inside a string and names a glyph
 * the menu can draw. */
static void test_generated_table(void) {
    static const char *const carts[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    PromptMark mark;
    const PromptMarkSet *last = prompt_mark_sets;

    while (last->cart)
        ++last;
    check((size_t)(last - prompt_mark_sets) == sizeof carts / sizeof *carts && !last->marks && last->count == 0,
          "an empty row ends the table after the installable carts");
    for (size_t i = 0; i < sizeof carts / sizeof *carts; ++i) {
        const PromptMarkSet *set = prompt_mark_sets;
        while (set->cart && strcmp(set->cart, carts[i]) != 0)
            ++set;
        check(set->cart != NULL, "the table lists every installable cart");
        if (!set->cart) continue;
        for (size_t k = 0; k < set->count; ++k) {
            const PromptMark *m = &set->marks[k];
            if (m->glyph == MARK_PROMPT_WORD) {
                check(m->from == 0 && m->to == 0 && m->word_from == 0 && m->word_to > 0,
                      "a prompt word mark names no input and holds the button word that opens its line");
                continue;
            }
            check(m->from >= 0 && m->to > m->from, "a mark spans at least one byte");
            check(m->word_to == m->word_from || (m->word_from >= 0 && (m->word_to <= m->from || m->word_from >= m->to)),
                  "a button word lies beside the name it names, never inside it");
            check(!m->key_word || m->word_to > m->word_from, "a key word replaces a button word the string has");
            check(m->glyph == MARK_CONNECTOR || (m->glyph >= 0 && m->glyph < PROMPT_COUNT),
                  "a mark is a connector or a prompt the menu can draw");
            check(k == 0 || set->marks[k - 1].language < m->language ||
                      (set->marks[k - 1].language == m->language && set->marks[k - 1].string < m->string),
                  "marks are sorted by language then string, one per string");
        }
    }
    /* The US prompt "PRESS THE 'A' " has its quoted letter marked, in the cart's own ids. */
    check(prompt_mark_find(prompt_mark_sets, "us", 0, 28, &mark) && mark.glyph == PROMPT_CONFIRM &&
              mark.from == 10 && mark.to == 13,
          "US string 28 marks 'A'");
    /* Screen 25's "PRESS THE 'A' BUTTON": the cap takes the quoted name and BUTTON stays a word, which a keyboard reads
     * as KEY. */
    check(prompt_mark_find(prompt_mark_sets, "us-rev1", 0, 817, &mark) &&
              mark.glyph == PROMPT_CONFIRM && mark.from == 10 && mark.to == 13 && mark.word_from == 14 &&
              mark.word_to == 20 && mark.key_word && !strcmp(mark.key_word, "KEY"),
          "US string 817 marks 'A' and keeps BUTTON as the word a key reads as KEY");
    /* The multi language cart marks the French and Italian words for the same buttons. Their nouns stay. */
    check(prompt_mark_find(prompt_mark_sets, "eu-x", 1, 10, &mark) && mark.glyph == PROMPT_CONFIRM &&
              mark.from == 7 && mark.to == 8 && mark.word_from == 0 && mark.word_to == 6 && !mark.key_word,
          "French BOUTON A marks the bare A and keeps BOUTON for every device");
    check(prompt_mark_find(prompt_mark_sets, "eu-x", 2, 10, &mark) && mark.glyph == PROMPT_CONFIRM &&
              mark.from == 0 && mark.to == 3 && mark.word_from == 4 && mark.word_to == 11 && !mark.key_word,
          "Italian 'A' BOTTONE marks the quoted name and keeps BOTTONE");
    check(prompt_mark_find(prompt_mark_sets, "de", 0, 11, &mark) && mark.glyph == PROMPT_CONFIRM &&
              mark.from == 0 && mark.to == 3 && mark.word_from == 4 && mark.word_to == 9 && !mark.key_word,
          "German 'A'-TASTE marks the quoted name and keeps TASTE, which names a key already");
    /* The Controller Pak prompt split over lines: "BUTTON TO" carries the word of "PRESS THE 'A' ", which a key reads
     * as KEY, and a line that names its own input carries no prompt word. */
    check(prompt_mark_find(prompt_mark_sets, "us", 0, 10, &mark) && mark.glyph == MARK_PROMPT_WORD &&
              mark.word_from == 0 && mark.word_to == 6 && mark.key_word && !strcmp(mark.key_word, "KEY"),
          "US BUTTON TO marks its button word");
    check(!prompt_mark_find(prompt_mark_sets, "eu-x", 1, 20, &mark) ||
              mark.glyph != MARK_PROMPT_WORD,
          "French LE BOUTON 'A' is a prompt, not a prompt word");
    /* The bar's connectors: "= SKINS" and "SKINS =" of the US cart. */
    check(prompt_mark_find(prompt_mark_sets, "us", 0, 85, &mark) && mark.glyph == MARK_CONNECTOR &&
              mark.from == 0 && mark.to == 2,
          "US '= SKINS' hides its leading connector");
    check(prompt_mark_find(prompt_mark_sets, "us", 0, 86, &mark) && mark.glyph == MARK_CONNECTOR &&
              mark.from == 5 && mark.to == 7,
          "US 'SKINS =' hides its trailing connector");
}

int main(void) {
    test_find_by_cart_language_and_id();
    test_generated_table();
    printf("prompt_marks: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
