#ifndef SYSTEM_PACKED_BIT_WORDS_H
#define SYSTEM_PACKED_BIT_WORDS_H
#include "TYPES.H"
/* Consecutive 32-bit storage words used by the scalar bit packer. */
typedef struct { u32 low; u32 high; } PackedBitWords;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
