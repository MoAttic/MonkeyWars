/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_RESOURCE_UNPACK_H
#define COMMON_RESOURCE_UNPACK_H
#include "TYPES.H"
/* Bound to the shim's hand-written RNC codecs by shim-bindings.txt. */
void Pack_GuestRnc1Unpack(const void *packed, void *output, s32 packedSize, s32 outputSize);
s32 Pack_GuestRnc2Unpack();
#endif
