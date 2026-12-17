#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_CTX_H
#define COMMON_CTX_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct OsThreadQueueNode;
struct OsThreadQueueNode {
    s32 runQueueNextWord;
    s32 priority;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 9
    void *queue;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 10
    struct OsThreadQueueNode *next;
#endif
#line 11
    u16 state;
};





struct Ctx;
typedef struct Ctx Ctx;

struct Ctx;
struct Ctx {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cur;
#else
#line 23
    OSMesgQueue *cur;
#endif
#line 24
    s32 f4;
};



struct OsThreadQueueNode;
typedef struct OsThreadQueueNode OsThreadQueueNode;


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_CTX_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_CTX_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
