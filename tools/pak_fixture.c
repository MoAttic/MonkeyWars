/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Writes a Controller Pak card file whose players hold seeded badges, for the menu captures of any build.
 *
 * Usage: pak_fixture SEED CARD.mpk
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../code/input/in_pak_seed.h"

/**
 * Writes the card of one seed.
 *
 * @param argc Argument count.
 * @param argv The seed and the file to write.
 * @return 0 when the whole card was written, 1 for a file error, 2 for a bad command line.
 */
int main(int argc, char **argv) {
    static uint8_t image[IN_CPAK_BYTES];
    char *end = nullptr;
    errno = 0;
    const unsigned long seed = argc == 3 ? strtoul(argv[1], &end, 10) : 0;
    const bool unread = !end || *end || errno;
    const bool outside = unread || seed < 1 || seed > UINT32_MAX;
    if (outside || argv[1][0] < '0' || argv[1][0] > '9') {
        (void)fprintf(stderr, "usage: pak_fixture SEED CARD.mpk, SEED from 1 to %lu\n", (unsigned long)UINT32_MAX);
        return 2;
    }
    IN_PakSeedCard(image, (uint32_t)seed);
    FILE *out = fopen(argv[2], "wb");
    const bool written = out && fwrite(image, 1, sizeof image, out) == sizeof image;
    if (!out || fclose(out) || !written) {
        (void)fprintf(stderr, "pak_fixture: cannot write %s: %s\n", argv[2], strerror(errno));
        return 1;
    }
    return 0;
}
