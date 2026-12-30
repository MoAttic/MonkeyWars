#include "PORT/PTR_OPS.H"
#line 1
#ifndef SYSTEM_DEFS_H
#define SYSTEM_DEFS_H
#include "TYPES.H"
#include "COMMON/LIGHTDATA.H"
/* Text formatting helpers: each passes its arguments on to sprintf unchanged. */
extern s32 Defs_FindSortedGroupRange(u32 *sortedGroups, s32 count, u32 group, s32 *first, s32 *last);
#if defined(__has_include)
#endif
/* end of guest layout checks */

s32 Defs_CompareMemory(u8 *leftBytes, u8 *rightBytes, s32 byteCount);
s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
void Defs_MoveMemory(u8 *split, u8 *source, s32 byteCount);
void Defs_SetBitValue(u8 *bitArray, s32 index, s32 found);
void Defs_SetupPointLights(char *view);
s32 Defs_TestBit(void *bitArray, s32 index);
#endif
