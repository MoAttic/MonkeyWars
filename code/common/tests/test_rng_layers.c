/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Shared layer of com_rng against the known answers of the MoTech contract: the record after a reseed, the step,
 * keyed draws in any order, the authority stream, the event generator and the 28 byte snapshot. Neither layer moves the
 * other, and a call before the first reseed stops the program. */
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <string.h>
#ifndef _WIN32
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static const uint64_t SEED = UINT64_C(0x1234567890ABCDEF);

enum { ROLLBACK_STEPS = 600, ENTITIES = 8, TAG = 7, LOCAL_DRAWS = 1000 };

/** Writes a snapshot, which must succeed. */
static void snapshot(uint8_t bytes[COM_RNG_SNAPSHOT_BYTES]) {
    Test_Check(Com_RngSharedWrite(bytes) == MOTECH_OK, "a snapshot is written");
}

#ifndef _WIN32
static void early_advance(void) {
    Com_RngSharedAdvance();
}
static void early_step(void) {
    (void)Com_RngSharedStep();
}
static void early_keyed(void) {
    (void)Com_RngSharedKeyed(0, 0, 0);
}
static void early_authority(void) {
    (void)Com_RngSharedAuthority();
}
static void early_event(void) {
    (void)Com_RngSharedEvent();
}
static void early_write(void) {
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    (void)Com_RngSharedWrite(bytes);
}
static void early_read(void) {
    const uint8_t bytes[COM_RNG_SNAPSHOT_BYTES] = {0};
    (void)Com_RngSharedRead(bytes, sizeof bytes);
}
static void early_local(void) {
    (void)Com_RngLocal(COM_RNG_QUICKMATCH);
}
static void unknown_module(void) {
    (void)Com_RngLocal(COM_RNG_MODULE_COUNT);
}
static void negative_module(void) {
    const int raw = -1;
    Com_RngModule module;
    static_assert(sizeof module == sizeof raw);
    memcpy(&module, &raw, sizeof module);
    (void)Com_RngLocal(module);
}

/** Runs one call in a child process, which must end in SIGABRT. */
static void expect_abort(void (*call)(void), const char *what) {
    const pid_t child = fork();
    Test_Check(child >= 0, "a child process starts");
    if (child == 0) {
        call();
        _exit(0);
    }
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child && WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT, what);
}

/** Every call but the reseed stops the program while no seed has arrived. */
static void check_unseeded(void) {
    expect_abort(early_advance, "an advance before the first reseed stops the program");
    expect_abort(early_step, "a step read before the first reseed stops the program");
    expect_abort(early_keyed, "a keyed draw before the first reseed stops the program");
    expect_abort(early_authority, "an authority draw before the first reseed stops the program");
    expect_abort(early_event, "an event draw before the first reseed stops the program");
    expect_abort(early_write, "a snapshot write before the first reseed stops the program");
    expect_abort(early_read, "a snapshot read before the first reseed stops the program");
    expect_abort(early_local, "a local draw before the first reseed stops the program");
}
#endif

/** The record and its bytes after a reseed, three steps and two authority draws. */
static void check_record(void) {
    static const uint8_t started[COM_RNG_SNAPSHOT_BYTES] = {0xEF, 0xCD, 0xAB, 0x90, 0x78, 0x56, 0x34, 0x12,
                                                            0,    0,    0,    0,    0,    0,    0,    0,
                                                            0x5F, 0x65, 0xA9, 0xB5, 0x17, 0xC5, 0xD9, 0x32,
                                                            0x3A, 0x87, 0xBE, 0x18};
    static const uint8_t moved[COM_RNG_SNAPSHOT_BYTES] = {0xEF, 0xCD, 0xAB, 0x90, 0x78, 0x56, 0x34, 0x12,
                                                          3,    0,    0,    0,    0,    0,    0,    0,
                                                          0x89, 0x5D, 0x3E, 0xB4, 0x8A, 0xB8, 0x48, 0x6F,
                                                          0x3A, 0x87, 0xBE, 0x18};
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    Com_RngReseed(SEED);
    snapshot(bytes);
    Test_Check(Com_RngSharedStep() == 0 && !memcmp(bytes, started, sizeof bytes), "a reseed starts the record");
    for (int i = 0; i < 3; ++i)
        Com_RngSharedAdvance();
    Test_Check(Com_RngSharedStep() == 3, "each advance is one step");
    Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == UINT32_C(0x55586913), "the first authority draw");
    Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == UINT32_C(0x6589C036), "the second authority draw");
    snapshot(bytes);
    Test_Check(!memcmp(bytes, moved, sizeof bytes), "steps and authority draws land in the snapshot");
    Com_RngReseed(SEED);
    snapshot(bytes);
    Test_Check(!memcmp(bytes, started, sizeof bytes), "the same seed starts the same record again");
}

/** Event draws give the original game's sequence for every seed, apart from the authority stream. */
static void check_event(void) {
    static const uint32_t expected[] = {26500, 19169, 15724, 11478, 29358, 26962, 24464, 5705};
    for (uint64_t seed = 1; seed < 4; ++seed) {
        Com_RngReseed(seed);
        const uint64_t authority = Com_RngSharedAuthority()->state;
        for (size_t i = 0; i < sizeof expected / sizeof expected[0]; ++i)
            Test_Check(Com_RngSharedEvent() == expected[i], "every seed draws the original event sequence");
        Test_Check(Com_RngSharedAuthority()->state == authority, "event draws leave the authority stream alone");
    }
    Com_RngReseed(SEED);
    (void)motech_rng_next_u32(Com_RngSharedAuthority());
    Test_Check(Com_RngSharedEvent() == expected[0], "authority draws leave the event generator alone");
}

/** Keyed draws give the known answers in any order and leave the record alone. */
static void check_keyed(void) {
    uint8_t before[COM_RNG_SNAPSHOT_BYTES], after[COM_RNG_SNAPSHOT_BYTES];
    Com_RngReseed(SEED);
    snapshot(before);
    MoTechRng next = Com_RngSharedKeyed(1043, 3, TAG);
    MoTechRng other = Com_RngSharedKeyed(1042, 7, 3);
    MoTechRng rng = Com_RngSharedKeyed(1042, 3, TAG);
    Test_Check(motech_rng_next_u32(&rng) == UINT32_C(0xB43C91C1), "the first draw of a key");
    Test_Check(motech_rng_next_u32(&rng) == UINT32_C(0xAF9E8DCA), "the second draw of a key");
    Test_Check(motech_rng_next_u32(&other) == UINT32_C(0xB6BAE56B), "entity and tag are not swapped");
    Test_Check(motech_rng_next_u32(&next) == UINT32_C(0x4C1CD6F6), "another step is another sequence");
    snapshot(after);
    Test_Check(!memcmp(before, after, sizeof before), "keyed draws leave the record unchanged");
}

/** Runs the steps of a match and keeps one keyed, one authority and one event draw of each. */
static void run_steps(uint32_t draws[ROLLBACK_STEPS][3]) {
    for (uint32_t i = 0; i < ROLLBACK_STEPS; ++i) {
        Com_RngSharedAdvance();
        MoTechRng rng = Com_RngSharedKeyed(Com_RngSharedStep(), i % ENTITIES, TAG);
        draws[i][0] = motech_rng_next_u32(&rng);
        draws[i][1] = motech_rng_next_u32(Com_RngSharedAuthority());
        draws[i][2] = Com_RngSharedEvent();
    }
}

/** A snapshot that is read back replays the match, and a refused one changes nothing. */
static void check_rollback(void) {
    static uint32_t first[ROLLBACK_STEPS][3], second[ROLLBACK_STEPS][3];
    uint8_t saved[COM_RNG_SNAPSHOT_BYTES], end[COM_RNG_SNAPSHOT_BYTES], again[COM_RNG_SNAPSHOT_BYTES];
    Com_RngReseed(SEED);
    Com_RngSharedAdvance();
    snapshot(saved);
    run_steps(first);
    snapshot(end);
    const uint64_t local = Com_RngLocal(COM_RNG_SPRITE)->state;
    Test_Check(Com_RngSharedRead(saved, sizeof saved) == MOTECH_OK && Com_RngSharedStep() == 1, "a snapshot is read back");
    run_steps(second);
    snapshot(again);
    Test_Check(!memcmp(first, second, sizeof first), "a rollback draws the same numbers");
    Test_Check(!memcmp(end, again, sizeof end), "a rollback ends in the same record");
    Test_Check(Com_RngLocal(COM_RNG_SPRITE)->state == local, "a rollback does not move a local generator");

    Test_Check(Com_RngSharedRead(saved, sizeof saved - 1) == MOTECH_ERR_FORMAT, "a wrong size is refused");
    Test_Check(Com_RngSharedRead(saved, 0) == MOTECH_ERR_FORMAT, "an empty read is refused");
    Test_Check(Com_RngSharedRead(saved, SIZE_MAX) == MOTECH_ERR_FORMAT, "a huge size is refused unread");
    Test_Check(Com_RngSharedRead(nullptr, sizeof saved) == MOTECH_ERR_INVALID, "a read without bytes is refused");
    Test_Check(Com_RngSharedWrite(nullptr) == MOTECH_ERR_INVALID, "a write without room is refused");
    snapshot(again);
    Test_Check(!memcmp(end, again, sizeof end), "a refused read changes nothing");
}

/** Local draws never reach the Shared record. */
static void check_isolation(void) {
    uint8_t before[COM_RNG_SNAPSHOT_BYTES], after[COM_RNG_SNAPSHOT_BYTES];
    Com_RngReseed(SEED);
    snapshot(before);
    for (int module = 0; module < COM_RNG_MODULE_COUNT; ++module)
        for (int i = 0; i < LOCAL_DRAWS; ++i)
            (void)motech_rng_next_u32(Com_RngLocal((Com_RngModule)module));
    snapshot(after);
    Test_Check(!memcmp(before, after, sizeof before), "local draws never move the Shared record");
}

int main(void) {
#ifndef _WIN32
    check_unseeded();
#endif
    check_record();
    check_event();
    check_keyed();
    check_rollback();
    check_isolation();
#ifndef _WIN32
    expect_abort(unknown_module, "a number outside the modules stops the program");
    expect_abort(negative_module, "a negative module number stops the program");
#endif
    return 0;
}
