#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ENTRYRECAT18V3_H
#define COMMON_ENTRYRECAT18V3_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

struct EntryList;

struct Heap;
typedef struct Heap HeapArena_Heap;

struct EntryList;
typedef struct EntryList EntryList;


struct CacheHashEntry;
typedef struct CacheHashEntry CacheHashEntry;

struct HeapArenaBlock;
struct HeapArenaBlock {
    void *prev;
#line 31
    void *next;
#line 32
    void *prev_phys;
#line 33
    void *next_phys;
#line 34
    s32 offset;
    s32 size;
    u8 allocationPadding[8];
};

struct HeapArenaBlock;
typedef struct HeapArenaBlock HeapArenaBlock;

typedef struct Heap HeapArena_Entryrecat18v3;

struct CacheHashEntry;
struct CacheHashEntry {
    u32 key;
    void *value;
#line 54
    s32 index;
    void *next;
#line 56
};




typedef struct Heap HeapFreeBlockList;


struct HeapArenaBlock;





struct Heap;








extern s32 g_resourceLoadIdlePriority;
extern s32 g_resourceLoadPriorityBoost;
extern s32 g_resourceLoadIdlePriority;

extern s32 g_resourceHashIndexMask;
extern void *g_resourceHashBuckets;
extern s32 g_resourceHashInitialized;
#if defined(__has_include)
#endif
#endif
