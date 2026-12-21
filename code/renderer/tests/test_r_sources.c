/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest triangle source count (renderer/r_sources.h): a list's triangle commands as the RSP runs them, with nested
 * calls, segment addresses, branches and the command budget, and the counts kept per source file. */
#include "renderer/r_sources.h"
#include <stdio.h>
#include <string.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

/* Lists in host memory, named by the KSEG0 words 0x80100000 + 0x100 * n. */
static uint32_t lists[8][64];
static void put(int list, int at, uint32_t w0, uint32_t w1) {
    lists[list][at * 2] = w0;
    lists[list][at * 2 + 1] = w1;
}
static const void *resolve(void *user, uint32_t word) {
    (void)user;
    const uint32_t n = (word - 0x80100000u) / 0x100u;
    return word >= 0x80100000u && n < 8 && !(word & 0xFFu) ? lists[n] : NULL;
}

int main(void) {
    memset(lists, 0, sizeof lists);
    uint32_t segments[16] = {0};
    /* list 1: a G_TRI1, a G_TRI2 and a G_QUAD, then G_ENDDL */
    put(1, 0, 0x05000000u, 0);
    put(1, 1, 0x06000000u, 0);
    put(1, 2, 0x07000000u, 0);
    put(1, 3, 0xDF000000u, 0);
    check(R_SourceListTriangles(lists[1], segments, resolve, NULL, 1000) == 5, "a G_TRI1 counts one, G_TRI2 and G_QUAD two");
    /* list 0: a call to list 1, a segment 6 call to list 2 (segment 6 loaded at list 2), a G_TRI1, then G_ENDDL */
    put(0, 0, 0xDE000000u, 0x80100100u);
    put(0, 1, 0xDE000000u, 0x06000000u);
    put(0, 2, 0x05000000u, 0);
    put(0, 3, 0xDF000000u, 0);
    put(2, 0, 0x06000000u, 0);
    put(2, 1, 0xDF000000u, 0);
    check(R_SourceListTriangles(lists[0], segments, resolve, NULL, 1000) == 6,
          "a call into an unloaded segment counts nothing");
    segments[6] = 0x80100200u;
    check(R_SourceListTriangles(lists[0], segments, resolve, NULL, 1000) == 8,
          "nested and segmented calls count their triangles");
    /* list 3: a branch to list 1 ends the list there, and nothing after the branch runs */
    put(3, 0, 0x05000000u, 0);
    put(3, 1, 0xDE010000u, 0x80100100u);
    put(3, 2, 0x06000000u, 0);
    put(3, 3, 0xDF000000u, 0);
    check(R_SourceListTriangles(lists[3], segments, resolve, NULL, 1000) == 6, "a branch goes on in its target");
    put(3, 1, 0xDE010000u, 0x07000000u);
    check(R_SourceListTriangles(lists[3], segments, resolve, NULL, 1000) == 1, "an unloaded branch ends the scan");
    check(R_SourceListTriangles(lists[1], segments, resolve, NULL, 2) == 3, "the scan stops at its command budget");
    put(3, 1, 0xDE010000u, 0x01000000u);
    check(R_SourceListTriangles(lists[3], segments, resolve, NULL, 1000) == 1,
          "a branch into an unloaded segment ends the scan without advancing a null pointer");
    /* list 4 calls itself: the depth bound stops it */
    put(4, 0, 0x05000000u, 0);
    put(4, 1, 0xDE000000u, 0x80100400u);
    put(4, 2, 0xDF000000u, 0);
    check(R_SourceListTriangles(lists[4], segments, resolve, NULL, 100000) == 9, "a list calling itself stops at eight levels");
    /* counts per source file */
    R_SourceReset();
    R_SourceTriangles(2, "src/a.c");
    R_SourceTriangles(1, "src/a.c");
    R_SourceCall(0x01000000u, "src/b.c"); /* segment 1 not loaded: a call with no triangles reached */
    unsigned long calls = 0, direct = 0, called = 0;
    check(R_SourceCounts("src/a.c", &calls, &direct, &called) && calls == 0 && direct == 3 && called == 0,
          "triangle commands written directly count to their file");
    check(R_SourceCounts("src/b.c", &calls, &direct, &called) && calls == 1 && called == 0,
          "a call counts to the file that made it");
    check(!R_SourceCounts("src/c.c", &calls, &direct, &called), "a file that reported nothing has no counts");
    if (failures)
        return 1;
    puts("r_sources: ok");
    return 0;
}
