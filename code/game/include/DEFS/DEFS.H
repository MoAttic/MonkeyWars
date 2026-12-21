#ifndef DEFS_DEFS_H
#define DEFS_DEFS_H
#include "SYSTEM/DEFS.H"
extern s32 Defs_FindSortedGroupRange(u32 *, s32, u32 group, s32 *, s32 *last);
extern int Defs_GetBitArrayByteCount(int);
extern void Defs_ToggleBit(s32, s32);
extern f32 Defs_CosineEase(f32 fraction);
extern int Defs_IsAddressInBufferRanges(const void *pointer);
extern void Defs_NoOperation(void);
extern void Defs_FormatIntegerValue(char *buffer, const char *format, s32 value);
extern void Defs_FormatSingleInteger(char *buffer, const char *format, s32 value);
extern void Defs_FormatThreeIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c);
extern void Defs_FormatFourIntegers(char *buffer, const char *format, s32 a, s32 b, s32 c, s32 d);
extern s32 Defs_ReadResourceWord(s32);
#endif
