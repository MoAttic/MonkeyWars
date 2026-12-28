#include "PORT/PTR_OPS.H"
#line 1
#ifndef TEXTURE_CACHE_RECYCLELOADREQUEST_H
#define TEXTURE_CACHE_RECYCLELOADREQUEST_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct EntryList {
    s32 pad0;
    void *first;
#line 8
};

extern void Cache_RecycleLoadRequest(s32 unused0, void *request);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
