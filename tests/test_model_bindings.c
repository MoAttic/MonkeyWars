/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Poll 999's model metadata: the animation kind must reach the native lookup as 24000. */
#include "core/n64c_pi.h"
#include "core/n64c_internal.h"
#include <stdint.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    uint32_t words[10];
    static const uint32_t expected[10] = {2, 16, 24, 40, 0, 0, 4, 1, 24000, 0};
    if (argc != 3 || !n64c_pi_open(argv[1])) return 1;
    if (n64c_pi_register(0, sizeof words, N64C_RES_GRAPH, argv[2]) != 0 ||
        native_pi_read(0, words, sizeof words) != 0) return 2;
    for (unsigned i = 0; i < 10; ++i) {
        if (words[i] != expected[i]) {
            fprintf(stderr, "model metadata word %u: got %u, expected %u\n", i, words[i], expected[i]);
            return 3;
        }
    }
    n64c_pi_close();
    puts("model binding animation kind 24000: passed");
    return 0;
}
