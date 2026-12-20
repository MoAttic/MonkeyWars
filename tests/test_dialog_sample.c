/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <string.h>

/* Read the placed data through its object representation, as the image generator does. */
extern unsigned char dialogSampleBytes[24] __asm__("g_GAudiopitchratiocurveWords3") __attribute__((aligned(1)));

int main(void)
{
    static const unsigned char expected[] = {
        0x60, 0x0d, 0x0d, 0x80, 0x70, 0x0d, 0x0d, 0x80,
        0x60, 0xc0, 0x10, 0x80, 0x40, 0x3f, 0x00, 0x00,
        0xc1, 0xd1, 0x8b, 0x3f, 0xa9, 0xad, 0x8b, 0x3f,
    };
    if (memcmp(dialogSampleBytes, expected, sizeof expected) != 0) {
        fputs("Dialog sample image has incorrect field bytes.\n", stderr);
        return 1;
    }
    return 0;
}
