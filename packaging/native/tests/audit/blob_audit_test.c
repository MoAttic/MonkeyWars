/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The blob kinds over made bytes, one row of the case table for each. */
#include "blob_audit.h"

#include <string.h>

#include "../../../../tests/test_check.h"
#include "rom_matrix.h"

typedef struct {
    const char *what, *name, *data;
    size_t size;
    bool fits;
} Row;

#define BYTES(literal) literal, sizeof literal - 1

static const Row k_rows[] = {
    {"png", "a.png", BYTES("\x89PNG\r\n\x1a\nrest"), true},
    {"png of a sound", "a.png", BYTES("RIFF\0\0\0\0WAVE"), false},
    {"wav", "a.wav", BYTES("RIFF\0\0\0\0WAVE"), true},
    {"wav cut short", "a.wav", BYTES("RIFF\0\0\0\0"), false},
    {"mid", "a.mid", BYTES("MThd\0\0\0\6\0\0\0\1\0\x60"), true},
    {"mid of a picture", "a.mid", BYTES("\x89PNG\r\n\x1a\n"), false},
    {"glb", "a.glb", BYTES("glTF\2\0\0\0\x0c\0\0\0"), true},
    {"glb of another length", "a.glb", BYTES("glTF\2\0\0\0\x0d\0\0\0"), false},
    {"glb of version 1", "a.glb", BYTES("glTF\1\0\0\0\x0c\0\0\0"), false},
    {"json object", "a.json", BYTES(" \n{}"), true},
    {"json array", "a.json", BYTES("[]"), true},
    {"json of spaces", "a.json", BYTES("  "), false},
    {"json of a blob", "a.json", BYTES("{\0}"), false},
    {"txt", "a.txt", BYTES("0001\n"), true},
    {"empty txt", "a.txt", BYTES(""), false},
    {"bin", "a.bin", BYTES("\0"), true},
    {"empty bin", "a.bin", BYTES(""), false},
    {"unknown ending", "a.dat", BYTES("x"), false},
    {"no ending", "a", BYTES("x"), false},
};

enum { ROWS = sizeof k_rows / sizeof k_rows[0] };

static bool judge(const char *what, void *user)
{
    (void)user;
    for (size_t i = 0; i < ROWS; ++i) {
        const Row *row = &k_rows[i];
        if (!strcmp(row->what, what)) return !blob_audit(row->name, row->data, row->size) == row->fits;
    }
    return false;
}

int main(void)
{
    const char *names[ROWS];
    for (size_t i = 0; i < ROWS; ++i) names[i] = k_rows[i].what;
    Test_Check(rom_matrix_run(names, ROWS, judge, nullptr), "every blob is judged by its kind");
    puts("blob audit: ok");
    return 0;
}
