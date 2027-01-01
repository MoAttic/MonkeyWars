/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The text and menu layout export of inst_text.h. */
#include "packaging/native/inst_text.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_i18n.h"
#include "packaging/native/inst_letters.h"

/* The words of the archive's header, each an offset with its length in the next word. */
enum { HEADER_BYTES = 84, LANGUAGE_WORD = 8, STRING_WORD = 10, PAGE_WORD = 12, PAGE_DATA_WORD = 14,
       LANGUAGE_BYTES = 8, PAGE_BYTES = 12 };

/* The boot segment: ROM 0x1000 is loaded at the entry point, and its data ends where the pack's boot slice does. */
constexpr uint32_t RESIDENT_ADDRESS = 0x80000400u;
constexpr size_t RESIDENT_START = 0x1000, RESIDENT_END = 0x101000;
/* The longest list a row may name. The credits have 263 lines. */
constexpr size_t LIST_LIMIT = 1024;

/* Read off the five cartridges. The table's first row is the cinema fade text and its last the credits. */
static const InstTextFacts k_facts[] = {
    {"us-rev1", 0xd7c58, INST_TEXT_MESSAGE_ROWS, 1, 0xd3b94, 117}, {"us", 0xd28d8, INST_TEXT_MESSAGE_ROWS, 1, 0xce834, 117},
    {"eu", 0xe1704, INST_TEXT_MESSAGE_ROWS, 4, 0xcf504, 117},      {"eu-x", 0xdd6b8, INST_TEXT_MESSAGE_ROWS, 3, 0xcfed4, 117},
    {"de", 0xd3c2c, INST_TEXT_MESSAGE_ROWS, 1, 0xce924, 92},
};

/** A growing text. */
typedef struct {
    char *bytes;
    size_t size, capacity;
} Text;

/**
 * Reads a big endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24U | (uint32_t)p[1] << 16U | (uint32_t)p[2] << 8U | (uint32_t)p[3];
}

/** Refuses the data. @return -1 with errno EILSEQ. */
static int refuse(void)
{
    errno = EILSEQ;
    return -1;
}

const InstTextFacts *inst_text_facts(const char *cart)
{
    for (size_t i = 0; cart && i < sizeof k_facts / sizeof *k_facts; ++i)
        if (!strcmp(k_facts[i].cart, cart)) return &k_facts[i];
    return nullptr;
}

void inst_text_free(InstTextTable *table)
{
    if (!table) return;
    free(table->strings);
    free(table->rows);
    *table = (InstTextTable){0};
}

/**
 * Finds one block of the archive's header.
 * @param archive The archive.
 * @param size Its length.
 * @param word The header word of its offset.
 * @param at Receives the offset.
 * @param length Receives the length.
 * @return 0 on success, -1 with errno EILSEQ for a block outside the archive.
 */
static int block(const uint8_t *archive, size_t size, unsigned word, size_t *at, size_t *length)
{
    if (!archive || size < HEADER_BYTES) return refuse();
    *at = be32(archive + 4 * (size_t)word);
    *length = be32(archive + 4 * (size_t)word + 4);
    return *at < HEADER_BYTES || *at > size || *length > size - *at ? refuse() : 0;
}

/**
 * Adds the string at an offset to a table.
 * @param table The table.
 * @param bytes The data.
 * @param end Where the data ends.
 * @param at The string's offset.
 * @return 0 on success, -1 with errno EILSEQ for a string with no NUL before the end and ENOMEM.
 */
static int add_string(InstTextTable *table, const uint8_t *bytes, size_t end, size_t at)
{
    const uint8_t *zero = at < end ? memchr(bytes + at, 0, end - at) : nullptr;
    if (!zero) return refuse();
    if (table->string_count == table->string_capacity) {
        const size_t capacity = table->string_capacity ? 2 * table->string_capacity : 1024;
        InstTextString *grown = realloc(table->strings, capacity * sizeof *grown);
        if (!grown) return -1;
        table->strings = grown;
        table->string_capacity = capacity;
    }
    table->strings[table->string_count++] =
        (InstTextString){.at = at, .size = (size_t)(zero - (bytes + at)), .bytes = bytes + at};
    return 0;
}

int inst_text_menu_languages(const uint8_t *archive, size_t size, size_t *count)
{
    size_t at, length;
    if (block(archive, size, LANGUAGE_WORD, &at, &length)) return -1;
    if (!length || length % LANGUAGE_BYTES) return refuse();
    *count = length / LANGUAGE_BYTES;
    return 0;
}

int inst_text_menu_read(const uint8_t *archive, size_t size, size_t language, InstTextTable *table)
{
    size_t languages, index, index_size, strings, strings_size;
    *table = (InstTextTable){0};
    if (inst_text_menu_languages(archive, size, &languages) || block(archive, size, LANGUAGE_WORD, &index, &index_size) ||
        block(archive, size, STRING_WORD, &strings, &strings_size))
        return -1;
    if (language >= languages) return refuse();
    const uint8_t *entry = archive + index + language * LANGUAGE_BYTES;
    const size_t first = be32(entry), count = be32(entry + 4);
    const size_t last = language + 1 < languages ? be32(entry + LANGUAGE_BYTES) : strings_size;
    const bool span_ok = first < last && last <= strings_size;
    if (!span_ok || !count || count > last - first) return refuse();
    table->rows = calloc(count, sizeof *table->rows);
    if (!table->rows) return -1;
    size_t at = strings + first;
    for (size_t i = 0; i < count; ++i) {
        if (add_string(table, archive, strings + last, at)) goto fail;
        table->rows[table->row_count++] = (InstTextRow){.first = i, .count = 1};
        at += table->strings[i].size + 1;
    }
    for (; at < strings + last; ++at) /* only padding may follow the counted strings */
        if (archive[at]) {
            errno = EILSEQ;
            goto fail;
        }
    return 0;
fail:
    inst_text_free(table);
    return -1;
}

/**
 * Turns a resident address into a ROM offset.
 * @param address The address.
 * @param end Where the resident data ends in the ROM.
 * @param at Receives the offset.
 * @return True for an address inside the boot segment.
 */
static bool resident(uint32_t address, size_t end, size_t *at)
{
    if (address < RESIDENT_ADDRESS || address - RESIDENT_ADDRESS >= end - RESIDENT_START) return false;
    *at = address - RESIDENT_ADDRESS + RESIDENT_START;
    return true;
}

/**
 * Adds the strings of a list that a zero word ends.
 * @param table The table.
 * @param rom The cartridge.
 * @param end Where the resident data ends.
 * @param at The list's offset.
 * @param row The row, whose count grows.
 * @return 0 on success, -1 with errno EILSEQ for a bad list and ENOMEM.
 */
static int add_list(InstTextTable *table, const uint8_t *rom, size_t end, size_t at, InstTextRow *row)
{
    for (;; at += 4) {
        size_t item;
        if (end - at < 4 || row->count > LIST_LIMIT) return refuse();
        const uint32_t word = be32(rom + at);
        if (!word) return 0;
        if (!resident(word, end, &item)) return refuse();
        if (add_string(table, rom, end, item)) return -1;
        ++row->count;
    }
}

/**
 * Reads one message row. A row whose target opens with a resident address names a list of strings.
 * @param table The table.
 * @param rom The cartridge.
 * @param end Where the resident data ends.
 * @param at The row's target.
 * @param row The row.
 * @return 0 on success, -1 with errno EILSEQ for bad data and ENOMEM.
 */
static int read_message(InstTextTable *table, const uint8_t *rom, size_t end, size_t at, InstTextRow *row)
{
    size_t item;
    row->list = end - at >= 4 && resident(be32(rom + at), end, &item);
    if (row->list) return add_list(table, rom, end, at, row);
    if (add_string(table, rom, end, at)) return -1;
    row->count = 1;
    return 0;
}

int inst_text_messages_read(const uint8_t *rom, size_t size, const InstTextFacts *facts, size_t language,
                            InstTextTable *table)
{
    *table = (InstTextTable){0};
    if (!rom || !facts || size <= RESIDENT_START) return refuse();
    const size_t end = size < RESIDENT_END ? size : RESIDENT_END;
    const size_t bytes = facts->message_rows * facts->languages * 4;
    const bool rows_inside = facts->messages <= end && bytes <= end - facts->messages;
    if (language >= facts->languages || !facts->message_rows || !rows_inside) return refuse();
    table->rows = calloc(facts->message_rows, sizeof *table->rows);
    if (!table->rows) return -1;
    for (size_t i = 0; i < facts->message_rows; ++i) {
        size_t at;
        InstTextRow *row = &table->rows[table->row_count++];
        *row = (InstTextRow){.first = table->string_count};
        if (!resident(be32(rom + facts->messages + 4 * (i * facts->languages + language)), end, &at)) goto bad;
        if (read_message(table, rom, end, at, row)) goto fail;
    }
    return 0;
bad:
    errno = EILSEQ;
fail:
    inst_text_free(table);
    return -1;
}

/**
 * Appends bytes to a text.
 * @param t The text.
 * @param bytes The bytes.
 * @param size Their count.
 * @return 0 on success, -1 with errno ENOMEM.
 */
static int put(Text *t, const char *bytes, size_t size)
{
    if (t->size + size + 1 > t->capacity) {
        size_t capacity = t->capacity ? 2 * t->capacity : (size_t)1 << 14U;
        while (capacity < t->size + size + 1) capacity *= 2;
        char *grown = realloc(t->bytes, capacity);
        if (!grown) return -1;
        t->bytes = grown;
        t->capacity = capacity;
    }
    memcpy(t->bytes + t->size, bytes, size);
    t->size += size;
    t->bytes[t->size] = 0;
    return 0;
}

/**
 * Appends a C string.
 * @param t The text.
 * @param text The string.
 * @return 0 on success, -1 with errno ENOMEM.
 */
static int put_text(Text *t, const char *text)
{
    return put(t, text, strlen(text));
}

/**
 * Appends one cartridge string as a JSON string.
 * @param t The text.
 * @param s The string.
 * @param language Its language code.
 * @return 0 on success, -1 with errno ENOMEM.
 */
static int put_string(Text *t, const InstTextString *s, const char *language)
{
    char *line = malloc(s->size * INST_LETTERS_GROWTH + 1);
    if (!line) return -1;
    const size_t size = inst_letters_utf8(language, s->bytes, s->size, line, nullptr, 0);
    int bad = put_text(t, "\"");
    for (size_t i = 0; !bad && i < size; ++i) {
        const unsigned char c = (unsigned char)line[i];
        char piece[8] = {(char)c};
        size_t n = 1;
        if (c < 0x20 || c == 0x7f) n = (size_t)snprintf(piece, sizeof piece, "\\u%04x", c);
        else if (c == '"' || c == '\\') piece[0] = '\\', piece[1] = (char)c, n = 2;
        bad = put(t, piece, n);
    }
    free(line);
    return bad || put_text(t, "\"") ? -1 : 0;
}

/**
 * Appends one row, a string or a list of strings.
 * @param t The text.
 * @param table The table.
 * @param i The row.
 * @param language The language code of the table.
 * @return 0 on success, -1 with errno ENOMEM.
 */
static int put_row(Text *t, const InstTextTable *table, size_t i, const char *language)
{
    const InstTextRow *row = &table->rows[i];
    if (put_text(t, i ? ",\n" : "\n")) return -1;
    if (row->list && put_text(t, "[")) return -1;
    for (size_t k = 0; k < row->count; ++k) {
        if (k && put_text(t, ",")) return -1;
        if (put_string(t, &table->strings[row->first + k], language)) return -1;
    }
    return row->list && put_text(t, "]") ? -1 : 0;
}

int inst_text_json(const InstTextTable *table, const char *language, char **json, size_t *size)
{
    Text t = {0};
    if (!table || !table->row_count || !inst_i18n_code_valid(language)) {
        errno = EINVAL;
        return -1;
    }
    if (put_text(&t, "{\"language\":\"") || put_text(&t, language) || put_text(&t, "\",\"strings\":[")) goto fail;
    for (size_t i = 0; i < table->row_count; ++i)
        if (put_row(&t, table, i, language)) goto fail;
    if (put_text(&t, "\n]}\n")) goto fail;
    *json = t.bytes;
    *size = t.size;
    return 0;
fail:
    free(t.bytes);
    return -1;
}

int inst_text_path(char *out, size_t capacity, InstTextKind kind, const char *language)
{
    const int n = snprintf(out, capacity, "data/text/%s_%s.json", kind == INST_TEXT_MENU ? "menu" : "messages", language);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_text_page_path(char *out, size_t capacity, size_t index)
{
    const int n = snprintf(out, capacity, "data/ui/pages/%02zu.bin", index);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_text_page_count(const uint8_t *archive, size_t size, size_t *count)
{
    size_t at, length;
    if (block(archive, size, PAGE_WORD, &at, &length)) return -1;
    if (!length || length % PAGE_BYTES) return refuse();
    *count = length / PAGE_BYTES;
    return 0;
}

int inst_text_page(const uint8_t *archive, size_t size, size_t index, InstMenuPage *page)
{
    size_t count, directory, directory_size, data, data_size;
    if (inst_text_page_count(archive, size, &count) || block(archive, size, PAGE_WORD, &directory, &directory_size) ||
        block(archive, size, PAGE_DATA_WORD, &data, &data_size))
        return -1;
    if (index >= count) return refuse();
    const uint8_t *entry = archive + directory + index * PAGE_BYTES;
    const size_t at = be32(entry), length = be32(entry + 4);
    if (!length || at > data_size || length > data_size - at) return refuse();
    *page = (InstMenuPage){.at = data + at, .size = length};
    return 0;
}

/**
 * Writes one file below the stage prefix.
 * @param stage The prefix.
 * @param path The pack path.
 * @param bytes The content.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int write_file(const char *stage, const char *path, const uint8_t *bytes, size_t size, InstWriteFile write)
{
    char full[4096];
    if (snprintf(full, sizeof full, "%s/%s", stage, path) >= (int)sizeof full) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return write(full, bytes, size);
}

/**
 * Writes the JSON file of a table and releases the table.
 * @param stage The prefix.
 * @param kind The table's kind.
 * @param language The language code.
 * @param table The table.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int write_table(const char *stage, InstTextKind kind, const char *language, InstTextTable *table, InstWriteFile write)
{
    char path[64], *json = nullptr;
    size_t size = 0;
    int bad = !language || inst_text_path(path, sizeof path, kind, language) ? refuse() : 0;
    bad = bad || inst_text_json(table, language, &json, &size) ||
          write_file(stage, path, (const uint8_t *)json, size, write);
    free(json);
    inst_text_free(table);
    return bad ? -1 : 0;
}

/**
 * Writes the character to glyph pairs of the HUD font.
 * @param stage The prefix.
 * @param facts Where the pairs sit.
 * @param rom The cartridge.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int write_pairs(const char *stage, const InstTextFacts *facts, const uint8_t *rom, size_t size, InstWriteFile write)
{
    Text t = {0};
    if (!facts->hud_pair_count || facts->hud_pairs > size || 2 * facts->hud_pair_count > size - facts->hud_pairs) return refuse();
    int bad = put_text(&t, "{\"pairs\":[");
    for (size_t i = 0; !bad && i < facts->hud_pair_count; ++i) {
        char piece[24];
        const uint8_t *pair = rom + facts->hud_pairs + 2 * i;
        snprintf(piece, sizeof piece, "%s[%u,%u]", i ? "," : "", pair[0], pair[1]);
        bad = put_text(&t, piece);
    }
    bad = bad || put_text(&t, "]}\n") || write_file(stage, INST_TEXT_HUD_FILE, (const uint8_t *)t.bytes, t.size, write);
    free(t.bytes);
    return bad ? -1 : 0;
}

/**
 * Writes the menu strings of every language.
 * @return 0 on success, -1 with errno set.
 */
static int export_menus(const char *stage, const InstTextFacts *facts, const uint8_t *archive, size_t archive_size,
                        size_t languages, InstWriteFile write)
{
    InstTextTable table;
    for (size_t l = 0; l < languages; ++l)
        if (inst_text_menu_read(archive, archive_size, l, &table) ||
            write_table(stage, INST_TEXT_MENU, inst_i18n_cart_code(facts->cart, l), &table, write))
            return -1;
    return 0;
}

/**
 * Writes the messages of every language.
 * @return 0 on success, -1 with errno set.
 */
static int export_messages(const char *stage, const InstTextFacts *facts, const uint8_t *rom, size_t size,
                           InstWriteFile write)
{
    InstTextTable table;
    for (size_t l = 0; l < facts->languages; ++l)
        if (inst_text_messages_read(rom, size, facts, l, &table) ||
            write_table(stage, INST_TEXT_MESSAGES, inst_i18n_cart_code(facts->cart, l), &table, write))
            return -1;
    return 0;
}

/**
 * Writes every menu page.
 * @return 0 on success, -1 with errno set.
 */
static int export_pages(const char *stage, const uint8_t *archive, size_t archive_size, size_t pages,
                        InstWriteFile write)
{
    for (size_t i = 0; i < pages; ++i) {
        InstMenuPage page;
        char path[64];
        if (inst_text_page(archive, archive_size, i, &page) || inst_text_page_path(path, sizeof path, i) ||
            write_file(stage, path, archive + page.at, page.size, write))
            return -1;
    }
    return 0;
}

int inst_text_export(const char *stage, const InstTextFacts *facts, const uint8_t *rom, size_t size, const uint8_t *archive,
                     size_t archive_size, InstWriteFile write)
{
    size_t languages, pages;
    const bool given = stage && facts && rom;
    if (!given || !archive || !write) {
        errno = EINVAL;
        return -1;
    }
    if (inst_text_menu_languages(archive, archive_size, &languages) || inst_text_page_count(archive, archive_size, &pages))
        return -1;
    if (export_menus(stage, facts, archive, archive_size, languages, write)) return -1;
    if (export_messages(stage, facts, rom, size, write)) return -1;
    if (write_pairs(stage, facts, rom, size, write)) return -1;
    return export_pages(stage, archive, archive_size, pages, write);
}
