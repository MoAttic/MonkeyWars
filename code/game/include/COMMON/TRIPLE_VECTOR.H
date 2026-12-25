#ifndef COMMON_TRIPLE_VECTOR_H
#define COMMON_TRIPLE_VECTOR_H
#include <string.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

/* A Triple holds the three words of a CVector3. These copy the bytes, so neither type is read through the other. */
_Static_assert(sizeof(Triple) == sizeof(CVector3), "a Triple holds one CVector3");

static inline CVector3 Triple_ToVector(Triple words) {
    CVector3 vector;
    memcpy(&vector, &words, sizeof vector);
    return vector;
}

static inline Triple Vector_ToTriple(CVector3 vector) {
    Triple words;
    memcpy(&words, &vector, sizeof words);
    return words;
}
#endif
