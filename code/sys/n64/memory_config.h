/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_MEMORY_CONFIG_H
#define RWE_MEMORY_CONFIG_H
#include "qcommon/com_public.h"

/* Sample once at boot: allocation, system globals and framebuffer setup must share this value. */
static inline uint32_t N64_RdramBytes(const Com_Cvars *vars) {
    return Com_CvarNumber(vars, "com_expansionPak") != 0 ? UINT32_C(0x800000)
                                                       : UINT32_C(0x400000);
}
#endif
