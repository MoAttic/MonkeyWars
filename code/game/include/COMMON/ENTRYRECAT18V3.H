#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ENTRYRECAT18V3_H
#define COMMON_ENTRYRECAT18V3_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct CacheEvictionEntry;
struct CacheEvictionEntry {
    char pad0[0xC];
    s32 flags;
    s32 stamp;
    s32 pad14;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 12
    struct CacheEvictionEntry *next;
#endif
#line 13
};

struct EntryList;
struct CacheEvictionEntry;

struct HeapArena_Heap;
typedef struct HeapArena_Heap HeapArena_Heap;

struct EntryList;
typedef struct EntryList EntryList;


struct CacheHashEntry;
typedef struct CacheHashEntry CacheHashEntry;

struct HeapArenaBlock;
struct HeapArenaBlock {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 30
    struct HeapArenaBlock *prev;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 31
    struct HeapArenaBlock *next;
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev_phys;
#else
#line 32
    struct HeapArenaBlock *prev_phys;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next_phys;
#else
#line 33
    struct HeapArenaBlock *next_phys;
#endif
#line 34
    s32 offset;
    s32 size;
    u8 allocationPadding[8];
};

struct HeapArenaBlock;
typedef struct HeapArenaBlock HeapArenaBlock;

struct HeapArena_Entryrecat18v3;
struct HeapArena_Entryrecat18v3 {
    s32 reservedWord0;
    s32 reservedWord4;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 46
    HeapArenaBlock *head;
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 47
    HeapArenaBlock *tail;
#endif
#line 48
};

struct CacheHashEntry;
struct CacheHashEntry {
    u32 key;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value;
#else
#line 53
    struct ResourceLoadRequest *value;
#endif
#line 54
    s32 index;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 55
    struct CacheHashEntry *next;
#endif
#line 56
};




struct HeapFreeBlockList;
typedef struct HeapFreeBlockList HeapFreeBlockList;


struct HeapAllocationBlock;
struct HeapAllocationBlock {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prevFree;
#else
#line 67
    struct HeapAllocationBlock *prevFree;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nextFree;
#else
#line 68
    struct HeapAllocationBlock *nextFree;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 69
    struct HeapAllocationBlock *prev;
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 70
    struct HeapAllocationBlock *next;
#endif
#line 71
    u32 size;
    u32 free;
    u8 reserved18[8];
    u8 data[1]; /* +0x20: allocation payload */
};

struct CacheEvictionEntry;
typedef struct CacheEvictionEntry CacheEvictionEntry;


struct HeapArenaBlock;
struct HeapArena_Heap;





struct Heap;


struct HeapAllocationBlock;
struct HeapFreeBlockList;


struct HeapArena_Entryrecat18v3;
typedef struct HeapArena_Entryrecat18v3 HeapArena_Entryrecat18v3;



struct HeapAllocationBlock;
typedef struct HeapAllocationBlock HeapAllocationBlock;








extern s32 g_resourceLoadIdlePriority;
extern s32 g_resourceLoadPriorityBoost;
extern s32 g_resourceLoadIdlePriority;

extern s32 g_resourceHashIndexMask;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resourceHashBuckets;
#else
#line 195
extern CacheHashEntry *g_resourceHashBuckets;
#endif
extern s32 g_resourceHashInitialized;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ENTRYRECAT18V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ENTRYRECAT18V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
