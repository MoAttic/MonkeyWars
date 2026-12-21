/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_THREAD_IDENTIFIER_VIEW_H
#define COMMON_THREAD_IDENTIFIER_VIEW_H
#include "TYPES.H"
/* Control's thread-id access reads the word following the 20-byte prefix. */
struct ThreadIdentifierView {
    char pad0[20];
    unsigned int threadId;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
