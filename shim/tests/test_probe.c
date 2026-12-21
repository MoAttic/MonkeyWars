/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammo probe: the product leaves it empty and a debug flavour start installs the logging probe only when its switch is
 * set. This test links the debug start (native_debug_boot.c) and the switch reader, as the debug flavour does. */
#include "../../code/debug/native_debug.h"
#include "../../code/debug/native_probe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
static void check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

static int seen_slot = -1, seen_count = -1;
static void remember(int slot, int count)
{
    seen_slot = slot;
    seen_count = count;
}

int main(void)
{
    /* No probe: the call site is a plain comparison. */
    check(native_ammo_probe == NULL, "the probe is empty at start");
    NATIVE_AMMO_PROBE(0, 5);
    check(seen_slot == -1, "an empty probe calls nothing");

    native_ammo_probe = remember;
    NATIVE_AMMO_PROBE(2, 7);
    check(seen_slot == 2 && seen_count == 7, "a set probe gets the slot and the count");
    native_ammo_probe = NULL;

    /* The start without its switch installs nothing. */
    unsetenv("NATIVE_AMMO_LOG");
    native_debug_boot();
    check(native_ammo_probe == NULL, "no switch, no probe");

    /* A movie replay shows one frame rate whatever the machine measures. */
    unsetenv("NATIVE_TAS_PLAY");
    native_debug_boot();
    check(native_rate_source == NULL, "no movie, the counter is measured");
    setenv("NATIVE_TAS_PLAY", "movie.tas", 1);
    native_debug_boot();
    check(native_rate_source != NULL && native_rate_source() == 60, "a movie replay fixes the rate at 60");
    native_rate_source = NULL;
    unsetenv("NATIVE_TAS_PLAY");

    /* With the switch the probe writes one ammo line per change to stderr. */
    setenv("NATIVE_AMMO_LOG", "1", 1);
    native_debug_boot();
    check(native_ammo_probe != NULL, "the switch installs the probe");
    FILE *sink = tmpfile();
    check(sink != NULL, "a scratch file");
    if (sink && native_ammo_probe) {
        const int saved = dup(STDERR_FILENO);
        fflush(stderr);
        dup2(fileno(sink), STDERR_FILENO);
        native_ammo_probe(1, 49);
        fflush(stderr);
        dup2(saved, STDERR_FILENO);
        close(saved);
        char line[128] = "";
        rewind(sink);
        check(fgets(line, sizeof line, sink) != NULL, "the probe wrote a line");
        check(strcmp(line, "match: local ammo slot 1 count 49\n") == 0, "the probe line names the slot and count");
    }
    native_ammo_probe = NULL;

    /* The diagnostics of the shim are probes too: none without their switch, one each with it. */
    unsetenv("NATIVE_TLB_TRACE");
    unsetenv("NATIVE_PI_CUTS");
    unsetenv("NATIVE_LAYOUT_GATE");
    unsetenv("NATIVE_MISSING_SWEEP");
    native_debug_boot();
    check(!native_tlb_probe && !native_pi_cut_probe && !native_untyped_probe && !native_missing_probe, "no switch, no diagnostic probe");
    setenv("NATIVE_TLB_TRACE", "1", 1);
    setenv("NATIVE_PI_CUTS", "1", 1);
    setenv("NATIVE_LAYOUT_GATE", "log", 1);
    setenv("NATIVE_MISSING_SWEEP", "1", 1);
    native_debug_boot();
    check(native_tlb_probe && native_pi_cut_probe && native_untyped_probe && native_missing_probe, "each switch installs its probe");
    check(native_untyped_probe("blob", 0x1000) == 1 && native_untyped_probe("blob", 0x1000) == 1, "an untyped blob is served raw");
    check(native_missing_probe("symbol") == 1 && native_missing_probe("symbol") == 1, "the sweep goes on past a missing function");
    setenv("NATIVE_TLB_TRACE", "0", 1);
    native_tlb_probe = NULL;
    native_debug_boot();
    check(native_tlb_probe == NULL, "a zero switch installs nothing");
    return failures ? 1 : 0;
}
