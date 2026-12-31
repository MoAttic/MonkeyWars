#include "COMMON/PACKEDMESHMATERIAL.H"
#include "TYPES.H"
#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
#include "stddef.h"

/* Sorts num elements of the given width with a comparator and a swap routine using an iterative quicksort: partitions around the middle element, pushes the larger side onto a 30-entry stack and continues with the smaller, and hands ranges of eight or fewer elements to PpDecom_SelectionSortRange. Written from the classic iterative quicksort structure. */

/* Puts the middle record first and parts the range around it. Gives the first record of the upper part and returns
 * the place of the pivot. */
static char *partition_records(char *lo, char *hi, u32 width, RecordCompareCallback *compare, RecordSwapCallback *swap,
                               char **upper) {
    const u32 size = (u32)((size_t)(hi - lo) / width + 1);
    char *loguy = lo;
    char *higuy = hi + width;
    swap(lo + (size_t)(size / 2) * width, lo);
    for (;;) {
        do {
            loguy += width;
        } while (loguy <= hi && compare(loguy, lo) <= 0);
        do {
            higuy -= width;
        } while (higuy > lo && compare(higuy, lo) >= 0);
        if (higuy < loguy) {
            break;
        }
        swap(loguy, higuy);
    }
    swap(lo, higuy);
    *upper = loguy;
    return higuy;
}

void PpDecom_QuickSortRecords(char *base, u32 num, u32 width, RecordCompareCallback *compare, RecordSwapCallback *swap) {
    char *lo;
    char *hi;
    char *loguy;
    char *higuy;
    char *lostk[30];
    char *histk[30];
    s32 stkptr;

    if (num < 2 || width == 0) {
        return;
    }
    stkptr = 0;
    lo = base;
    hi = base + (size_t)width * (num - 1);
recurse:
    if ((u32)((size_t)(hi - lo) / width + 1) <= 8) {
        PpDecom_SelectionSortRange(lo, hi, (s32)width, compare, swap);
    } else {
        higuy = partition_records(lo, hi, width, compare, swap, &loguy);
        if (higuy - 1 - lo >= hi - loguy) {
            if (lo + width < higuy) {
                lostk[stkptr] = lo;
                histk[stkptr] = higuy - width;
                ++stkptr;
            }
            if (loguy < hi) {
                lo = loguy;
                goto recurse;
            }
        } else {
            if (loguy < hi) {
                lostk[stkptr] = loguy;
                histk[stkptr] = hi;
                ++stkptr;
            }
            if (lo + width < higuy) {
                hi = higuy - width;
                goto recurse;
            }
        }
    }
    --stkptr;
    if (stkptr >= 0) {
        lo = lostk[stkptr];
        hi = histk[stkptr];
        goto recurse;
    }
}

/* Sorts fixed-stride records by selecting a maximum and swapping it to the end. */
void PpDecom_SelectionSortRange(char *firstRecord, char *lastRecord, s32 width, RecordCompareCallback *compareRecords, RecordSwapCallback *swapRecords) {
    char *candidateRecord;
    char *scanRecord;
    char *greatestRecord;
    char *unsortedLastRecord;
    unsortedLastRecord = lastRecord;
    if (firstRecord < unsortedLastRecord) {
        scanRecord = firstRecord + width;
        do {
            do { greatestRecord = firstRecord; } while (0);
            if (unsortedLastRecord >= scanRecord) {
                candidateRecord = scanRecord;
                do {
                    if (compareRecords(candidateRecord, greatestRecord) > 0) {
                        greatestRecord = scanRecord;
                    }
                    scanRecord += width;
                    candidateRecord = scanRecord;
                } while (unsortedLastRecord >= scanRecord);
            }
            swapRecords(greatestRecord, unsortedLastRecord);
            unsortedLastRecord -= width;
            scanRecord = firstRecord + width;
        } while (firstRecord < unsortedLastRecord);
    }
}
