#ifndef DEFS_DEFS_H
#define DEFS_DEFS_H
#include "SYSTEM/DEFS.H"
extern s32 Defs_FindSortedGroupRange(u32 *, s32, u32 group, s32 *, s32 *last);
extern int Defs_GetBitArrayByteCount(int);
extern void Defs_ToggleBit(u8 *, s32);
extern f32 Defs_CosineEase(f32 fraction);
extern s32 Defs_ReadResourceWord(s32);
#endif
