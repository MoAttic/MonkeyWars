/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rom_matrix.h"

#include <stdio.h>

#include "param.h"

typedef struct {
    const char *const *names;
    RomMatrixCheck check;
    void *user;
} Table;

/* The rate axis of a case carries its place in the table, counted from 1 because the harness takes no zero. */
static const char *name_of(const Table *table, const MoTechParamCase *item)
{
    return table->names[item->hz - 1];
}

static bool judge(const MoTechParamCase *item, void *user)
{
    const Table *table = user;
    return table->check(name_of(table, item), table->user);
}

static void report(const MoTechParamCase *item, void *user)
{
    (void)fprintf(stderr, "FAIL: case %s\n", name_of(user, item));
}

static bool complete(const char *const *names, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (!names[i]) return false;
    }
    return true;
}

bool rom_matrix_run(const char *const *names, size_t count, RomMatrixCheck check, void *user)
{
    if (!names || !check || count > ROM_MATRIX_LIMIT || !complete(names, count)) return false;
    int places[ROM_MATRIX_LIMIT];
    for (size_t i = 0; i < count; ++i) places[i] = (int)i + 1;
    Table table = {.names = names, .check = check, .user = user};
    const MoTechParamTable axes = {.rates = count ? places : nullptr, .rate_count = count};
    const MoTechParamRun run = {.check = judge, .fail = report, .user = &table};
    return motech_param_ok(motech_param_run(&axes, &run));
}
