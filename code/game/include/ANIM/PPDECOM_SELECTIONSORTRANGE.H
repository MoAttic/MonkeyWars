#ifndef ANIM_PPDECOM_SELECTIONSORTRANGE_H
#define ANIM_PPDECOM_SELECTIONSORTRANGE_H
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern void PpDecom_SelectionSortRange(char *lo, char *hi, s32 width, s32 (*compare)(void *, void *), void (*swap)(void *, void *));
#else
extern void PpDecom_SelectionSortRange(u32 lo, u32 hi, s32 width, s32 (*compare)(u32, u32), void (*swap)(u32, u32));
#endif
#endif
