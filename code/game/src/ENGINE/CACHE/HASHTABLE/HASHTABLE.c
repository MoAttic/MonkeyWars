#include "COMMON/EXTERNS.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "TYPES.H"
#include "ENGINE/CACHE_HASHTABLE.H"
#include "ENGINE/CACHE/HASHTABLE/HASHTABLE.H"

/* The home slot of a key: an even slot of the table. */
static u32 home_slot(u32 key)
{
    return ((key << 5U) ^ (key >> 1U) ^ (key >> 9U) ^ (key >> 17U)) & g_resourceHashEvenIndexMask;
}

/* The exponent of the smallest power of two that holds a value: its highest set bit, one more unless it is the only one. */
static u32 power_of_two_exponent(u32 value)
{
    u32 bits = 0;
    u32 top = 0;
    u32 i;

    for (i = 0; i < 32U; i++) {
        if ((value & (1U << i)) != 0U) {
            bits++;
            top = i;
        }
    }
    if (bits != 1U) {
        top++;
    }
    return top;
}

/* Creates the address hash table: rounds the requested capacity up to a power of two, allocates twice that many native slots from pool g_runtimeHeap (keeping the half size, slot count and both index masks in globals), and clears every slot, numbering each with its index. */
void HashTable_InitializeResourceTable(s32 capacity)
{
    u32 half = 1U << power_of_two_exponent((u32)capacity);
    u32 slots = half * 2U;
    CacheHashEntry *buckets;
    u32 n;

    g_resourceHashSlotCount = slots;
    g_resourceHashBucketCount = (s32)half;
    g_resourceHashEvenIndexMask = slots - 2U;
    g_resourceHashIndexMask = (s32)(slots - 1U);
    buckets = (CacheHashEntry *)Heap_AllocateFromFront(&g_runtimeHeap, (s32)(slots * sizeof(CacheHashEntry)));
    g_resourceHashBuckets = buckets;
    for (n = 0; n < slots; n++) {
        buckets[n].value = NULL;
        buckets[n].key = 0;
        buckets[n].next = NULL;
        buckets[n].index = (s32)n;
    }
}

/* Inserts or replaces a keyed value in the address hash table, probing odd overflow slots when its home chain is occupied. */
void HashTable_SetResourceByKey(u32 key, struct ResourceLoadRequest *value)
{
    CacheHashEntry *buckets = (CacheHashEntry *)g_resourceHashBuckets;
    CacheHashEntry *entry = buckets + home_slot(key);
    CacheHashEntry *tail;
    CacheHashEntry *slot;
    u32 index;

    if (entry->value == NULL) {
        entry->key = key;
        entry->value = value;
        return;
    }
    tail = entry;
    for (;;) {
        if (entry->key == key) {
            entry->value = value;
            return;
        }
        entry = (CacheHashEntry *)tail->next;
        if (entry == NULL) {
            break;
        }
        tail = entry;
    }
    index = (u32)tail->index | 1U;
    while (buckets[index].value != NULL) {
        index = (index + 2U) & (u32)g_resourceHashIndexMask;
    }
    slot = &buckets[index];
    slot->key = key;
    slot->value = value;
    tail->next = slot;
}

void HashTable_RemoveResourceByKey(s32 resourceKey)
{
    const u32 key = (u32)resourceKey;
    CacheHashEntry *entry = (CacheHashEntry *)g_resourceHashBuckets + home_slot(key);
    CacheHashEntry *previous = NULL;
    CacheHashEntry *successor;

    while (entry != NULL && entry->key != key) {
        previous = entry;
        entry = (CacheHashEntry *)entry->next;
    }
    if (entry == NULL) {
        return;
    }
    successor = (CacheHashEntry *)entry->next;
    if (successor != NULL) {
        /* The successor moves into the found slot, and its own slot is the one cleared. */
        CacheHashEntry *kept = entry;

        entry->value = successor->value;
        entry->key = successor->key;
        entry->next = successor->next;
        entry = successor;
        successor = kept;
    }
    if (previous != NULL) {
        previous->next = successor;
    }
    entry->value = NULL;
    entry->key = 0;
    entry->next = NULL;
}

/* Rounds a value up to a power of two. */
s32 HashTable_RoundCapacityToPowerOfTwo(s32 mask)
{
    return (s32)(1U << (power_of_two_exponent((u32)mask) & 31U));
}

/* The longest chain was only ever a figure for a debugger, so nothing is measured here. */
void HashTable_GetMaximumResourceChainLength(void)
{
    if (g_resourceHashInitialized != 0) {
        g_resourceHashInitialized = 0;
    }
}
