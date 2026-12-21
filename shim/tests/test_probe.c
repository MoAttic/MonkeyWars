/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammo probe: the product leaves it empty and a debug flavour start installs the logging probe only when its switch is
 * set. This test links the debug start (dbg_boot.c) and the switch reader, as the debug flavour does. */
#include "../../code/debug/dbg_public.h"
#include "../../code/debug/dbg_probe.h"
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
    check(Dbg_AmmoProbe == NULL, "the probe is empty at start");
    NATIVE_AMMO_PROBE(0, 5);
    check(seen_slot == -1, "an empty probe calls nothing");

    Dbg_AmmoProbe = remember;
    NATIVE_AMMO_PROBE(2, 7);
    check(seen_slot == 2 && seen_count == 7, "a set probe gets the slot and the count");
    Dbg_AmmoProbe = NULL;

    /* The start without its switch installs nothing. */
    unsetenv("NATIVE_AMMO_LOG");
    Dbg_Boot();
    check(Dbg_AmmoProbe == NULL, "no switch, no probe");

    /* A movie replay shows one frame rate whatever the machine measures. */
    unsetenv("NATIVE_TAS_PLAY");
    Dbg_Boot();
    check(Dbg_RateSource == NULL, "no movie, the counter is measured");
    setenv("NATIVE_TAS_PLAY", "movie.tas", 1);
    Dbg_Boot();
    check(Dbg_RateSource != NULL && Dbg_RateSource() == 60, "a movie replay fixes the rate at 60");
    Dbg_RateSource = NULL;
    unsetenv("NATIVE_TAS_PLAY");

    /* With the switch the probe writes one ammo line per change to stderr. */
    setenv("NATIVE_AMMO_LOG", "1", 1);
    Dbg_Boot();
    check(Dbg_AmmoProbe != NULL, "the switch installs the probe");
    FILE *sink = tmpfile();
    check(sink != NULL, "a scratch file");
    if (sink && Dbg_AmmoProbe) {
        const int saved = dup(STDERR_FILENO);
        fflush(stderr);
        dup2(fileno(sink), STDERR_FILENO);
        Dbg_AmmoProbe(1, 49);
        fflush(stderr);
        dup2(saved, STDERR_FILENO);
        close(saved);
        char line[128] = "";
        rewind(sink);
        check(fgets(line, sizeof line, sink) != NULL, "the probe wrote a line");
        check(strcmp(line, "match: local ammo slot 1 count 49\n") == 0, "the probe line names the slot and count");
    }
    Dbg_AmmoProbe = NULL;

    /* The diagnostics of the shim are probes too: none without their switch, one each with it. */
    unsetenv("NATIVE_TLB_TRACE");
    unsetenv("NATIVE_PI_CUTS");
    unsetenv("NATIVE_LAYOUT_GATE");
    unsetenv("NATIVE_MISSING_SWEEP");
    Dbg_Boot();
    check(!Dbg_TlbProbe && !Dbg_PiCutProbe && !Dbg_UntypedProbe && !Dbg_MissingProbe, "no switch, no diagnostic probe");
    setenv("NATIVE_TLB_TRACE", "1", 1);
    setenv("NATIVE_PI_CUTS", "1", 1);
    setenv("NATIVE_LAYOUT_GATE", "log", 1);
    setenv("NATIVE_MISSING_SWEEP", "1", 1);
    Dbg_Boot();
    check(Dbg_TlbProbe && Dbg_PiCutProbe && Dbg_UntypedProbe && Dbg_MissingProbe, "each switch installs its probe");
    check(Dbg_UntypedProbe("blob", 0x1000) == 1 && Dbg_UntypedProbe("blob", 0x1000) == 1, "an untyped blob is served raw");
    check(Dbg_MissingProbe("symbol") == 1 && Dbg_MissingProbe("symbol") == 1, "the sweep goes on past a missing function");
    setenv("NATIVE_TLB_TRACE", "0", 1);
    Dbg_TlbProbe = NULL;
    Dbg_Boot();
    check(Dbg_TlbProbe == NULL, "a zero switch installs nothing");
    return failures ? 1 : 0;
}
