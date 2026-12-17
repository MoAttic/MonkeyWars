/* Independently reconstructed eight-byte audio command storage, MIT.
 * Encoding provenance is recorded in abi.h. */
#ifndef ACMD_H
#define ACMD_H
typedef struct {
    unsigned int w0;
    unsigned int w1;
} Awords;
typedef union {
    Awords words;
    long long int force_union_align;
} Acmd;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("PORT/GUEST_CHECKS/INCLUDE_ACMD_H.H")
#include "PORT/GUEST_CHECKS/INCLUDE_ACMD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
