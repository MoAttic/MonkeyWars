/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammo probe: the product leaves it empty and a debug flavour start installs the logging probe only when its switch is
 * set. This test links the debug start (n64c_debug_boot.c) and the switch reader, as the debug flavour does. */
#include "../debug/n64c_debug.h"
#include "../debug/n64c_probe.h"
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
    check(n64c_ammo_probe == NULL, "the probe is empty at start");
    N64C_AMMO_PROBE(0, 5);
    check(seen_slot == -1, "an empty probe calls nothing");

    n64c_ammo_probe = remember;
    N64C_AMMO_PROBE(2, 7);
    check(seen_slot == 2 && seen_count == 7, "a set probe gets the slot and the count");
    n64c_ammo_probe = NULL;

    /* The start without its switch installs nothing. */
    unsetenv("N64C_AMMO_LOG");
    n64c_debug_boot();
    check(n64c_ammo_probe == NULL, "no switch, no probe");

    /* A movie replay shows one frame rate whatever the machine measures. */
    unsetenv("N64C_TAS_PLAY");
    n64c_debug_boot();
    check(n64c_rate_source == NULL, "no movie, the counter is measured");
    setenv("N64C_TAS_PLAY", "movie.tas", 1);
    n64c_debug_boot();
    check(n64c_rate_source != NULL && n64c_rate_source() == 60, "a movie replay fixes the rate at 60");
    n64c_rate_source = NULL;
    unsetenv("N64C_TAS_PLAY");

    /* With the switch the probe writes one ammo line per change to stderr. */
    setenv("N64C_AMMO_LOG", "1", 1);
    n64c_debug_boot();
    check(n64c_ammo_probe != NULL, "the switch installs the probe");
    FILE *sink = tmpfile();
    check(sink != NULL, "a scratch file");
    if (sink && n64c_ammo_probe) {
        const int saved = dup(STDERR_FILENO);
        fflush(stderr);
        dup2(fileno(sink), STDERR_FILENO);
        n64c_ammo_probe(1, 49);
        fflush(stderr);
        dup2(saved, STDERR_FILENO);
        close(saved);
        char line[128] = "";
        rewind(sink);
        check(fgets(line, sizeof line, sink) != NULL, "the probe wrote a line");
        check(strcmp(line, "match: local ammo slot 1 count 49\n") == 0, "the probe line names the slot and count");
    }
    n64c_ammo_probe = NULL;

    /* The diagnostics of the shim are probes too: none without their switch, one each with it. */
    unsetenv("N64C_TLB_TRACE");
    unsetenv("N64C_PI_CUTS");
    unsetenv("N64C_LAYOUT_GATE");
    unsetenv("N64C_MISSING_SWEEP");
    n64c_debug_boot();
    check(!n64c_tlb_probe && !n64c_pi_cut_probe && !n64c_untyped_probe && !n64c_missing_probe, "no switch, no diagnostic probe");
    setenv("N64C_TLB_TRACE", "1", 1);
    setenv("N64C_PI_CUTS", "1", 1);
    setenv("N64C_LAYOUT_GATE", "log", 1);
    setenv("N64C_MISSING_SWEEP", "1", 1);
    n64c_debug_boot();
    check(n64c_tlb_probe && n64c_pi_cut_probe && n64c_untyped_probe && n64c_missing_probe, "each switch installs its probe");
    check(n64c_untyped_probe("blob", 0x1000) == 1 && n64c_untyped_probe("blob", 0x1000) == 1, "an untyped blob is served raw");
    check(n64c_missing_probe("symbol") == 1 && n64c_missing_probe("symbol") == 1, "the sweep goes on past a missing function");
    setenv("N64C_TLB_TRACE", "0", 1);
    n64c_tlb_probe = NULL;
    n64c_debug_boot();
    check(n64c_tlb_probe == NULL, "a zero switch installs nothing");
    return failures ? 1 : 0;
}
