#ifndef COMMON_H
#define COMMON_H
#include <stdint.h>
#include <string.h>

#include "TYPES.H"

/**
 * Decodes a float stored as its high 16 bits.
 * @param encoded The stored half word, only its low 16 bits are read.
 * @return The float whose high half is the stored word and whose low half is zero.
 */
static inline f32 Menu_ExpandFloatHighWord(s32 encoded) {
    const uint32_t bits = ((uint32_t)encoded & 0xFFFFu) << 16u;
    f32 value;
    memcpy(&value, &bits, sizeof value);
    return value;
}
#define RW_BITS_TO_FLOAT Menu_ExpandFloatHighWord
#endif
