#ifndef ANIM_PPDECOM_SELECTIONSORTRANGE_H
#define ANIM_PPDECOM_SELECTIONSORTRANGE_H
#include "TYPES.H"
extern void PpDecom_SelectionSortRange(char *lo, char *hi, s32 width, s32 (*compare)(void *, void *), void (*swap)(void *, void *));
#endif
