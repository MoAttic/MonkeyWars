#include "PORT/PTR_OPS.H"
#line 1
#ifndef UTIL_MEASUREDRECAT8V2_H
#define UTIL_MEASUREDRECAT8V2_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 8; storage view, complete object unknown. */
struct HeapFirstFreeBlockView { unsigned char padding[8]; void *value; };
#line 6
/* Measured 4-byte access at 4; storage view, complete object unknown. */
struct HeapNextBlockAddressView { unsigned char padding[4]; u32 value; };
/* Measured 4-byte access at 0x10; storage view, complete object unknown. */

/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* Measured 4-byte access at -0x20; storage view, complete object unknown. */
struct HeapAllocationOwnerHeader { void *value; unsigned char trailing[28]; };
#line 14
/* Measured 4-byte access at 0xC; storage view, complete object unknown. */
struct HeapLastFreeBlockView { unsigned char padding[12]; void *value; };
#line 16
/* Measured 4-byte access at 0; storage view, complete object unknown. */
struct HeapPreviousFreeLinkView { void *value; };
#line 18
/* Measured 4-byte access at 4; storage view, complete object unknown. */
struct HeapNextFreeLinkView { unsigned char padding[4]; void *value; };
#line 20
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
