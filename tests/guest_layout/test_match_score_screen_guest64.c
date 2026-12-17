/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match score screen is guest memory. Its player ids and its data word share one union at offset 240. The 64 bit view
   held the data word as a host pointer of 8 bytes, so a read of it joined the first two player ids into one value and the
   match counters were updated through a wild pointer. The data word is 4 bytes, as the guest lays it. */
#include <stdio.h>
#include <stddef.h>

#include "TYPES.H"
#include "COMMON/SETTINGSRECAT24.H"

static int failed;
#define CHECK(what, got, want) \
    do { if ((long)(got) != (long)(want)) { printf("%s: %ld, guest layout %ld\n", what, (long)(got), (long)(want)); failed = 1; } } while (0)

int main(void)
{
    MatchScoreScreen screen;
    (void)screen;
    CHECK("offsetof players", offsetof(MatchScoreScreen, players), 240);
    CHECK("offsetof data", offsetof(MatchScoreScreen, data), 240);
    CHECK("sizeof data", sizeof(screen.data), 4);
    CHECK("offsetof icons", offsetof(MatchScoreScreen, icons), 272);
    CHECK("sizeof MatchScoreScreen", sizeof(MatchScoreScreen), 816);
    return failed;
}
