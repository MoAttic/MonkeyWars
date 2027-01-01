/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_TEXT_H
#define INST_TEXT_H
/**
 * @module The cartridge's text and menu layouts as pack files.
 *
 * data/text/menu_<language>.json holds the string table of the menu resource archive, one file for each language of the
 * cartridge. data/text/messages_<language>.json holds the game's resident message table. Both are
 *   {"language":"<code>","strings":["<text>", ["<text>", ...], ...]}
 * with one item for each table row, in table order. A row that names a list of strings, such as the credits, is an array.
 * A string is UTF-8, with the accented letters of the cartridge's alphabets as inst_letters.h reads them.
 *
 * data/text/hud_glyphs.json holds the character to glyph pairs of the HUD font, {"pairs":[[character, glyph], ...]}.
 * data/ui/pages/NN.bin holds one page of the menu layout directory as the archive stores it, big endian.
 */
#include <stddef.h>
#include <stdint.h>

#include "packaging/native/inst_images.h"

#define INST_TEXT_HUD_FILE "data/text/hud_glyphs.json"

enum { INST_TEXT_MESSAGE_ROWS = 891 };

/** Where the boot segment of one cartridge holds its text tables. */
typedef struct {
    const char *cart;
    size_t messages;      /**< ROM offset of the message table: rows of one pointer for each language */
    size_t message_rows;
    size_t languages;     /**< the pointers of a row, in the order of inst_i18n_cart_code */
    size_t hud_pairs;     /**< ROM offset of the HUD font's character to glyph pairs, two bytes each */
    size_t hud_pair_count;
} InstTextFacts;

/**
 * Gives the facts of a cartridge.
 * @param cart The cart id.
 * @return The facts, nullptr for a cart that is not known.
 */
const InstTextFacts *inst_text_facts(const char *cart);

/** One string: its place in the ROM or archive and its bytes without the NUL. */
typedef struct {
    size_t at, size;
    const uint8_t *bytes;
} InstTextString;

/** One row of a table: a run of the table's strings. */
typedef struct {
    size_t first, count;
    bool list; /**< the row names a list of strings */
} InstTextRow;

/** A table whose strings point into the bytes it was read from. */
typedef struct {
    InstTextString *strings;
    size_t string_count, string_capacity;
    InstTextRow *rows;
    size_t row_count;
} InstTextTable;

/**
 * Releases a table.
 * @param table The table, may be empty.
 */
void inst_text_free(InstTextTable *table);

/**
 * Counts the languages of the menu archive's string table.
 * @param archive The archive, big endian.
 * @param size Its length.
 * @param count Receives the count.
 * @return 0 on success, -1 with errno EILSEQ.
 */
int inst_text_menu_languages(const uint8_t *archive, size_t size, size_t *count);

/**
 * Reads the strings of one language of the menu archive.
 * @param archive The archive, big endian.
 * @param size Its length.
 * @param language The language's place in the archive.
 * @param table Receives the table, released with inst_text_free.
 * @return 0 on success, -1 with errno EILSEQ for a table that does not read whole and ENOMEM.
 */
int inst_text_menu_read(const uint8_t *archive, size_t size, size_t language, InstTextTable *table);

/**
 * Reads one language of the resident message table.
 * @param rom The cartridge as it was dumped, big endian.
 * @param size Its length.
 * @param facts Where the table sits.
 * @param language The language's column.
 * @param table Receives the table, released with inst_text_free.
 * @return 0 on success, -1 with errno EILSEQ for a pointer that names no text and ENOMEM.
 */
int inst_text_messages_read(const uint8_t *rom, size_t size, const InstTextFacts *facts, size_t language,
                            InstTextTable *table);

/**
 * Builds the JSON text of a table.
 * @param table The table.
 * @param language The language code.
 * @param json Receives a malloc'd text, freed by the caller.
 * @param size Receives its length.
 * @return 0 on success, -1 with errno set.
 */
int inst_text_json(const InstTextTable *table, const char *language, char **json, size_t *size);

/** The kinds of text file. */
typedef enum { INST_TEXT_MENU, INST_TEXT_MESSAGES } InstTextKind;

/**
 * Names the pack file of one language.
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param kind The table.
 * @param language The language code.
 * @return 0 on success, -1 when it does not fit.
 */
int inst_text_path(char *out, size_t capacity, InstTextKind kind, const char *language);

/** One page of the menu layout directory. */
typedef struct {
    size_t at, size; /**< its place in the archive */
} InstMenuPage;

/**
 * Counts the pages of the menu layout directory.
 * @param archive The archive, big endian.
 * @param size Its length.
 * @param count Receives the count.
 * @return 0 on success, -1 with errno EILSEQ.
 */
int inst_text_page_count(const uint8_t *archive, size_t size, size_t *count);

/**
 * Finds one page.
 * @param archive The archive, big endian.
 * @param size Its length.
 * @param index The page.
 * @param page Receives its place.
 * @return 0 on success, -1 with errno EILSEQ for a page that lies outside the page block.
 */
int inst_text_page(const uint8_t *archive, size_t size, size_t index, InstMenuPage *page);

/**
 * Names the pack file of one page.
 * @param out Receives the pack path.
 * @param capacity Room in out.
 * @param index The page.
 * @return 0 on success, -1 when it does not fit.
 */
int inst_text_page_path(char *out, size_t capacity, size_t index);

/**
 * Writes the text of every language, the HUD font pairs and every menu page.
 * @param stage The prefix of every written path.
 * @param facts The cartridge's facts.
 * @param rom The cartridge as it was dumped, big endian, which holds the resident tables.
 * @param size Its length.
 * @param archive The menu archive, big endian.
 * @param archive_size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_text_export(const char *stage, const InstTextFacts *facts, const uint8_t *rom, size_t size, const uint8_t *archive,
                     size_t archive_size, InstWriteFile write);
#endif
