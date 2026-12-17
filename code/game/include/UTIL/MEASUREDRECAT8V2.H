#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef UTIL_MEASUREDRECAT8V2_H
#define UTIL_MEASUREDRECAT8V2_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 8; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct HeapFirstFreeBlockView { unsigned char padding[8]; N64cGuestPtr value; };
#else
#line 5
struct HeapFirstFreeBlockView { unsigned char padding[8]; void * value; };
#endif
#line 6
/* Measured 4-byte access at 4; storage view, complete object unknown. */
struct HeapNextBlockAddressView { unsigned char padding[4]; u32 value; };
/* Measured 4-byte access at 0x10; storage view, complete object unknown. */

/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* Measured 4-byte access at -0x20; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct HeapAllocationOwnerHeader { N64cGuestPtr value; unsigned char trailing[28]; };
#else
#line 13
struct HeapAllocationOwnerHeader { void * value; unsigned char trailing[28]; };
#endif
#line 14
/* Measured 4-byte access at 0xC; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct HeapLastFreeBlockView { unsigned char padding[12]; N64cGuestPtr value; };
#else
#line 15
struct HeapLastFreeBlockView { unsigned char padding[12]; void * value; };
#endif
#line 16
/* Measured 4-byte access at 0; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct HeapPreviousFreeLinkView { N64cGuestPtr value; };
#else
#line 17
struct HeapPreviousFreeLinkView { void * value; };
#endif
#line 18
/* Measured 4-byte access at 4; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct HeapNextFreeLinkView { unsigned char padding[4]; N64cGuestPtr value; };
#else
#line 19
struct HeapNextFreeLinkView { unsigned char padding[4]; void * value; };
#endif
#line 20
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_UTIL_MEASUREDRECAT8V2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_UTIL_MEASUREDRECAT8V2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
