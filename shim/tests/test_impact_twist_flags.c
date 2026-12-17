/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/MODEL_BONE_FLAGS.H"
#include <stdio.h>

int main(void)
{
    /* Isolate the competing flag patterns at parts 9, 11 and 12. */
    static const unsigned char flags[13] = {
        [1] = 0xc0, [5] = 0x43, [9] = 0x40, [11] = 0x01, [12] = 0x01,
    };

    for (unsigned part = 0; part < sizeof flags; ++part) {
        if (ModelBoneFlags_AllowImpactTwist(flags[part]) != (part == 9)) {
            fprintf(stderr, "unexpected impact twist eligibility for part %u\n", part);
            return 1;
        }
    }
    /* The intervening bits are unrelated to the impact gate. */
    if (!ModelBoneFlags_AllowImpactTwist(0x7c)) {
        fputs("unrelated flag bits suppressed impact twist\n", stderr);
        return 1;
    }
    return 0;
}
