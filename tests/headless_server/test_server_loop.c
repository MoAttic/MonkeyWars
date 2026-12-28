/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fixed rate loop of the dedicated server over a fake clock: every tick starts at its
 * own time, a stall runs a bounded catch up and drops the rest, commands run before each tick and a
 * failed tick ends the loop.
 */
#include <stdint.h>

#include "motech/status.h"
#include "server/sv_loop.h"
#include "test_check.h"

enum { TICKS_A_SECOND = 60, NO_TICK = -1 };

static const MoTechTickRate rate = {.ticks = TICKS_A_SECOND, .period_ns = MOTECH_NS_PER_SECOND};

/** A machine whose time passes only in a wait or in a tick that is told to take long. */
typedef struct Machine {
    uint64_t now;
    uint64_t start;
    uint64_t stop_after; /* ticks to run before the quit */
    uint64_t ticks, waits, commands;
    int64_t stall_tick; /* the tick that takes stall_ns */
    uint64_t stall_ns;
    int64_t failing_tick;
    bool early_wakes; /* every other wait returns at half its time, as for a command */
    bool on_time;     /* no tick started before its time */
} Machine;

/**
 * Reads the fake clock.
 * @param user The machine.
 * @return Its time.
 */
static uint64_t fake_now(void *user) {
    return ((const Machine *)user)->now;
}

/**
 * Passes the time of a wait.
 * @param user The machine.
 * @param deadline_ns The end of the wait.
 */
static void fake_wait(void *user, uint64_t deadline_ns) {
    Machine *machine = user;
    Test_Check(deadline_ns > machine->now, "a wait ends in the future");
    ++machine->waits;
    if (machine->early_wakes && machine->waits % 2 == 1)
        machine->now += (deadline_ns - machine->now) / 2;
    else
        machine->now = deadline_ns;
}

/**
 * Ends the run after the ticks asked for.
 * @param user The machine.
 * @return True once they ran.
 */
static bool fake_quit(void *user) {
    const Machine *machine = user;
    return machine->ticks >= machine->stop_after;
}

/**
 * Counts the looks at the commands.
 * @param user The machine.
 */
static void fake_commands(void *user) {
    ++((Machine *)user)->commands;
}

/**
 * Runs one tick, checks its start and passes its time.
 * @param user The machine.
 * @return MOTECH_OK, or MOTECH_ERR_IO for the failing tick.
 */
static int fake_tick(void *user) {
    Machine *machine = user;
    if (machine->now - machine->start < motech_tick_rate_time_ns(rate, machine->ticks))
        machine->on_time = false;
    if (machine->failing_tick == (int64_t)machine->ticks)
        return MOTECH_ERR_IO;
    if (machine->stall_tick == (int64_t)machine->ticks)
        machine->now += machine->stall_ns;
    ++machine->ticks;
    return MOTECH_OK;
}

/**
 * Gives the seams over a machine.
 * @param machine The machine.
 * @return The seams.
 */
static Sv_LoopSeams seams_of(Machine *machine) {
    return (Sv_LoopSeams){.now = fake_now,
                          .wait = fake_wait,
                          .quit = fake_quit,
                          .commands = fake_commands,
                          .tick = fake_tick,
                          .user = machine};
}

/**
 * Makes a machine that runs some ticks.
 * @param ticks The ticks.
 * @return The machine.
 */
static Machine machine_for(uint64_t ticks) {
    return (Machine){.now = 12345,
                     .start = 12345,
                     .stop_after = ticks,
                     .stall_tick = NO_TICK,
                     .failing_tick = NO_TICK,
                     .on_time = true};
}

/** A minute of ticks ends where the rate says, with no drift, and an early wake adds none. */
static void check_steady(void) {
    for (int early = 0; early <= 1; ++early) {
        const uint64_t minute = UINT64_C(60) * TICKS_A_SECOND;
        Machine machine = machine_for(minute + 1);
        machine.early_wakes = early != 0;
        const Sv_LoopSeams seams = seams_of(&machine);
        Sv_LoopReport report;
        Test_Check(Sv_LoopRun(&seams, rate, &report) == MOTECH_OK, "a quit ends the loop well");
        Test_Check(report.ticks == minute + 1 && report.dropped == 0, "every tick of a minute ran");
        Test_Check(machine.now - machine.start == 60 * MOTECH_NS_PER_SECOND,
                   "3600 ticks take 60 seconds to the nanosecond");
        Test_Check(machine.on_time, "no tick started early");
        Test_Check(machine.commands > machine.ticks, "the commands ran before each tick");
    }
}

/** A stall of a second runs the bounded catch up and drops the rest, and the schedule goes on as
 * before. */
static void check_stall(void) {
    Machine machine = machine_for(200);
    machine.stall_tick = 10;
    machine.stall_ns = MOTECH_NS_PER_SECOND;
    const Sv_LoopSeams seams = seams_of(&machine);
    Sv_LoopReport report;
    Test_Check(Sv_LoopRun(&seams, rate, &report) == MOTECH_OK, "the loop outlives a stall");
    Test_Check(report.ticks == 200, "the ticks asked for ran");
    Test_Check(report.dropped == TICKS_A_SECOND - SV_LOOP_CATCH_UP,
               "a second late drops all but the catch up");
    const uint64_t slots = report.ticks + report.dropped;
    Test_Check(machine.now - machine.start == motech_tick_rate_time_ns(rate, slots - 1),
               "the schedule did not move");
}

/** A failed tick ends the loop with its status, and a missing seam or a bad rate starts none. */
static void check_refusals(void) {
    Machine machine = machine_for(100);
    machine.failing_tick = 3;
    Sv_LoopSeams seams = seams_of(&machine);
    Sv_LoopReport report;
    Test_Check(Sv_LoopRun(&seams, rate, &report) == MOTECH_ERR_IO, "a failed tick ends the loop");
    Test_Check(report.ticks == 3, "the failed tick does not count");
    Test_Check(Sv_LoopRun(&seams, (MoTechTickRate){0}, &report) == MOTECH_ERR_INVALID,
               "a rate of 0 is refused");
    seams.wait = nullptr;
    Test_Check(Sv_LoopRun(&seams, rate, &report) == MOTECH_ERR_INVALID,
               "a missing seam is refused");
    Test_Check(Sv_LoopRun(nullptr, rate, &report) == MOTECH_ERR_INVALID, "no seams are refused");
}

/**
 * Runs the checks.
 * @return 0 when all pass.
 */
int main(void) {
    check_steady();
    check_stall();
    check_refusals();
    return 0;
}
