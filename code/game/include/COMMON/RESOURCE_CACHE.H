#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESOURCE_CACHE_H
#define COMMON_RESOURCE_CACHE_H
#include "COMMON/MANAGER.H"
#include "TYPES.H"
struct ResLink {
    s32 reservedWord0;
    s32 reservedWord4;
    s32 reservedWord8;
    s32 reservedWordC;
    s32 owner;
    s32 reservedWord14;
    s32 reservedWord18;
    s32 reservedWord1C;
    s32 reservedWord20;
    void *nextLink;
    void *prevLink;
};
struct ResMgr {
    void *nodes;
#line 22
    void *slots;
#line 23
    s32 reservedWord8;
    void *links;
#line 25
    IntrusiveList entries;
    IntrusiveList recent;
    s32 enabled0;
    s32 enabled1;
    s32 reservedWord40;
    s32 reservedWord44;
    s32 selected;
    u32 reservedWord4C;
    IntrusiveList freeLinks;
    IntrusiveList listBAC;
    IntrusiveList listBC0;
    s32 reservedWordBD4;
    s32 reservedWordBD8;
    s32 count;
    s32 reservedWordC1C;
    s32 stamp;
};
#if defined(__has_include)
#endif
#endif
