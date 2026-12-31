/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes code/ui/prompt_marks_table.c from cart menu string tables.
 *
 * Usage:
 *   gen_prompt_marks us-rev1=<rom> us=<rom> eu=<rom> eu-x=<rom> de=<rom>
 *
 * A ROM is a cartridge image in any byte order.
 */
#include "prompt_mark_rules.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ARCHIVE_ROM_OFFSET 0x200000u
#define HEADER_WORDS 21u
#define LANGUAGE_TABLE 8u
#define STRING_TABLE 10u

/* Ends the run with one line naming the file or cart and what is wrong with it. */
[[noreturn]] static void fail(const char *subject, const char *why)
{
    (void)fprintf(stderr, "gen_prompt_marks: %s: %s\n", subject, why);
    exit(1);
}

static void list_push(MarkList *list, MarkRow row)
{
    if (list->count == list->cap) {
        size_t ncap = list->cap ? list->cap * 2 : 32;
        MarkRow *grown = realloc(list->rows, ncap * sizeof *grown);
        if (!grown) {
            perror("realloc");
            exit(1);
        }
        list->rows = grown;
        list->cap = ncap;
    }
    list->rows[list->count++] = row;
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) | ((uint32_t)p[2] << 8u) | (uint32_t)p[3];
}

static void swap_pairs(uint8_t *data, size_t len)
{
    for (size_t i = 0; i + 1 < len; i += 2) {
        uint8_t t = data[i];
        data[i] = data[i + 1];
        data[i + 1] = t;
    }
}

static void reverse_words(uint8_t *data, size_t len)
{
    for (size_t i = 0; i + 3 < len; i += 4) {
        uint8_t t0 = data[i], t1 = data[i + 1];
        data[i] = data[i + 3];
        data[i + 1] = data[i + 2];
        data[i + 2] = t1;
        data[i + 3] = t0;
    }
}

/* Puts an image of at least four bytes into big-endian order, which its first word names. */
static void order_bytes(const char *path, uint8_t *data, size_t len)
{
    static const uint8_t native[4] = {0x80, 0x37, 0x12, 0x40};
    static const uint8_t paired[4] = {0x37, 0x80, 0x40, 0x12};
    static const uint8_t little[4] = {0x40, 0x12, 0x37, 0x80};
    if (memcmp(data, paired, sizeof paired) == 0) {
        swap_pairs(data, len);
    } else if (memcmp(data, little, sizeof little) == 0) {
        reverse_words(data, len);
    } else if (memcmp(data, native, sizeof native) != 0) {
        (void)fprintf(stderr, "%s is not a cartridge ROM\n", path);
        exit(1);
    }
}

static uint8_t *load_rom(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror(path);
        exit(1);
    }
    if (fseek(fp, 0, SEEK_END) != 0)
        fail(path, "cannot seek");
    const long sz = ftell(fp);
    if (sz < 0 || fseek(fp, 0, SEEK_SET) != 0)
        fail(path, "cannot measure");
    if (sz < 4)
        fail(path, "is too small");
    uint8_t *data = malloc((size_t)sz);
    if (!data || fread(data, 1, (size_t)sz, fp) != (size_t)sz)
        fail(path, "cannot read");
    if (fclose(fp) != 0)
        fail(path, "cannot close");
    order_bytes(path, data, (size_t)sz);
    *out_len = (size_t)sz;
    return data;
}

/* Tells whether the bytes [offset, offset + length) lie inside a block of total bytes. */
static bool inside(size_t offset, size_t length, size_t total)
{
    return offset <= total && length <= total - offset;
}

/* Every offset and length comes from the ROM file, so each is checked against the file before it is followed. */
static MarkList scan_rom(const char *path, const uint8_t *rom, size_t rom_len)
{
    MarkList list = {0};
    if (!inside(ARCHIVE_ROM_OFFSET, sizeof(uint32_t) * HEADER_WORDS, rom_len))
        fail(path, "too small for the menu archive header");
    const uint8_t *base = rom + ARCHIVE_ROM_OFFSET;
    const size_t base_len = rom_len - ARCHIVE_ROM_OFFSET;
    const uint32_t table = read_be32(base + sizeof(uint32_t) * LANGUAGE_TABLE);
    const uint32_t table_len = read_be32(base + sizeof(uint32_t) * (LANGUAGE_TABLE + 1));
    const uint32_t strings = read_be32(base + sizeof(uint32_t) * STRING_TABLE);
    const uint32_t strings_len = read_be32(base + sizeof(uint32_t) * (STRING_TABLE + 1));
    if (!inside(table, table_len, base_len))
        fail(path, "the language table runs past the end");
    if (!inside(strings, strings_len, base_len))
        fail(path, "the string table runs past the end");
    const uint32_t nlangs = table_len / 8;

    for (uint32_t lang = 0; lang < nlangs; lang++) {
        const uint8_t *entry = base + table + (size_t)8 * lang;
        const uint32_t first = read_be32(entry);
        const uint32_t count = read_be32(entry + 4);
        if (count == 0)
            continue;
        const uint32_t last = (lang + 1 < nlangs) ? read_be32(entry + 8) : strings_len;
        if (first > last || last > strings_len)
            fail(path, "a language's strings lie outside the string table");
        const uint8_t *p = base + strings + first;
        const uint8_t *end = base + strings + last;
        for (uint32_t sid = 0; sid < count && p < end; sid++) {
            const uint8_t *nul = memchr(p, '\0', (size_t)(end - p));
            size_t slen = nul ? (size_t)(nul - p) : (size_t)(end - p);
            char *s = malloc(slen + 1);
            if (!s) {
                perror("malloc");
                exit(1);
            }
            memcpy(s, p, slen);
            s[slen] = '\0';
            MarkRow row;
            if (find_string_mark(s, &row)) {
                row.language = (int)lang;
                row.string_id = (int)sid;
                list_push(&list, row);
            }
            free(s);
            p = nul ? nul + 1 : end;
        }
    }
    return list;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        (void)fprintf(stderr, "usage: %s <cart>=<rom>...\n", argv[0]);
        return 2;
    }
    for (int i = 1; i < argc; i++) {
        if (!strchr(argv[i], '=')) {
            (void)fprintf(stderr, "expected cart=rom, got %s\n", argv[i]);
            return 2;
        }
    }
    size_t ncarts = (size_t)(argc - 1);
    CartMarks *carts = calloc(ncarts, sizeof *carts);
    if (!carts) {
        perror("calloc");
        return 1;
    }
    for (size_t i = 0; i < ncarts; i++) {
        char *eq = strchr(argv[i + 1], '=');
        *eq = '\0';
        size_t rom_len = 0;
        uint8_t *rom = load_rom(eq + 1, &rom_len);
        carts[i].cart = argv[i + 1];
        carts[i].list = scan_rom(eq + 1, rom, rom_len);
        free(rom);
        /* A cart with no mark would write an empty array, which the table's compiler refuses. */
        if (carts[i].list.count == 0)
            fail(eq + 1, "holds no menu string with a mark");
    }
    render_carts(stdout, carts, ncarts);
    /* The table goes to a redirected file: a full disk must not leave a short table behind a zero exit. */
    if (fflush(stdout) != 0 || ferror(stdout))
        fail("standard output", "cannot write the table");
    for (size_t i = 0; i < ncarts; i++)
        free(carts[i].list.rows);
    free(carts);
    return 0;
}
