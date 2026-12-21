#include "PORT/PTR_OPS.H"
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
    u32 reserved0; void *source; u32 size;
#line 12
    u16 page; u8 reservedE[2];
    void *mapping;
#line 14
    void *thread;
#line 15
    void *slot;
#line 16
} ResourcePageJob;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
