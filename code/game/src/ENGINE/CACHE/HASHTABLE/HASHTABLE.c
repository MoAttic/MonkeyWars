#include "PORT/STORAGE_VIEW.H"
#include "COMMON/EXTERNS.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TYPES.H"
#include "AUDIO/HASHTABLE.H"

/* Creates the address hash table: rounds the requested capacity up to a power of two, allocates twice that many 16-byte slots from pool g_runtimeHeap (keeping the half size, slot count and both index masks in globals), and clears every slot, numbering each with its index. */



extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, s32)
extern CacheHashEntry *Heap_AllocateFromFront(void *, s32);

void HashTable_InitializeResourceTable(s32 capacity)
{
    s32 bits = 0;
    s32 top = 0;
    s32 i;
    s32 half;
    u32 n;

    for (i = 0; i < 32; i++) {
        s32 bit = 1 << i;
        if (capacity & bit) {
            bits++;
            top = i;
        }
    }
    if (bits != 1) {
        top++;
    }
    half = 1 << top;
    g_resourceHashSlotCount = half * 2;
    g_resourceHashBucketCount = half;
    g_resourceHashEvenIndexMask = g_resourceHashSlotCount - 2;
    g_resourceHashIndexMask = g_resourceHashSlotCount - 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_resourceHashBuckets, Heap_AllocateFromFront(&g_runtimeHeap, half << 5));
#else
#line 38
    g_resourceHashBuckets = Heap_AllocateFromFront(&g_runtimeHeap, half << 5);
#endif
    for (n = 0; n < g_resourceHashSlotCount; n++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)[n].value, 0);
#else
#line 40
        g_resourceHashBuckets[n].value = 0;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)[n].key = 0;
#else
#line 41
        g_resourceHashBuckets[n].key = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)[n].next, 0);
#else
#line 42
        g_resourceHashBuckets[n].next = 0;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)[n].index = n;
#else
#line 43
        g_resourceHashBuckets[n].index = n;
#endif
    }
}

/* Inserts or replaces a keyed value in the address hash table, probing odd overflow slots when its home chain is occupied. The new slot address is written as the scaled index plus the table address because the cartridge adds the index first; array indexing reorders the add and its registers (15 words). */





typedef struct Shared_HashLink Shared_HashLink;

#if __SIZEOF_POINTER__ > 4
struct Shared_HashLink {
    u32 key[3];
    N64cGuestPtr next;
};
#else
#line 55
struct Shared_HashLink {
    u32 key[3];
    Shared_HashLink *next;
};
#endif


void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value) {
#if __SIZEOF_POINTER__ > 4
 CacheHashEntry *entry = GUEST_GET(g_resourceHashBuckets, CacheHashEntry *) + (((key<<5)^(key>>1)^(key>>9)^(key>>17)) & g_resourceHashEvenIndexMask);
#else
#line 62
 CacheHashEntry *entry = g_resourceHashBuckets + (((key<<5)^(key>>1)^(key>>9)^(key>>17)) & g_resourceHashEvenIndexMask);
#endif
 CacheHashEntry *tail;
 CacheHashEntry *slot;
 s32 index;
#if __SIZEOF_POINTER__ > 4
 if (GUEST_GET_WORD(entry->value)== 0) {entry->key=key;GUEST_SET(entry->value, value);return;}
#else
#line 66
 if (entry->value == 0) {entry->key=key;entry->value=value;return;}
#endif
#line 67
 tail=entry;
 for (;;) {
#if __SIZEOF_POINTER__ > 4
  if (entry->key==key) {GUEST_SET(entry->value, value);return;}
#else
#line 69
  if (entry->key==key) {entry->value=value;return;}
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
  entry=GUEST_GET(tail->next, CacheHashEntry *);
#else
#line 70
  entry=tail->next;
#endif
#line 71
  if (!entry) break;
  tail=entry;
 }
 index=tail->index|1;
#if __SIZEOF_POINTER__ > 4
 while (GUEST_GET_WORD(GUEST_GET(g_resourceHashBuckets, CacheHashEntry *)[index].value)!= 0) {index+=2; index &= g_resourceHashIndexMask;}
#else
#line 75
 while (g_resourceHashBuckets[index].value != 0) {index+=2; index &= g_resourceHashIndexMask;}
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
 slot=GUEST_PTR(((index << 4) + GUEST_WORD(u32, GUEST_GET(g_resourceHashBuckets, CacheHashEntry *))), CacheHashEntry *);
#else
#line 76
 slot=(CacheHashEntry *)((index << 4) + (u32)g_resourceHashBuckets);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
 slot->key=key;GUEST_SET(slot->value, value);GUEST_SET(tail->next, slot);
#else
#line 77
 slot->key=key;slot->value=value;tail->next=slot;
#endif
#line 78
}

void HashTable_RemoveResourceByKey(s32 resourceKey) {
    s32 key;
    CacheHashEntry *preservedEntry;
    CacheHashEntry *successorEntry;
    CacheHashEntry *previousEntry;
    CacheHashEntry *entryToClear;

    key = resourceKey;
#if __SIZEOF_POINTER__ > 4
    entryToClear = GUEST_GET(g_resourceHashBuckets, CacheHashEntry *) + (((key << 5) ^ ((u32)key >> 1) ^
                            ((u32)key >> 9) ^ ((u32)key >> 17)) &
                           g_resourceHashEvenIndexMask);
#else
#line 88
    entryToClear = g_resourceHashBuckets + (((key << 5) ^ ((u32)key >> 1) ^
                            ((u32)key >> 9) ^ ((u32)key >> 17)) &
                           g_resourceHashEvenIndexMask);
#endif
    previousEntry = 0;
    if (entryToClear->key != key) {
loop:
        previousEntry = entryToClear;
#if __SIZEOF_POINTER__ > 4
        entryToClear = GUEST_GET(entryToClear->next, CacheHashEntry *);
#else
#line 95
        entryToClear = entryToClear->next;
#endif
#line 96
        if (entryToClear != 0) {
            if (entryToClear->key == key) {
                goto found;
            }
            goto loop;
        }
    } else {
found:
        if (entryToClear != 0) {
#if __SIZEOF_POINTER__ > 4
            successorEntry = GUEST_GET(entryToClear->next, CacheHashEntry *);
#else
#line 105
            successorEntry = entryToClear->next;
#endif
#line 106
            if (successorEntry != 0) {
                entryToClear->value = successorEntry->value;
                entryToClear->key = successorEntry->key;
                entryToClear->next = successorEntry->next;
                preservedEntry = entryToClear;
                entryToClear = successorEntry;
                successorEntry = preservedEntry;
            }
            if (previousEntry != 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(previousEntry->next, successorEntry);
#else
#line 115
                previousEntry->next = successorEntry;
#endif
#line 116
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(entryToClear->value, 0);
#else
#line 117
            entryToClear->value = 0;
#endif
#line 118
            entryToClear->key = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(entryToClear->next, 0);
#else
#line 119
            entryToClear->next = 0;
#endif
#line 120
        }
    }
}

/* Rounds a value up to a power of two by locating its highest set bit and bumping it unless exactly one bit is set. Adapted from Bitarray_GetRequiredBitCount, with a signed loop counter, an exactly-one-bit test, and 1 << bit returned instead of the bit index. */

s32 HashTable_RoundCapacityToPowerOfTwo(s32 mask) {
    s32 bitCount;
    s32 highestBit;
    s32 bit;

    bitCount = 0;
    highestBit = 0;
    bit = 0;
    do {
        if (mask & (u32)(1 << bit)) {
            bitCount += 1;
            highestBit = bit;
        }
        bit += 1;
    } while (bit < 32);
    if (bitCount != 1) {
        highestBit += 1;
    }
    return 1 << highestBit;
}

void HashTable_GetMaximumResourceChainLength(void) {
    s32 maximumChainLength;
    s32 scanCount;
    u32 i;
    u32 j;
    u32 limit;
    Shared_HashLink *chainEntry;
    Shared_HashLink *buckets;

    maximumChainLength = 0;
    i = maximumChainLength;
    limit = g_resourceHashBucketCount;
    if (limit != 0) {
        scanCount = limit;
        do {
            i += 1;
        } while (i < (u32)scanCount);
    }
    j = 0;
    if (g_resourceHashBucketCount != 0) {
#if __SIZEOF_POINTER__ > 4
        buckets = (Shared_HashLink *)GUEST_GET(g_resourceHashBuckets, CacheHashEntry *);
#else
#line 167
        buckets = (Shared_HashLink *)g_resourceHashBuckets;
#endif
        do {
            chainEntry = &buckets[j];
            scanCount = 0;
            if (chainEntry != 0) {
                do {
#if __SIZEOF_POINTER__ > 4
                    chainEntry = GUEST_GET(chainEntry->next, Shared_HashLink *);
#else
#line 173
                    chainEntry = chainEntry->next;
#endif
                    scanCount += 1;
                } while (chainEntry != 0);
            }
            if (scanCount < maximumChainLength) {
                scanCount = maximumChainLength;
            }
            j += 1;
            maximumChainLength = scanCount;
        } while (j < g_resourceHashBucketCount);
    }
    if (g_resourceHashInitialized != 0) {
        g_resourceHashInitialized = 0;
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CACHE_HASHTABLE_HASHTABLE_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CACHE_HASHTABLE_HASHTABLE_C.H"
#endif
#endif
/* end of guest layout checks */
