/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The debug switches with the switches built in: the environment gate, the name of every switch, refusal of unknown
 * options and empty values, the ammo log lines and the ammo probe at fast and slow tick rates. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "test_check.h"

/** What the recording probe has seen. */
static struct {
    int calls;
    int slot;
    int count;
    bool ordered;
} seen;

/**
 * Records a probe call and tells whether it is the next tick of the run.
 *
 * @param slot Weapon slot.
 * @param count Ammo count, the tick number in a rate run.
 */
static void record(int slot, int count) {
    seen.ordered = seen.ordered && count == seen.calls && slot == seen.calls % 3;
    seen.slot = slot;
    seen.count = count;
    ++seen.calls;
}

/**
 * Sends one report to the installed probe and reads back what it wrote to stderr, through a pipe so no file is used.
 *
 * @param slot Weapon slot.
 * @param count Ammo count.
 * @param text Receives the written text.
 * @param size Size of text.
 */
static void capture(int slot, int count, char *text, size_t size) {
    int ends[2];
    Test_Check(pipe(ends) == 0, "a pipe opens");
    const int saved = dup(STDERR_FILENO);
    Test_Check(saved >= 0 && dup2(ends[1], STDERR_FILENO) >= 0, "stderr moves to the pipe");
    DBG_AMMO_PROBE(slot, count);
    const int flushed = fflush(stderr);
    Test_Check(dup2(saved, STDERR_FILENO) >= 0, "stderr comes back");
    Test_Check(flushed == 0 && close(saved) == 0 && close(ends[1]) == 0, "the capture closes");
    const ssize_t got = read(ends[0], text, size - 1);
    Test_Check(got > 0 && close(ends[0]) == 0, "the report wrote a line");
    text[got] = '\0';
}

/** Checks the gate values that leave every switch absent and the ones that open it. */
static void check_gate(void) {
    Test_Check(unsetenv("RAGE_DEBUG_SWITCHES") == 0 && setenv("DBG_AMMO_LOG", "1", 1) == 0, "the environment is set");
    Test_Check(!Dbg_SwitchesOn() && !dbg_env(Dbg_DebugAmmoLog), "a set name reads absent while the gate is unset");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe, "the gate off installs no probe");

    static const char *const shut[] = {"", "0"};
    for (size_t i = 0; i < sizeof shut / sizeof *shut; ++i) {
        Test_Check(setenv("RAGE_DEBUG_SWITCHES", shut[i], 1) == 0, "the gate is set");
        Test_Check(!Dbg_SwitchesOn() && !dbg_env(Dbg_DebugAmmoLog), "an empty gate or 0 is off");
    }
    static const char *const open[] = {"00", "0x", "yes", "1"};
    for (size_t i = 0; i < sizeof open / sizeof *open; ++i) {
        Test_Check(setenv("RAGE_DEBUG_SWITCHES", open[i], 1) == 0, "the gate is set");
        Test_Check(Dbg_SwitchesOn(), "any other gate value is on");
    }
}

/** Checks that each switch reads its own name, and that unknown options and empty values are refused. */
static void check_names(void) {
    static const struct {
        DbgSwitch option;
        const char *name;
    } switches[] = {
        {Dbg_DebugAmmoLog, "DBG_AMMO_LOG"},       {IN_DebugInputLog, "IN_INPUT_LOG"},
        {IN_DebugKeyScript, "IN_KEY_SCRIPT"},     {IN_DebugVirtualPads, "IN_VIRTUAL_PADS"},
        {IN_DebugVpadScript, "IN_VPAD_SCRIPT"},
    };
    const size_t count = sizeof switches / sizeof *switches;
    for (size_t i = 0; i < count; ++i)
        Test_Check(unsetenv(switches[i].name) == 0, "the name is cleared");
    for (size_t i = 0; i < count; ++i) {
        Test_Check(!dbg_env(switches[i].option), "an unset name reads absent");
        Test_Check(setenv(switches[i].name, "", 1) == 0 && !dbg_env(switches[i].option), "an empty value reads absent");
        Test_Check(setenv(switches[i].name, switches[i].name, 1) == 0, "the name is set");
        const char *value = dbg_env(switches[i].option);
        Test_Check(value && !strcmp(value, switches[i].name), "a switch reads its own name");
    }
    /* Volatile: the values reach the reader as run time input. */
    static volatile int unknown[] = {-1, IN_DebugVpadScript + 1, INT_MAX, INT_MIN};
    for (size_t i = 0; i < sizeof unknown / sizeof *unknown; ++i) {
        const int raw = unknown[i];
        DbgSwitch option;
        static_assert(sizeof option == sizeof raw);
        memcpy(&option, &raw, sizeof option);
        Test_Check(!dbg_env(option), "an unknown option is refused");
    }
}

/** Checks which values of the ammo switch install the probe and what the installed probe writes. */
static void check_boot(void) {
    Test_Check(unsetenv("DBG_AMMO_LOG") == 0, "the ammo switch is cleared");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe, "no ammo switch installs no probe");
    Test_Check(setenv("DBG_AMMO_LOG", "", 1) == 0, "the ammo switch is emptied");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe, "an empty ammo switch installs no probe");
    Test_Check(setenv("DBG_AMMO_LOG", "1", 1) == 0, "the ammo switch is set");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe != nullptr, "the ammo switch installs the probe");

    static const struct {
        int slot;
        int count;
        const char *line;
    } reports[] = {
        {0, 0, "match: local ammo slot 0 count 0\n"},
        {2, INT_MAX, "match: local ammo slot 2 count 2147483647\n"},
        {-1, 5, "match: refused ammo slot -1 count 5\n"},
        {3, 5, "match: refused ammo slot 3 count 5\n"},
        {INT_MIN, 5, "match: refused ammo slot -2147483648 count 5\n"},
        {1, -1, "match: refused ammo slot 1 count -1\n"},
    };
    for (size_t i = 0; i < sizeof reports / sizeof *reports; ++i) {
        char text[128];
        capture(reports[i].slot, reports[i].count, text, sizeof text);
        Test_Check(!strcmp(text, reports[i].line), "the report line matches");
    }
}

/** Checks that one second of reports arrives complete and in order at a fast and a slow tick rate. */
static void check_rates(void) {
    static const int rates[] = {984, 37};
    Dbg_AmmoProbe = record;
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        seen = (typeof(seen)){.ordered = true};
        for (int tick = 0; tick < rates[i]; ++tick)
            DBG_AMMO_PROBE(tick % 3, tick);
        Test_Check(seen.calls == rates[i] && seen.ordered, "every tick reports once, in order");
        Test_Check(seen.count == rates[i] - 1 && seen.slot == (rates[i] - 1) % 3, "the last tick arrives");
    }
}

/** Checks that an empty probe calls nothing and does not evaluate its arguments. */
static void check_empty_probe(void) {
    Dbg_AmmoProbe = nullptr;
    const int calls = seen.calls;
    int slots = 0;
    int counts = 0;
    DBG_AMMO_PROBE(++slots, ++counts);
    Test_Check(seen.calls == calls && slots == 0 && counts == 0, "an empty probe calls and evaluates nothing");
}

/**
 * Runs the debug switch checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    check_gate();
    check_names();
    check_boot();
    check_rates();
    check_empty_probe();
    return 0;
}
