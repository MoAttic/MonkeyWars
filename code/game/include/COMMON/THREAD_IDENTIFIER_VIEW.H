/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_THREAD_IDENTIFIER_VIEW_H
#define COMMON_THREAD_IDENTIFIER_VIEW_H
#include "TYPES.H"
/* Control's thread-id access reads the word following the 20-byte prefix. */
struct ThreadIdentifierView {
    char pad0[20];
    unsigned int threadId;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_THREAD_IDENTIFIER_VIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_THREAD_IDENTIFIER_VIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
