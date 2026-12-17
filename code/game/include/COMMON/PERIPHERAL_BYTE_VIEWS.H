/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_PERIPHERAL_BYTE_VIEWS_H
#define COMMON_PERIPHERAL_BYTE_VIEWS_H
#include "TYPES.H"
typedef struct ReadWordByte {
    s32 word;
    u8 byte, value;
} ReadWordByte;
typedef struct PeripheralPortStatusByteView {
    unsigned char padding_0[1];
    u8 statusByte;
} PeripheralPortStatusByteView;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PERIPHERAL_BYTE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PERIPHERAL_BYTE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
