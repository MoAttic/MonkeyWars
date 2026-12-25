/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Exact-size pack tables and a trap for G_Fatal, so a sanitizer build sees every byte read past a
 * table. A pack table is the word count N, N offsets from the table start and the total byte size.
 * Include once in each test program. */
#ifndef HOSTILE_PACK_H
#define HOSTILE_PACK_H
#include "test_check.h"

#include <setjmp.h>
#include <stdint.h>
#include <string.h>

typedef struct Hostile_Section {
    const void *bytes;
    uint32_t size;
} Hostile_Section;

/* Sections start on 8 bytes. The last one ends where the allocation ends. The caller frees the
 * table. */
static inline void *Hostile_Pack(uint32_t count, const Hostile_Section *sections) {
    uint32_t offset[8];
    uint32_t end = (count + 2U) * 4U;

    Test_Check(count <= 8U, "a test pack holds at most eight sections");
    for (uint32_t i = 0; i < count; i++) {
        offset[i] = (end + 7U) & ~7U;
        end = offset[i] + sections[i].size;
    }
    unsigned char *table = calloc(1, end);
    Test_Check(table != NULL, "a test pack is allocated");
    memcpy(table, &count, sizeof count);
    for (uint32_t i = 0; i < count; i++) {
        memcpy(table + (size_t)4 * (i + 1U), &offset[i], sizeof offset[i]);
        if (sections[i].size != 0U) {
            memcpy(table + offset[i], sections[i].bytes, sections[i].size);
        }
    }
    memcpy(table + (size_t)4 * (count + 1U), &end, sizeof end);
    return table;
}

/* A table as the section of an outer table. */
static inline Hostile_Section Hostile_Nested(const void *table) {
    const unsigned char *bytes = table;
    Hostile_Section section = {table, 0};
    uint32_t count;

    memcpy(&count, bytes, sizeof count);
    memcpy(&section.size, bytes + (size_t)4 * (count + 1U), sizeof section.size);
    return section;
}

static jmp_buf hostile_fatal_jump;
static int hostile_fatals;

_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    hostile_fatals++;
    longjmp(hostile_fatal_jump, 1);
}

/* The statement must stop the game. */
#define HOSTILE_EXPECT_FATAL(statement, description)                                               \
    do {                                                                                           \
        const int before_ = hostile_fatals;                                                        \
        if (setjmp(hostile_fatal_jump) == 0) {                                                     \
            statement;                                                                             \
        }                                                                                          \
        Test_Check(hostile_fatals == before_ + 1, description);                                    \
    } while (0)

#endif
