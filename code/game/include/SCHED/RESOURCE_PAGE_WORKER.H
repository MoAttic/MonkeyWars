#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SCHED_RESOURCE_PAGE_WORKER_H
#define SCHED_RESOURCE_PAGE_WORKER_H
#include "TYPES.H"
#include "COMMON/OWNERRECAT8V2.H"
typedef struct ResourcePageThread {
    u8 reserved0[0x12]; s16 state;
    u8 reserved14[3]; u8 slot;
    u8 reserved18[0x108]; u32 message, address;
} ResourcePageThread;
typedef struct ResourcePageJob {
#if __SIZEOF_POINTER__ > 4
    u32 reserved0; N64cGuestPtr source; u32 size;
#else
#line 11
    u32 reserved0; u8 *source; u32 size;
#endif
#line 12
    u16 page; u8 reservedE[2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mapping;
#else
#line 13
    ResourcePageMapping *mapping;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thread;
#else
#line 14
    ResourcePageThread *thread;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slot;
#else
#line 15
    u8 *slot;
#endif
#line 16
} ResourcePageJob;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCHED_RESOURCE_PAGE_WORKER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCHED_RESOURCE_PAGE_WORKER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
