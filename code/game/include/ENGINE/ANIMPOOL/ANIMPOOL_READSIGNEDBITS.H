#ifndef ENGINE_ANIMPOOL_ANIMPOOL_READSIGNEDBITS_H
#define ENGINE_ANIMPOOL_ANIMPOOL_READSIGNEDBITS_H
#include "TYPES.H"
#include "COMMON/OBJRECAT5F14.H"

void AnimPool_InitializeBitReader(BitReader *reader, void *data);
s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bitCount);
#endif
