/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fault record (os_fault_frame.c) in a build with RAGE_DEBUG_SWITCHES off: no file is ever written. */
#include "n64c_host.h"

#if defined(__linux__) || defined(_WIN32)
void n64c_fault_frame_record(const void *info, const void *context)
{
    (void)info;
    (void)context;
}
#endif
