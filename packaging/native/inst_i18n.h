/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_I18N_H
#define INST_I18N_H
/* The game's menu text as one editable file per language: i18n/<bcp47>.json in the asset folder.
 *   {"language": "fr", "name": "FRANCAIS", "strings": {"<English text>": "<text>"}, "marks": {"<English text>": {...}}}
 * A string is named by the English text of the cartridge that holds it (the German cartridge, which holds no English, by
 * its own text), so the carts the player supplies share one table per language and no cart has a table of its own. A
 * missing key falls back to English, then to the running cartridge's own text. A mod adds or overrides languages with
 * its own i18n/<bcp47>.json. A value keeps the cartridge's bytes: a byte above 0x7f is written as \u00XX and read back
 * as that byte, and UTF-8 written by hand is kept as it stands. No SDL and no game facts beyond the cart ids. */
#include <stdbool.h>
#include <stddef.h>

enum { INST_I18N_CODE = 16 };

/* The span of a string a prompt cap replaces (code/ui/n64c_prompt_marks.h), kept with the text it was found in. */
typedef struct {
    int glyph, from, to, word_from, word_to;
    char key_word[8]; /* empty: the language keeps its word */
} InstI18nMark;

/* Finds the mark of string `string` of language index `language` in cart `cart`. NULL: no marks are read. */
typedef bool (*InstI18nMarkFind)(void *context, const char *cart, int language, int string, InstI18nMark *out);
/* Reads canonical cartridge bytes at offset. 0 ok, -1 when any byte is missing. */
typedef int (*InstI18nRead)(void *context, size_t offset, void *out, size_t size);

typedef struct InstI18nSet InstI18nSet;
InstI18nSet *inst_i18n_set_new(void);
void inst_i18n_set_free(InstI18nSet *set);

/* True for a language tag the folder may hold: letters and digits in groups of 1 to 8 joined by "-". */
bool inst_i18n_code_valid(const char *code);
/* The language codes a cart holds, by index: en for the US carts, en fr it es for the European carts (the menu archive
 * of EU Multi has the first three, the game text of both European carts has Spanish), and de for the German cart. NULL
 * past the last and for no known cart. */
const char *inst_i18n_cart_code(const char *cart, size_t index);

/* Reads every <code>.json of dir into the set. A key already held is kept unless override. A missing dir is no file and
 * no error. -1 only on a memory failure. A damaged file is skipped and counted in *skipped when it is not NULL. */
int inst_i18n_set_load(InstI18nSet *set, const char *dir, bool override, size_t *skipped);
/* Adds the string tables of the cart whose archive begins at 0x200000 (the menu archive) that the set lacks, English
 * first and every other language the archive holds, then the Spanish of the European carts' screen message overlay, keyed
 * by the English text of the same string. *added counts the strings new to the set. 0 ok, -1 when the archive does not
 * read. An overlay that does not read or pair is left out. */
int inst_i18n_extract(InstI18nSet *set, const char *cart, InstI18nRead read, void *context, InstI18nMarkFind find,
                      void *find_context, size_t *added);
/* Writes each language that gained a string since the load, to dir/<code>.json, creating dir. 0 ok, -1 on failure. */
int inst_i18n_set_write(InstI18nSet *set, const char *dir);

size_t inst_i18n_set_count(const InstI18nSet *set);
const char *inst_i18n_set_code(const InstI18nSet *set, size_t index);
const char *inst_i18n_set_name(const InstI18nSet *set, const char *code);
size_t inst_i18n_set_size(const InstI18nSet *set, const char *code);
const char *inst_i18n_set_get(const InstI18nSet *set, const char *code, const char *key);

/* The languages a running cartridge can show: the set's languages that hold a string of the cartridge, English first, then
 * by code. keys are the cartridge's own string table by id (count of them). */
typedef struct InstI18nLocale InstI18nLocale;
InstI18nLocale *inst_i18n_locale_new(InstI18nSet *set, const char *const *keys, size_t count); /* takes the set */
void inst_i18n_locale_free(InstI18nLocale *locale);
size_t inst_i18n_locale_count(const InstI18nLocale *locale);
const char *inst_i18n_locale_code(const InstI18nLocale *locale, size_t index);
const char *inst_i18n_locale_name(const InstI18nLocale *locale, size_t index);

typedef struct {
    const char *text;
    bool has_mark;
    InstI18nMark mark;
} InstI18nString;
/* The text of the cartridge's string `id` in the language: the language's own text, else English's. False when neither
 * differs from the cartridge's own text, so the cartridge's text stands. */
bool inst_i18n_translate(const InstI18nLocale *locale, const char *language, int id, InstI18nString *out);
/* The same by English key, for text the cartridge keeps outside its table. */
bool inst_i18n_translate_key(const InstI18nLocale *locale, const char *language, const char *key, InstI18nString *out);
#endif
