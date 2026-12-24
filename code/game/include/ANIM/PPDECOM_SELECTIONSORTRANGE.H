#ifndef ANIM_PPDECOM_SELECTIONSORTRANGE_H
#define ANIM_PPDECOM_SELECTIONSORTRANGE_H
#include "TYPES.H"
extern void PpDecom_SelectionSortRange(char *lo, char *hi, s32 width, RecordCompareCallback *compare, RecordSwapCallback *swap);
extern void PpDecom_QuickSortRecords(char *base, u32 num, u32 width, RecordCompareCallback *compare, RecordSwapCallback *swap);
#endif
