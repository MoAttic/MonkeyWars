#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CTX_H
#define COMMON_CTX_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct OsThreadQueueNode;
struct OsThreadQueueNode {
    s32 runQueueNextWord;
    s32 priority;
    void *queue;
#line 10
    void *next;
#line 11
    u16 state;
};





struct Ctx;
typedef struct Ctx Ctx;

struct Ctx;
struct Ctx {
    void *cur;
#line 24
    s32 f4;
};



struct OsThreadQueueNode;
typedef struct OsThreadQueueNode OsThreadQueueNode;


#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
