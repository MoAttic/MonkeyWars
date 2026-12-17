#ifndef SYSTEM_PACKED_BIT_WORDS_H
#define SYSTEM_PACKED_BIT_WORDS_H
#include "TYPES.H"
/* Consecutive 32-bit storage words used by the scalar bit packer. */
typedef struct { u32 low; u32 high; } PackedBitWords;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_PACKED_BIT_WORDS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_PACKED_BIT_WORDS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
