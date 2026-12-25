/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_MODEL_BONE_FLAGS_H
#define COMMON_MODEL_BONE_FLAGS_H

/* Model section 5 keeps this flag byte in cartridge bit order.
 * Impact twist requires kind 1 in bits 7:6 and zero sway in bits 1:0. */
static inline int ModelBoneFlags_AllowImpactTwist(unsigned char flags) {
    return ((unsigned int)flags & 0xc3U) == 0x40U;
}

#endif
