/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The performance log (sys/sys_perf.h): the status parser and the switch that keeps a run with the
 * log off silent. */
#include "sys/sys_perf.h"
#include <stdio.h>
#include <string.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    unsigned long long rss = 0, peak = 0;
    const char *status =
        "Name:\tmonkeywars\nVmHWM:\t  151552 kB\nVmRSS:\t  130048 kB\nThreads:\t9\n";
    check(Sys_PerfParseStatus(status, &rss, &peak), "a status text with both memory lines parses");
    check(rss == 130048 && peak == 151552, "the resident set and the peak are read in KiB");
    check(!Sys_PerfParseStatus("Name:\tx\nVmRSS:\t 12 kB\n", &rss, &peak),
          "a status text without the peak is refused");
    check(!Sys_PerfParseStatus("VmHWM: kB\nVmRSS: kB\n", &rss, &peak),
          "memory lines without numbers are refused");
    check(!Sys_PerfParseStatus(nullptr, &rss, &peak), "no text is refused");

    Sys_PerfSet(false);
    check(!Sys_PerfEnabled(), "the log starts off");
    Sys_PerfFrame(1000);
    Sys_PerfNotePicture(&(SysPerfPicture){.passes = 3});
    Sys_PerfFrame(2000000000);
    Sys_PerfSet(true);
    check(Sys_PerfEnabled(), "Sys_PerfSet(true) turns the log on");
    Sys_PerfFrame(5);
    Sys_PerfSet(false);
    check(!Sys_PerfEnabled(), "Sys_PerfSet(false) turns the log off");
    return failures ? 1 : 0;
}
