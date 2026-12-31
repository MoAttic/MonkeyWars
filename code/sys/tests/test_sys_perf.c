/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The performance log (sys/sys_perf.h): the status parser, the switch that keeps a run with the log off silent, and the
 * line of a second at 984 Hz and 37 Hz from made up times. */
#include "sys/sys_perf.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void check(bool ok, const char *what) {
    if (!ok) {
        (void)printf("FAIL: %s\n", what);
        ++failures;
    }
}

/* Feeds one second of evenly spaced iterations from start, the last one exactly a second after it. */
static void one_second(uint64_t start, uint64_t hz) {
    Sys_PerfSet(true);
    for (uint64_t i = 0; i <= hz; ++i) {
        Sys_PerfNotePicture(&(SysPerfPicture){.passes = 3, .batches = 41, .vertices = 1999, .indices = 2997});
        Sys_PerfFrame(start + (i * UINT64_C(1000000000) + hz - 1) / hz);
    }
    Sys_PerfSet(false);
}

static void check_parser(void) {
    unsigned long long rss = 0, peak = 0;
    const char *status = "Name:\tmonkeywars\nVmHWM:\t  151552 kB\nVmRSS:\t  130048 kB\nThreads:\t9\n";
    check(Sys_PerfParseStatus(status, &rss, &peak), "a status text with both memory lines parses");
    check(rss == 130048 && peak == 151552, "the resident set and the peak are read in KiB");
    static const char *const bad[] = {
        "Name:\tx\nVmRSS:\t 12 kB\n",
        "VmHWM: kB\nVmRSS: kB\n",
        "VmHWM: 1 kB\nVmRSS:\t-5 kB\n",
        "VmHWM: 1 kB\nVmRSS: +5 kB\n",
        "VmHWM: 1 kB\nVmRSS:\n5 kB\n",
        "VmHWM: 1 kB\nVmRSS: 99999999999999999999999 kB\n",
        "",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        check(!Sys_PerfParseStatus(bad[i], &rss, &peak), bad[i]);
    check(!Sys_PerfParseStatus(nullptr, &rss, &peak), "no text is refused");
    check(!Sys_PerfParseStatus(status, nullptr, &peak) && !Sys_PerfParseStatus(status, &rss, nullptr),
          "no room for a number is refused");
}

int main(void) {
    check_parser();

    static char log[4096];
    FILE *captured = freopen("sys_test_perf.log", "w+", stderr);
    check(captured != nullptr, "the log is captured");
    if (!captured)
        return 1;

    Sys_PerfSet(false);
    check(!Sys_PerfEnabled(), "the log starts off");
    Sys_PerfFrame(1000);
    Sys_PerfNotePicture(&(SysPerfPicture){.passes = 3});
    Sys_PerfFrame(2000000000);
    check(ftell(captured) == 0, "a log that is off prints nothing");

    /* A clock that steps back starts a new second and counts nothing. */
    Sys_PerfSet(true);
    check(Sys_PerfEnabled(), "Sys_PerfSet(true) turns the log on");
    Sys_PerfNotePicture(nullptr);
    Sys_PerfFrame(UINT64_C(5000000000));
    Sys_PerfFrame(UINT64_C(1000000000));
    Sys_PerfFrame(UINT64_C(1500000000));
    check(ftell(captured) == 0, "a step back is no second");
    Sys_PerfSet(false);

    one_second(0, 984);
    one_second(UINT64_C(7000000000), 37);

    check(fflush(captured) == 0 && fseek(captured, 0, SEEK_SET) == 0, "the capture rewinds");
    log[fread(log, 1, sizeof log - 1, captured)] = '\0';
    check(strstr(log, "t=1 pictures=984 fps=984.0 ms_avg=1.02 ms_p99=1.02 ms_max=1.02 passes=") != nullptr,
          "a second at 984 Hz, also from time zero");
    check(strstr(log, "t=1 pictures=37 fps=37.0 ms_avg=27.03 ms_p99=27.03 ms_max=27.03 passes=") != nullptr,
          "a second at 37 Hz");
    check(strstr(log, "batches=41.0 vertices=1999 indices=2997") != nullptr, "what one picture asked");
    check(remove("sys_test_perf.log") == 0, "the log is removed");
    return failures ? 1 : 0;
}
