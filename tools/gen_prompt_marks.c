/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes code/ui/prompt_marks_table.c from cart menu string tables.
 *
 * Usage:
 *   gen_prompt_marks us-rev1=<rom> us=<rom> eu=<rom> eu-x=<rom> de=<rom>
 *
 * A ROM is a z64, v64, or n64 image.
 */
#include "prompt_mark_rules.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ARCHIVE_ROM_OFFSET 0x200000u
#define HEADER_WORDS 21u
#define LANGUAGE_TABLE 8u
#define STRING_TABLE 10u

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
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t *load_rom(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror(path);
        exit(1);
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz < 4) {
        fprintf(stderr, "%s is too small\n", path);
        exit(1);
    }
    uint8_t *data = malloc((size_t)sz);
    if (!data || fread(data, 1, (size_t)sz, fp) != (size_t)sz) {
        fprintf(stderr, "failed to read %s\n", path);
        exit(1);
    }
    fclose(fp);
    if (data[0] == 0x37 && data[1] == 0x80 && data[2] == 0x40 && data[3] == 0x12) {
        for (size_t i = 0; i + 1 < (size_t)sz; i += 2) {
            uint8_t t = data[i];
            data[i] = data[i + 1];
            data[i + 1] = t;
        }
    } else if (data[0] == 0x40 && data[1] == 0x12 && data[2] == 0x37 && data[3] == 0x80) {
        for (size_t i = 0; i + 3 < (size_t)sz; i += 4) {
            uint8_t t0 = data[i], t1 = data[i + 1];
            data[i] = data[i + 3];
            data[i + 1] = data[i + 2];
            data[i + 2] = t1;
            data[i + 3] = t0;
        }
    } else if (!(data[0] == 0x80 && data[1] == 0x37 && data[2] == 0x12 && data[3] == 0x40)) {
        fprintf(stderr, "%s is not an N64 ROM\n", path);
        exit(1);
    }
    *out_len = (size_t)sz;
    return data;
}

static MarkList scan_rom(const uint8_t *rom, size_t rom_len)
{
    MarkList list = {0};
    if (ARCHIVE_ROM_OFFSET + 4 * HEADER_WORDS > rom_len) {
        fprintf(stderr, "ROM too small for menu archive header\n");
        exit(1);
    }
    const uint8_t *base = rom + ARCHIVE_ROM_OFFSET;
    uint32_t table = read_be32(base + 4 * LANGUAGE_TABLE);
    uint32_t table_len = read_be32(base + 4 * (LANGUAGE_TABLE + 1));
    uint32_t strings = read_be32(base + 4 * STRING_TABLE);
    uint32_t strings_len = read_be32(base + 4 * (STRING_TABLE + 1));
    uint32_t nlangs = table_len / 8;

    for (uint32_t lang = 0; lang < nlangs; lang++) {
        uint32_t first = read_be32(base + table + 8 * lang);
        uint32_t count = read_be32(base + table + 8 * lang + 4);
        uint32_t last = (lang + 1 < nlangs) ? read_be32(base + table + 8 * (lang + 1)) : strings_len;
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
        fprintf(stderr, "usage: %s <cart>=<rom>...\n", argv[0]);
        return 2;
    }
    size_t ncarts = (size_t)(argc - 1);
    CartMarks *carts = calloc(ncarts, sizeof *carts);
    if (!carts) {
        perror("calloc");
        return 1;
    }
    for (size_t i = 0; i < ncarts; i++) {
        char *eq = strchr(argv[i + 1], '=');
        if (!eq) {
            fprintf(stderr, "expected cart=rom, got %s\n", argv[i + 1]);
            return 2;
        }
        *eq = '\0';
        size_t rom_len = 0;
        uint8_t *rom = load_rom(eq + 1, &rom_len);
        carts[i].cart = argv[i + 1];
        carts[i].list = scan_rom(rom, rom_len);
        free(rom);
    }
    render_carts(stdout, carts, ncarts);
    for (size_t i = 0; i < ncarts; i++)
        free(carts[i].list.rows);
    free(carts);
    return 0;
}
