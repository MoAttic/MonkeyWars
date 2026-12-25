/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Entry of the renderer model suite: runs the one group of checks its argument names.
 */
#include "harness.h"

#include <string.h>

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } groups[] = {
        {"rigging", test_rigging}, {"batching", test_batching}, {"determinism", test_determinism}};
    for (size_t i = 0; argc == 2 && i < sizeof groups / sizeof *groups; ++i)
        if (strcmp(argv[1], groups[i].name) == 0) {
            groups[i].run();
            return 0;
        }
    (void)fprintf(stderr, "usage: %s rigging|batching|determinism\n", argv[0]);
    return 1;
}
