/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A bad array index stops a player program. cmake/safety.cmake builds this once for each player target, with the flags of
 * that target. The last element of each array reads and the place behind it raises a signal, which the test catches. */
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>

enum { ROOM = 4, LAST = 13 };

/** A record whose array is followed by a field, so that the place behind the array is valid memory. */
typedef struct Record {
    int items[ROOM];
    int behind;
} Record;

/** A record that ends in an array of one element. That is no table of unknown length. */
typedef struct Tail {
    int before[ROOM];
    int last[1];
} Tail;

static sigjmp_buf back;

static void on_trap([[maybe_unused]] int number) {
    siglongjmp(back, 1);
}

static int from_record(size_t index) {
    static const Record record = {{10, 11, 12, LAST}, 0};
    return record.items[index];
}

static int from_tail(size_t index) {
    static const Tail tail = {{10, 11, 12, 13}, {LAST}};
    return tail.last[index];
}

/** Tells whether the read of one index raises the trap. */
static bool traps(int (*fetch)(size_t index), size_t index, int *value) {
    volatile size_t hidden = index; /* the compiler must not know the index */
    if (sigsetjmp(back, 1) != 0)
        return true;
    *value = fetch(hidden);
    return false;
}

static bool proves(const char *name, int (*fetch)(size_t index), size_t room) {
    int value = 0;
    const bool reads = !traps(fetch, room - 1, &value) && value == LAST;
    const bool stops = traps(fetch, room, &value);
    (void)printf("%s: the last element %s, the place behind it %s\n", name, reads ? "reads" : "FAILS", stops ? "traps" : "DOES NOT TRAP");
    return reads && stops;
}

int main(void) {
    static const int signals[] = {SIGILL, SIGTRAP}; /* x86 raises the first, 64 bit Arm the second */
    for (size_t i = 0; i < sizeof signals / sizeof signals[0]; i++) {
        struct sigaction action = {.sa_handler = on_trap};
        if (sigaction(signals[i], &action, nullptr) != 0)
            return 1;
    }
    const bool record = proves("an array inside a record", from_record, ROOM);
    const bool tail = proves("an array of one at the end of a record", from_tail, 1);
    return record && tail ? 0 : 1;
}
