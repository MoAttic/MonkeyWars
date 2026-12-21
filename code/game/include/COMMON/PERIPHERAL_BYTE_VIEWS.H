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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
