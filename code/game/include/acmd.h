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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
