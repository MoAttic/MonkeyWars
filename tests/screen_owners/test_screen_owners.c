/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_screen_owners.c
 * @brief Every owner number names one screen. Two branches that take the same free number fail here once both are in.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "test_check.h"

/** One owner number, as a header or the table of the option pages gives it. */
typedef struct Owner {
    const char *name, *file;
    int number;
} Owner;

static const Owner k_owners[] = {
#include "screen_owners.inc"
};
enum { OWNERS = sizeof k_owners / sizeof k_owners[0] };

/** The screens there were when this test was written. Fewer means that the list no longer finds them. */
enum { OWNERS_LEAST = 55 };

/** Tells whether two names stand for one screen on purpose: the climb list takes the place of the Trials submenu. */
static bool one_screen(const char *a, const char *b) {
    static const char list[] = "CLIMB_OWNER_LIST", submenu[] = "TRIALS_OWNER_SUBMENU";
    return (strcmp(a, list) == 0 && strcmp(b, submenu) == 0) || (strcmp(a, submenu) == 0 && strcmp(b, list) == 0);
}

/** Tells whether the list holds a name. */
static bool listed(const char *name) {
    for (size_t i = 0; i < OWNERS; i++) {
        if (strcmp(k_owners[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

/** Checks that no two screens share a number, and that the list reaches each way a number is written. */
int main(void) {
    int shared = 0;
    for (size_t i = 0; i < OWNERS; i++) {
        for (size_t k = i + 1; k < OWNERS; k++) {
            if (k_owners[i].number == k_owners[k].number && !one_screen(k_owners[i].name, k_owners[k].name)) {
                (void)fprintf(stderr, "%d is %s of %s and %s of %s\n", k_owners[i].number, k_owners[i].name, k_owners[i].file,
                              k_owners[k].name, k_owners[k].file);
                shared++;
            }
        }
    }
    Test_Check(OWNERS >= OWNERS_LEAST, "the list holds the screens of every header");
    Test_Check(listed("TITLE_OWNER_UNPACK_WIPE") && listed("CLIMB_OWNER_OFFER") && listed("RESULTS_OWNER_WIPE") &&
                   listed("PAK_BOOT_OWNER") && listed("BADGES_OWNER") && listed("MATCH_SCREEN_OPTIONS") &&
                   listed("OPT_PAGE_CREDITS") && listed("Video options") && listed("TEAM_SELECT_OWNER"),
               "sweeps, climb pages, enums, defines and option pages are all in it");
    Test_Check(shared == 0, "every owner number is used once");
    return 0;
}
