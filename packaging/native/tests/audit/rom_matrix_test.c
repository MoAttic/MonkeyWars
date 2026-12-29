/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The case table over a strict mock: which cases run, in what order and what the run answers. */
#include "rom_matrix.h"

#include <string.h>

#include "../../../../tests/test_check.h"
#include "mock.h"

static const char *const k_names[] = {"us", "eu", "de"};

enum { CASES = 3 };

typedef struct {
    MoTechMock mock;
    MoTechMockCall script[CASES];
} Fake;

/* A check whose pass or fail the script decides. The argument of the call is the place of the name. */
static bool fake_check(const char *name, void *user)
{
    Fake *fake = user;
    int64_t place = -1;
    for (size_t i = 0; i < CASES; ++i) {
        if (!strcmp(name, k_names[i])) place = (int64_t)i;
    }
    int64_t passed = 0;
    const MoTechMockCall call = {.name = "check", .args = {place}, .arg_count = 1};
    Test_Check(motech_mock_call(&fake->mock, &call, &passed), "the call is the next of the script");
    return passed != 0;
}

static void start(Fake *fake)
{
    Test_Check(motech_mock_init(&fake->mock, fake->script, CASES, motech_mock_abort, nullptr), "the mock is made");
}

static void every_case_runs_in_order(const bool passes[CASES], bool answer)
{
    Fake fake;
    start(&fake);
    for (size_t i = 0; i < CASES; ++i) {
        const MoTechMockCall call = {.name = "check", .args = {(int64_t)i}, .arg_count = 1, .result = passes[i]};
        Test_Check(motech_mock_expect(&fake.mock, &call), "the call is scripted");
    }
    Test_Check(rom_matrix_run(k_names, CASES, fake_check, &fake) == answer, "the run answers for all its cases");
    Test_Check(motech_mock_verify(&fake.mock), "every case ran");
}

static void refused_tables_run_nothing(void)
{
    Fake fake;
    start(&fake);
    static const char *const holed[] = {"us", nullptr};
    Test_Check(!rom_matrix_run(nullptr, CASES, fake_check, &fake), "a missing table is refused");
    Test_Check(!rom_matrix_run(k_names, 0, fake_check, &fake), "an empty table is refused");
    Test_Check(!rom_matrix_run(k_names, ROM_MATRIX_LIMIT + 1, fake_check, &fake), "a table too long is refused");
    Test_Check(!rom_matrix_run(holed, 2, fake_check, &fake), "a missing name is refused");
    Test_Check(!rom_matrix_run(k_names, CASES, nullptr, &fake), "a missing check is refused");
    Test_Check(motech_mock_verify(&fake.mock), "no case ran");
}

int main(void)
{
    every_case_runs_in_order((const bool[CASES]){true, true, true}, true);
    every_case_runs_in_order((const bool[CASES]){false, true, true}, false);
    every_case_runs_in_order((const bool[CASES]){true, true, false}, false);
    refused_tables_run_nothing();
    puts("rom matrix: ok");
    return 0;
}
