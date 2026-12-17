#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
#if __SIZEOF_POINTER__ > 4 && RAGE_NATIVE_SETTINGS
#include "core/n64c_completion_queue.h"
#endif
#include "COMMON/OWNERRECAT8V2.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "COMMON/LLDIVRESULT.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RESMGR/X_PLUS.H"
#include "ENGINE/VIRTUAL/VHANDLER.H"
#include "include_asm.h"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/THREAD_IDENTIFIER_VIEW.H"
#include "n64c_guest_os.h"
#include "SCHED/RESOURCE_PAGE_WORKER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "ENGINE/VIRTUAL/VIRTUAL_REGION_AND_PAGER_OPERATIONS.H"
#include "ENGINE/VIRTUAL/VIRTUAL_REGION_OWNER_STATE.H"

/* VHANDLER.CPP */
/* Initializes the game state: clears the whole state block and fills its slot and lookup tables
   with 0xFF, resets the 24 player entries and queue slots, sets up the three lists and the stream
   descriptor for the ROM data at g_pagerCartridgeData_Vhandler, loads the expansion-pak data when more memory is present,
   and builds the eight channels, the message pool and the sprite queue. */

extern struct CartridgeReadWorker g_cartridgeReadWorker;
#define g_cartridgeReadWorker STORAGE_VIEW(g_cartridgeReadWorker, char [])

extern void Cartridge_ReadChunksAndWait(void *dst, u32 rom, s32 size, void *extra);
extern u32 Defs_GetMemorySize(void);
extern void Virtual_FinishPageJob(ResourcePageJob *req);
extern void osMapTLB(s32 tlbIndex, s32 pageMask, s32 virtualAddress, u32 addr, s32 oddPhysicalAddress, s32 asid);
extern void osCreateThread(void *, s32, void *, void *, void *, s32);
extern void osSetEventMesg(s32 count, void *list, s32 message);

static inline void fill(void *dst, u8 value, s32 n) {
    u8 *p = dst;

    while (n--) {
        *p++ = value;
    }
}

void Vhandler_InitializePagerEuroExtended(void) {
    u32 extra;
    u32 i;

    extra = Defs_GetMemorySize() + 0x80000000;
    if (extra <= 0x80400000) {
        extra = 0;
    }
    fill(&g_resourcePager, 0, sizeof(PagerState));
    fill(g_resourcePager.lookup, 0xFF, sizeof(g_resourcePager.lookup));
    fill(g_resourcePager.slots, 0xFF, sizeof(g_resourcePager.slots));
    osUnmapTLBAll();
    for (i = 0; i < 24; i++) {
        g_resourcePager.entries[i].id = 0xFFFF;
        g_resourcePager.entries[i].team = 0xFF;
        g_resourcePager.entries[i].slot = 0xFF;
    }
    g_resourcePager.fBF4 = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_resourcePager.head, 0);
#else
#line 66
    g_resourcePager.head = 0;
#endif
#line 67
    for (i = 0; i < 24; i++) {
        g_resourcePager.slots[i].a = 0;
        g_resourcePager.slots[i].b = 0;
        Virtual_AppendPageChainNode((Field_void_4 *)&g_resourcePager.head, &g_resourcePager.slots[i]);
        g_resourcePager.slots[i].index = i;
    }
    osCreateMesgQueue(&g_resourcePager.completion, g_resourcePager.list0Data, 33);
    osCreateMesgQueue(&g_resourcePager.jobs, g_resourcePager.list1Data, 8);
    osCreateMesgQueue(&g_resourcePager.pending, g_resourcePager.list2Data, 8);
    g_resourcePager.regions.start = 0x400;
    g_resourcePager.regions.pages = 256;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_resourcePager.regions.map, g_resourcePager.lookup);
#else
#line 78
    g_resourcePager.regions.map = g_resourcePager.lookup;
#endif
#line 79
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_resourcePager.regions.next, 0);
#else
#line 79
    g_resourcePager.regions.next = 0;
#endif
#line 80
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_resourcePager.regions.source, ((u32)(__UINTPTR_TYPE__)g_pagerCartridgeData) | 0xB0000000u);
#else
#line 80
    g_resourcePager.regions.source = (u8 (*)[4096])((u32) g_pagerCartridgeData | 0xB0000000);
#endif
#line 81
    g_resourcePager.fD72 = 0;
    if (Defs_GetMemorySize() > 5242879) {
#if __SIZEOF_POINTER__ > 4
        Cartridge_ReadChunksAndWait(g_cartridgeReadWorker, (u32)(__UINTPTR_TYPE__)g_pagerCartridgeData, (s32)(__UINTPTR_TYPE__)g_pagerExpansionDataSize, GUEST_PTR(extra, void *));
#else
#line 110
        Cartridge_ReadChunksAndWait(g_cartridgeReadWorker, (u32)g_pagerCartridgeData, (s32)g_pagerExpansionDataSize, (void *)extra);
#endif
    }
    if (extra != 0) {
        osMapTLB(0, 0x1FE000, 0x400000, extra + 0x80000000, -1, 7);
        g_resourcePager.fD70 = 1;
        g_resourcePager.fD72 = 1;
    }
    for (i = 0; i < 8; i++) {
#if __SIZEOF_POINTER__ > 4
        osSendMesg(&g_resourcePager.jobs, GUEST_WORD(OSMesg, &g_resourcePager.channels[i]), 1);
#else
#line 91
        osSendMesg(&g_resourcePager.jobs, &g_resourcePager.channels[i], 1);
#endif
#line 92
    }
    g_resourcePager.f20 = 0;
    osSetEventMesg(12, &g_resourcePager.completion, GUEST_WORD(s32, &g_resourcePager.f20));
    XPlus_FillMemory(g_resourcePager.pool, 99, 0x200);
    osCreateThread(g_resourcePager.queue, 99, g_pagerWorkerRomEntry, 0, g_resourcePager.queueData, 147);
    osStartThread(g_resourcePager.queue);
}

/* VHANDLER_2.CPP */
/* Array views share measured storage: FF F2A - FF B5B = 0x3CF;
 * the two four-byte-stride index streams occupy adjacent bytes. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pagerLruHead;
#else
#line 134
extern ResourcePageMapping *g_pagerLruHead;
#endif

#if __SIZEOF_POINTER__ > 4
static __inline__ ResourcePageMapping *readLink(N64cGuestPtr *value) { return GUEST_GET(*value, ResourcePageMapping *); }

static __inline__ void writeLink(N64cGuestPtr *where, ResourcePageMapping *value) { GUEST_SET(*where, value); }
#else
#line 106
static __inline__ ResourcePageMapping *readLink(ResourcePageMapping **value) { return *value; }

static __inline__ void writeLink(ResourcePageMapping **where, ResourcePageMapping *value) { *where = value; }
#endif
#line 109

/* Releases one page of a resource's TLB slot: clears the odd (flag 1) or even page of the slot's entry in
 * g_pagerTlbSlots and, when the other page is still in use, remaps the slot with only that page through
 * osMapTLB; otherwise it unmaps the slot through osUnmapTLB and frees its virtual page. The
 * resource then has no slot. */

int Vhandler_RecycleTlbSlot(void) {
    u16 previous;
    s16 index;
    previous = g_pagerPageCounters[0];
    g_pagerPageCounters[0] = previous + 1;
    if ((s16)(previous + 1) >= 24) {
        g_pagerPageCounters[0] = g_pagerPageCounters[1];
    }
    index = (s16)previous;
    if (g_pagerSlotLookupStorage.first.indices[index * 4] != 0xFF) {
        g_pagerSlotLookupStorage.marks[g_pagerSlotLookupStorage.first.indices[index * 4] << 4] = 0xFF;
        g_pagerSlotLookupStorage.first.indices[index * 4] = 0xFF;
    }
    if (g_pagerSlotLookupStorage.second.indices[index * 4] != 0xFF) {
        g_pagerSlotLookupStorage.marks[g_pagerSlotLookupStorage.second.indices[index * 4] << 4] = 0xFF;
        g_pagerSlotLookupStorage.second.indices[index * 4] = 0xFF;
    }
    return index;
}

void Vhandler_MapResourcePage(s16 flags, ResourcePageMapping *item, s32 unused, u8 *out) {
    extern void osMapTLB(s32, s32, s32, u32, s32, s32);
    u8 *pair;
    s32 mapped;
    s32 slot;
    ResourcePageMapping *entry;
    u32 first;
    s32 second;
    pair = out;
    if (flags & 1) pair = out - 1;
    if (pair[0] != 0xFF && g_pagerSlotLookupStorage.marks[pair[0] * 16] != 0xFF) {
        slot = g_pagerSlotLookupStorage.marks[pair[0] * 16];
        g_pagerTlbSlots[(s16)slot].slot = item->index;
    } else if (pair[1] != 0xFF && g_pagerSlotLookupStorage.marks[pair[1] * 16] != 0xFF) {
        slot = g_pagerSlotLookupStorage.marks[pair[1] * 16];
        g_pagerTlbSlots[(s16)slot].team = item->index;
    } else {
        slot = Vhandler_RecycleTlbSlot();
        if (flags & 1) {
            g_pagerTlbSlots[(s16)slot].slot = item->index;
            if (pair[0] != 0xFF) {
                entry = &g_resourcePager.slots[pair[0]].chain;
                g_pagerTlbSlots[(s16)slot].team = entry->index;
                entry->slot = slot;
#if __SIZEOF_POINTER__ > 4
                if (readLink(&entry->prev) != 0) GUEST_SET(readLink(&entry->prev)->next, readLink(&entry->next));
#else
#line 159
                if (readLink(&entry->prev) != 0) readLink(&entry->prev)->next = readLink(&entry->next);
#endif
#line 160
#if __SIZEOF_POINTER__ > 4
                else { ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruHead, (void *)(readLink(&entry->next)))); GUEST_SET_WORD(readLink(&entry->next)->prev, 0); }
#else
#line 160
                else { g_pagerLruHead = readLink(&entry->next); readLink(&entry->next)->prev = 0; }
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
                if (readLink(&entry->next) != 0) GUEST_SET(readLink(&entry->next)->prev, readLink(&entry->prev));
#else
#line 161
                if (readLink(&entry->next) != 0) readLink(&entry->next)->prev = readLink(&entry->prev);
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
                else { ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruTail, (void *)(readLink(&entry->prev)))); GUEST_SET_WORD(readLink(&entry->prev)->next, 0); }
#else
#line 162
                else { g_pagerLruTail = readLink(&entry->prev); readLink(&entry->prev)->next = 0; }
#endif
#line 163
                writeLink(&entry->next, 0);
#if __SIZEOF_POINTER__ > 4
                writeLink(&entry->prev, GUEST_GET(g_resourcePager.tail, ResourcePageMapping *));
#else
#line 164
                writeLink(&entry->prev, g_resourcePager.tail);
#endif
#line 165
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(g_resourcePager.tail)!= 0) GUEST_SET(GUEST_GET(g_resourcePager.tail, NodeGskyActivateMessagePool *)->next, entry);
#else
#line 165
                if (g_resourcePager.tail != 0) g_resourcePager.tail->next = entry;
#endif
#line 166
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_pagerLruTail, entry);
#else
#line 166
                g_pagerLruTail = entry;
#endif
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pagerLruHead, ResourcePageMapping *) == 0) ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruHead, (void *)(entry)));
#else
#line 167
                if (g_pagerLruHead == 0) g_pagerLruHead = entry;
#endif
            }
        } else {
            g_pagerTlbSlots[(s16)slot].team = item->index;
            if (pair[1] != 0xFF) {
                entry = &g_resourcePager.slots[pair[1]].chain;
                g_pagerTlbSlots[(s16)slot].slot = entry->index;
                entry->slot = slot;
#if __SIZEOF_POINTER__ > 4
                if (readLink(&entry->prev) != 0) GUEST_SET(readLink(&entry->prev)->next, readLink(&entry->next));
#else
#line 175
                if (readLink(&entry->prev) != 0) readLink(&entry->prev)->next = readLink(&entry->next);
#endif
#line 176
#if __SIZEOF_POINTER__ > 4
                else { ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruHead, (void *)(readLink(&entry->next)))); GUEST_SET_WORD(readLink(&entry->next)->prev, 0); }
#else
#line 176
                else { g_pagerLruHead = readLink(&entry->next); readLink(&entry->next)->prev = 0; }
#endif
#line 177
#if __SIZEOF_POINTER__ > 4
                if (readLink(&entry->next) != 0) GUEST_SET(readLink(&entry->next)->prev, readLink(&entry->prev));
#else
#line 177
                if (readLink(&entry->next) != 0) readLink(&entry->next)->prev = readLink(&entry->prev);
#endif
#line 178
#if __SIZEOF_POINTER__ > 4
                else { ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruTail, (void *)(readLink(&entry->prev)))); GUEST_SET_WORD(readLink(&entry->prev)->next, 0); }
#else
#line 178
                else { g_pagerLruTail = readLink(&entry->prev); readLink(&entry->prev)->next = 0; }
#endif
#line 179
                writeLink(&entry->next, 0);
#if __SIZEOF_POINTER__ > 4
                writeLink(&entry->prev, GUEST_GET(g_resourcePager.tail, ResourcePageMapping *));
#else
#line 180
                writeLink(&entry->prev, g_resourcePager.tail);
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(g_resourcePager.tail)!= 0) GUEST_SET(GUEST_GET(g_resourcePager.tail, NodeGskyActivateMessagePool *)->next, entry);
#else
#line 181
                if (g_resourcePager.tail != 0) g_resourcePager.tail->next = entry;
#endif
#line 182
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_pagerLruTail, entry);
#else
#line 182
                g_pagerLruTail = entry;
#endif
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_pagerLruHead, ResourcePageMapping *) == 0) ((ResourcePageMapping *)n64c_guest_set_ret(&g_pagerLruHead, (void *)(entry)));
#else
#line 183
                if (g_pagerLruHead == 0) g_pagerLruHead = entry;
#endif
            }
        }
        g_pagerTlbSlots[(s16)slot].id = flags & 0xFFFE;
    }
    item->id = flags;
    item->slot = slot;
    *out = item->index;
    mapped = (s16)slot;
    unused = g_pagerTlbSlots[mapped].id << 12;
    if (g_pagerTlbSlots[mapped].team != 0xFF)
#if __SIZEOF_POINTER__ > 4
        first = (GUEST_WORD(u32, &g_pagerPageStorage) & 0x3FFFFFF) + (g_pagerTlbSlots[mapped].team << 12);
    else first = -1;
    osMapTLB(mapped, 0, unused, first,
        g_pagerTlbSlots[(s16)slot].slot != 0xFF ? (GUEST_WORD(u32, &g_pagerPageStorage) & 0x3FFFFFF) + (g_pagerTlbSlots[(s16)slot].slot << 12) : -1, 7);
#else
#line 194
        first = ((u32)&g_pagerPageStorage & 0x3FFFFFF) + (g_pagerTlbSlots[mapped].team << 12);
    else first = -1;
    osMapTLB(mapped, 0, unused, first,
        g_pagerTlbSlots[(s16)slot].slot != 0xFF ? ((u32)&g_pagerPageStorage & 0x3FFFFFF) + (g_pagerTlbSlots[(s16)slot].slot << 12) : -1, 7);
#endif
#line 198
}

void Vhandler_UnmapResourcePage(ResourcePageMapping *mapping) {
    extern void osMapTLB(s32, s32, s32, u32, s32, s32);
    s32 slot;

    if (mapping->slot == 0xFF) {
        return;
    }
    if (mapping->id & 1) {
        g_pagerTlbSlots[mapping->slot].slot = 0xFF;
        slot = mapping->slot;
        if (g_pagerTlbSlots[slot].team == 0xFF) {
            goto unmap;
        }
        osMapTLB(slot, 0, g_pagerTlbSlots[slot].id << 12,
#if __SIZEOF_POINTER__ > 4
                      (GUEST_WORD(s32, &g_pagerPageStorage) & 0x3FFFFFF) + (g_pagerTlbSlots[slot].team << 12), -1, 7);
#else
#line 214
                      ((s32)&g_pagerPageStorage & 0x3FFFFFF) + (g_pagerTlbSlots[slot].team << 12), -1, 7);
#endif
#line 215
    } else {
        g_pagerTlbSlots[mapping->slot].team = 0xFF;
        slot = mapping->slot;
        if (g_pagerTlbSlots[slot].slot == 0xFF) {
        unmap:
            osUnmapTLB(slot);
            g_pagerTlbSlots[mapping->slot].id = 0xFFFF;
        } else {
            osMapTLB(slot, 0, g_pagerTlbSlots[slot].id << 12, -1,
#if __SIZEOF_POINTER__ > 4
                          (GUEST_WORD(s32, &g_pagerPageStorage) & 0x3FFFFFF) + (g_pagerTlbSlots[slot].slot << 12), 7);
#else
#line 224
                          ((s32)&g_pagerPageStorage & 0x3FFFFFF) + (g_pagerTlbSlots[slot].slot << 12), 7);
#endif
#line 225
        }
    }
    mapping->slot = 0xFF;
}

u64 osGetTime(void);
void *Virtual_FindRegionForPage(u32);
void osWritebackDCacheAll(void);
void osSetIntMask(s32);

static __inline__ void detachPage(ResourcePageMapping *mapping) {
#if __SIZEOF_POINTER__ > 4
    if (readLink(&mapping->prev)) GUEST_SET(readLink(&mapping->prev)->next, readLink(&mapping->next));
#else
#line 236
    if (readLink(&mapping->prev)) readLink(&mapping->prev)->next = readLink(&mapping->next);
#endif
#line 237
    else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruHead, readLink(&mapping->next));
#else
#line 238
        g_pagerLruHead = readLink(&mapping->next);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(readLink(&mapping->next)->prev, 0);
#else
#line 239
        readLink(&mapping->next)->prev = 0;
#endif
#line 240
    }
#if __SIZEOF_POINTER__ > 4
    if (readLink(&mapping->next)) GUEST_SET(readLink(&mapping->next)->prev, readLink(&mapping->prev));
#else
#line 241
    if (readLink(&mapping->next)) readLink(&mapping->next)->prev = readLink(&mapping->prev);
#endif
#line 242
    else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruTail, readLink(&mapping->prev));
#else
#line 243
        g_pagerLruTail = readLink(&mapping->prev);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(readLink(&mapping->prev)->next, 0);
#else
#line 244
        readLink(&mapping->prev)->next = 0;
#endif
#line 245
    }
}
/* The pager uses the same two-pointer list operations as its worker. */
/* The LRU list as the pager helpers see it: head g_pagerLruHead, tail g_pagerLruTail, reached through a list pointer. */
#if __SIZEOF_POINTER__ > 4
typedef struct PageList { N64cGuestPtr head, tail; } PageList;
#else
#line 249
typedef struct PageList { ResourcePageMapping *head, *tail; } PageList;
#endif
static __inline__ ResourcePageMapping *oldestPage(PageList *list) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(list->head, ResourcePageMapping *);
#else
#line 251
    return list->head;
#endif
}
static __inline__ void appendPage(Field_void_4 *list, void *node) {
    void *tail;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(*(N64cGuestPtr *)node, 0);
    ((Field_void_4 *)node)->value = list->value;
    tail = GUEST_GET(list->value, void *);
    if (tail) GUEST_SET(*(N64cGuestPtr *)tail, node);
    GUEST_SET(list->value, node);
    if (!GUEST_GET_WORD(*(N64cGuestPtr *)list)) GUEST_SET(*(N64cGuestPtr *)list, node);
#else
#line 255
    *(void **)node = 0;
    ((Field_void_4 *)node)->value = list->value;
    tail = list->value;
    if (tail) *(void **)tail = node;
    list->value = node;
    if (!*(void **)list) *(void **)list = node;
#endif
}
static __inline__ Region *findPageRegion(u32 page) {
    Region *region;
#if __SIZEOF_POINTER__ > 4
    for (region = &g_resourcePager.regions; region != 0; region = GUEST_GET(region->next, Region *)) {
#else
#line 264
    for (region = &g_resourcePager.regions; region != 0; region = region->next) {
#endif
#line 265
        if (page >= region->start && page < region->start + region->pages) break;
    }
    return region;
}
void Vhandler_HandleResourcePageRequest(void) {
    ResourcePageThread *thread;
    Region *region;
    ResourcePageMapping *mapping;
    ResourcePageJob *job;
    u8 *slot;
    u32 page, kind;
    u64 start, elapsed;
    f32 duration;
    f32 scale;
    f32 limit;
#if __SIZEOF_POINTER__ > 4
    thread = (ResourcePageThread *)__osGetCurrFaultedThread();
#else
#line 280
    thread = GUEST_PTR(__osGetCurrFaultedThread(), void *);
#endif
#line 281
    kind = thread->message & 0x7C;
    if (kind == 4 || kind == 8) {
        g_resourcePager.counters.requests++;
        page = thread->address >> 12;
        region = findPageRegion(page);
        if (region) {
            g_resourcePager.counters.lastAddress = thread->address;
#if __SIZEOF_POINTER__ > 4
            slot = &GUEST_GET(region->map, u8 *)[page - region->start];
#else
#line 288
            slot = &region->map[page - region->start];
#endif
#line 289
            if (*slot != 0xFF) {
                mapping = &g_resourcePager.slots[*slot].chain;
                if (mapping->slot == 0xFF) {
                    detachPage(mapping);
                    Vhandler_MapResourcePage(page, mapping, thread->slot, slot);
                    appendPage((Field_void_4 *)&g_pagerLruHead, mapping);
                }
                thread->state = 2;
                osStartThread(thread);
                return;
            }
#if __SIZEOF_POINTER__ > 4
            { OSMesg jobMsg; osRecvMesg(&g_resourcePager.jobs, &jobMsg, 1); job = GUEST_PTR(jobMsg, ResourcePageJob *); }
#else
#line 300
            osRecvMesg(&g_resourcePager.jobs, (void **)&job, 1);
#endif
#line 301
            g_resourcePager.counters.misses++;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(job->source, GUEST_GET_WORD(region->source) + (u32)(page - region->start) * 4096u);
#else
#line 302
            job->source = region->source[page - region->start];
#endif
#line 303
            job->size = 4096;
            mapping = oldestPage((PageList *)&g_pagerLruHead);
            detachPage(mapping);
            Vhandler_UnmapResourcePage(mapping);
            if (mapping->id != 0xFFFF) {
                Region *previousRegion = Virtual_FindRegionForPage(mapping->id);
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(previousRegion->map, u8 *)[mapping->id - previousRegion->start] = 0xFF;
#else
#line 309
                previousRegion->map[mapping->id - previousRegion->start] = 0xFF;
#endif
#line 310
                mapping->id = 0xFFFF;
            }
            mapping->age = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(job->mapping, mapping);
#else
#line 313
            job->mapping = mapping;
#endif
#line 314
            job->page = page;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(job->slot, slot);
#else
#line 315
            job->slot = slot;
#endif
#line 316
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(job->thread, thread);
#else
#line 316
            job->thread = thread;
#endif
#line 317
#if __SIZEOF_POINTER__ > 4
            osSendMesg(&g_resourcePager.pending, GUEST_WORD(OSMesg, job), 1);
#else
#line 317
            osSendMesg(&g_resourcePager.pending, job, 1);
#endif
#line 318
            return;
        }
        start = osGetTime();
        scale = k_pagerRequestStatisticScale;
        limit = k_pagerRequestStatisticLimit;
        do {
            elapsed = ((osGetTime() - start) << 6) / 3000;
            duration = elapsed;
        } while (duration * scale < limit);
    } else {
        start = osGetTime();
        scale = k_pagerMissStatisticScale;
        limit = k_pagerMissStatisticLimit;
        do {
            elapsed = ((osGetTime() - start) << 6) / 3000;
            duration = elapsed;
        } while (duration * scale < limit);
    }
    osWritebackDCacheAll();
    osSetIntMask(1);
    ((void (*)(void))0x80000400)();
    g_pagerLastMappedSlot = -1;
    thread->state = 2;
    osStartThread(thread);
}

/* VHANDLER_3.CPP */
extern Region g_pagerFirstRegion;


void **Cache_AllocateResource(s32 resourcePool, s32 byteCount, s32 allocationFlags, void *allocationLabel);

void Vhandler_UpdatePagerStatistics(void) {
    u32 maximumAge;
    u32 minimumAge;
    s32 slotIndex;
    u32 *slotAge;
    u32 age;
    Region *region;
    s32 allocatedBytes;
    u16 pagesValue;
    s32 *out;
    s32 *ordered;

    maximumAge = 0;
    minimumAge = 0x80000000;
    slotIndex = 0;
    slotAge = &g_pagerFirstSlotAge;
    do {
        age = *slotAge;
        if (maximumAge < age) {
            maximumAge = age;
        }
        if (age < minimumAge) {
            minimumAge = age;
        }
        *slotAge = age + 1;
        slotIndex += 1;
        slotAge += 4;
    } while (slotIndex < 24);

    region = &g_pagerFirstRegion;
    allocatedBytes = 0;
    if (&g_pagerFirstRegion != 0) {
        do {
            pagesValue = region->pages;
#if __SIZEOF_POINTER__ > 4
            region = GUEST_GET(region->next, Region *);
#else
#line 384
            region = region->next;
#endif
#line 385
            allocatedBytes += pagesValue << 12;
        } while (region != 0);
    }

    out = g_pagerStatisticBuffer;
    ordered = out;
    *ordered = allocatedBytes;
    ordered[-3] = maximumAge;
    ordered[-2] = minimumAge;
#if __SIZEOF_POINTER__ > 4
    __builtin_memcpy(&out[-1], &((CompactOptionsPageView *)GUEST_GET(g_pagerLruHead, ResourcePageMapping *))->flagWord, sizeof(s32));
#else
#line 394
    __builtin_memcpy(&out[-1], &((CompactOptionsPageView *)g_pagerLruHead)->flagWord, sizeof(s32));
#endif
}

void Vhandler_MapBootstrapAddressRange(void) {
    osMapTLB(31, 0x1FE000, 0x200000, 0, 0x100000, 7);
}

void *Vhandler_AllocateVirtualRegion(s32 sourceAddress, s32 unusedArgument, s32 regionLabel)
{
  char completionQueueStorage[24];
  int pageTableBytes;
  Block10 blk;
  s32 completionMessage;
  u32 pageCount;
  void *unusedPointer;
  u32 rounded;
  void **resourceResult;
  Draw *regionAllocation;
  int evenPageCount;
  pageCount = ((u32) (sourceAddress + 0xFFF)) >> 12;
  evenPageCount = (pageCount + 1) & (~1);
#if __SIZEOF_POINTER__ > 4
  {
    u32 qpin = n64c_guest_pin(completionQueueStorage);
    u32 bpin = n64c_guest_pin(&blk.f28);
    osCreateMesgQueue(completionQueueStorage, (OSMesg *)&completionMessage, 1);
    blk.f28 = 3;
    blk.f2C = sourceAddress;
    GUEST_SET(blk.f34, completionQueueStorage);
    pageTableBytes = pageCount * 4;
    rounded = evenPageCount + 24;
    resourceResult = Cache_AllocateResource(0, pageTableBytes + rounded, 3, &s_virtualRegionText);
    regionAllocation = GUEST_GET(*(N64cGuestPtr *)resourceResult, Draw *);
    GUEST_SET(blk.f30, regionAllocation);
    GUEST_SET(regionAllocation->model, resourceResult);
    (GUEST_GET(blk.f30, Draw *))->allocationMode = regionLabel;
    osSendMesg(&g_resourcePager.completion, GUEST_WORD(OSMesg, &blk.f28), 1);
    {
      OSMesg replyMsg;
      osRecvMesg(completionQueueStorage, &replyMsg, 1);
      unusedPointer = (void *)(__UINTPTR_TYPE__)replyMsg;
    }
    n64c_guest_unpin(bpin);
#if RAGE_NATIVE_SETTINGS
    n64c_guest_release_queue(completionQueueStorage);
#endif
    n64c_guest_unpin(qpin);
    return unusedPointer;
  }
#else
#line 416
  if (1)
  {
    osCreateMesgQueue(completionQueueStorage, GUEST_PTR((&completionMessage), void *), 1);
    blk.f28 = 3;
    blk.f2C = sourceAddress;
    blk.f34 = (void **) completionQueueStorage;
    pageTableBytes = pageCount * 4;
    rounded = evenPageCount + 24;
    resourceResult = Cache_AllocateResource(0, pageTableBytes + rounded, 3, &s_virtualRegionText);
    regionAllocation = *resourceResult;
    blk.f30 = regionAllocation;
    regionAllocation->model = resourceResult;
  }
  ((Draw *)blk.f30)->allocationMode = regionLabel;
  osSendMesg(&g_resourcePager.completion, &blk.f28, 1);
  osRecvMesg(completionQueueStorage, &unusedPointer, 1);
  return unusedPointer;
#endif
#line 433
}

void Vhandler_FreeVirtualRegion(s32 regionHandle) {
    char completionQueueStorage[24];
    BlockVirtualFreeVirtualRegion block;
    s32 completionMessage;
    void *unusedPointer;

#if __SIZEOF_POINTER__ > 4
    {
        u32 qpin = n64c_guest_pin(completionQueueStorage);
        u32 bpin = n64c_guest_pin(&block);
        OSMesg replyMsg;
        osCreateMesgQueue(completionQueueStorage, (OSMesg *)&completionMessage, 1);
        block.type = 2;
        block.value = regionHandle;
        GUEST_SET(block.data, completionQueueStorage);
        osSendMesg(&g_resourcePager.completion, GUEST_WORD(OSMesg, &block), 1);
        osRecvMesg(completionQueueStorage, &replyMsg, 1);
        unusedPointer = GUEST_PTR(replyMsg, void *);
        n64c_guest_unpin(bpin);
#if RAGE_NATIVE_SETTINGS
        n64c_guest_release_queue(completionQueueStorage);
#endif
        n64c_guest_unpin(qpin);
        Cache_ReleaseResource(0, GUEST_GET(((Draw *)(unusedPointer))->model, void *));
    }
#else
#line 440
    osCreateMesgQueue(completionQueueStorage, &completionMessage, 1);
    block.type = 2;
    block.value = regionHandle;
    block.data = completionQueueStorage;
    osSendMesg(&g_resourcePager.completion, &block, 1);
    osRecvMesg(completionQueueStorage, &unusedPointer, 1);
    Cache_ReleaseResource(0, ((Draw *)(unusedPointer))->model);
#endif
#line 447
}

void Vhandler_GetPagerCounters(struct PagerCounters *outCounters) {
    *outCounters = g_resourcePager.counters;
}

/* Resource manager thread setup and loop: fills a 0x200-byte stack with a marker, creates and starts the
 * thread object at g_resourcePagerDispatcherThread (entry g_pagerDispatcherRomEntry, stack top g_pagerPageMappings), then forever receives request
 * messages and dispatches on the request type to Vhandler_HandleResourcePageRequest, Virtual_FinishPageJob, Virtual_ReleaseVirtualRegion or
 * Virtual_AssignVirtualRegion. */
extern char g_pagerDispatcherRomEntry[];

void Vhandler_RunPagerDispatcher(void) {
    OSMesg request;

    XPlus_FillMemory(g_resourcePager.pool2, 98, sizeof(g_resourcePager.pool2));
    osCreateThread(g_resourcePager.queueData, 98, g_pagerDispatcherRomEntry, 0, g_resourcePager.pool2 + sizeof(g_resourcePager.pool2), 148);
    osStartThread(g_resourcePager.queueData);
    for (;;) {
        osRecvMesg(&g_resourcePager.completion, &request, 1);
#if __SIZEOF_POINTER__ > 4
        switch (GUEST_PTR(request, Request *)->type) {
        case 0:
            Vhandler_HandleResourcePageRequest();
            break;
        case 1:
            Virtual_FinishPageJob(GUEST_PTR(request, ResourcePageJob *));
            break;
        case 3:
            Virtual_AssignVirtualRegion(GUEST_PTR(request, RegionDesc *));
            break;
        case 2:
            Virtual_ReleaseVirtualRegion(GUEST_PTR(request, VirtualRegionOwnerState *));
            break;
        }
#else
#line 467
        switch (((Request *)request)->type) {
        case 0:
            Vhandler_HandleResourcePageRequest();
            break;
        case 1:
            Virtual_FinishPageJob(request);
            break;
        case 3:
            Virtual_AssignVirtualRegion(request);
            break;
        case 2:
            Virtual_ReleaseVirtualRegion(request);
            break;
        }
#endif
#line 481
    }
}

extern void osInvalDCache(void *addr, s32 size);
extern void osInvalICache(void *addr, s32 size);

/* Resource page reader thread: takes page jobs from the pending queue, reads the page from the cartridge
 * into its slot of the page array, writes the data cache back and invalidates the instruction cache, then
 * returns the job to the manager. */
void Vhandler_RunPageLoadWorker(void *unused) {
    OSMesgQueue queue;
    OSMesg queueMessage;
    OSMesg message;

    osCreateMesgQueue(&queue, &queueMessage, 1);
    for (;;) {
        osRecvMesg(&g_resourcePager.pending, &message, 1);
#if __SIZEOF_POINTER__ > 4
        {
            ResourcePageJob *job = GUEST_PTR(message, ResourcePageJob *);
            if (*GUEST_GET(job->slot, u8 *) == 0xFF) {
                s32 pageOff = GUEST_GET(job->mapping, ResourcePageMapping *)->index << 12;
                Cartridge_ReadChunksAndWait(g_cartridgeReadWorker, GUEST_GET_WORD(job->source), (s32)((job->size + 1) & ~1),
                                 (u8 *)&g_pagerPageStorage + pageOff);
                osInvalDCache((u8 *)&g_pagerPageStorage + pageOff, 0x1000);
                osInvalICache((u8 *)&g_pagerPageStorage + pageOff, 0x1000);
            }
            ((Request *)job)->type = 1;
        }
#else
#line 498
        if (*((ResourcePageJob *)message)->slot == 0xFF) {
            Cartridge_ReadChunksAndWait(g_cartridgeReadWorker, (u32)((ResourcePageJob *)message)->source, ((((ResourcePageJob *)message)->size + 1) & ~1),
                             (u8 *)&g_pagerPageStorage + (((ResourcePageJob *)message)->mapping->index << 12));
            osInvalDCache(&g_pagerPageStorage + (((ResourcePageJob *)message)->mapping->index << 12), 0x1000);
            osInvalICache(&g_pagerPageStorage + (((ResourcePageJob *)message)->mapping->index << 12), 0x1000);
        }
        ((Request *)message)->type = 1;
#endif
#line 505
        osSendMesg(&g_resourcePager.completion, message, 1);
    }
}

#if __SIZEOF_POINTER__ > 4
typedef struct PageChain {
    N64cGuestPtr head;
    N64cGuestPtr tail;
} PageChain;
#else
#line 509
typedef struct PageChain {
    ResourcePageMapping *head;
    ResourcePageMapping *tail;
} PageChain;
#endif

/* Unlinks a mapping from a doubly linked chain. */
void Vhandler_RemovePageChainNode(PageChain *list, ResourcePageMapping *node) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->prev)!= 0) {
#else
#line 516
    if (node->prev != 0) {
#endif
#line 517
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->prev, ResourcePageMapping *)->next = node->next;
#else
#line 517
        node->prev->next = node->next;
#endif
#line 518
    } else {
#if __SIZEOF_POINTER__ > 4
        list->head = node->next;
#else
#line 519
        list->head = node->next;
#endif
#line 520
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(node->next, ResourcePageMapping *)->prev, 0);
#else
#line 520
        node->next->prev = 0;
#endif
#line 521
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(node->next)!= 0) {
#else
#line 522
    if (node->next != 0) {
#endif
#line 523
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->next, ResourcePageMapping *)->prev = node->prev;
#else
#line 523
        node->next->prev = node->prev;
#endif
#line 524
    } else {
#if __SIZEOF_POINTER__ > 4
        list->tail = node->prev;
#else
#line 525
        list->tail = node->prev;
#endif
#line 526
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(node->prev, ResourcePageMapping *)->next, 0);
#else
#line 526
        node->prev->next = 0;
#endif
#line 527
    }
}

/* VHANDLER_5.CPP */
/* VHANDLER_4.CPP */

void Virtual_AppendPageChainNode(Field_void_4 *pageChain, void *pageNode) {
    void *previousTail;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(*(N64cGuestPtr *)pageNode, 0);
    ((Field_void_4 *)(pageNode))->value = pageChain->value;
    previousTail = GUEST_GET(pageChain->value, void *);
    if (previousTail != 0) {
        GUEST_SET(*(N64cGuestPtr *)previousTail, pageNode);
    }
    GUEST_SET(pageChain->value, pageNode);
    if (GUEST_GET_WORD(*(N64cGuestPtr *)pageChain) == 0) {
        GUEST_SET(*(N64cGuestPtr *)pageChain, pageNode);
    }
#else
#line 536
    *(void **)pageNode = 0;
    ((Field_void_4 *)(pageNode))->value = pageChain->value;
    previousTail = pageChain->value;
    if (previousTail != 0) {
        *(void **)previousTail = pageNode;
    }
    pageChain->value = pageNode;
    if (*(void **)pageChain == 0) {
        *(void **)pageChain = pageNode;
    }
#endif
}

void Virtual_PrependPageChainNode(Field_void_4 *pageChain, Field_void_4 *pageNode) {
    void *previousHead;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(pageNode->value, 0);
    *(N64cGuestPtr *)pageNode = *(N64cGuestPtr *)pageChain;
    previousHead = GUEST_GET(*(N64cGuestPtr *)pageChain, void *);
    if (previousHead != 0) {
        GUEST_SET(((Field_void_4 *)(previousHead))->value, pageNode);
    }
    GUEST_SET(*(N64cGuestPtr *)pageChain, pageNode);
    if (GUEST_GET_WORD(pageChain->value) == 0) {
        GUEST_SET(pageChain->value, pageNode);
    }
#else
#line 551
    pageNode->value = 0;
    *(void **)pageNode = *(void **)pageChain;
    previousHead = *(void **)pageChain;
    if (previousHead != 0) {
        ((Field_void_4 *)(previousHead))->value = pageNode;
    }
    *(void **)pageChain = pageNode;
    if (pageChain->value == 0) {
        pageChain->value = pageNode;
    }
#endif
}

void *Virtual_FindRegionForPage(u32 virtualPage) {
    NodeVirtualFindRegionForPage *region;
    u16 firstPage;

    region = (NodeVirtualFindRegionForPage *)&g_pagerFirstRegion;
    if (&g_pagerFirstRegion != 0) {
    loop_1:
        firstPage = region->f4;
        if ((virtualPage < firstPage) || (virtualPage >= (u32)(firstPage + region->f6))) {
#if __SIZEOF_POINTER__ > 4
            region = GUEST_GET(region->next, NodeVirtualFindRegionForPage *);
#else
#line 572
            region = region->next;
#endif
#line 573
            if (region != 0) {
                goto loop_1;
            }
        }
    }
    return region;
}

/* VHANDLER_5.CPP */

/* Releases the resource node whose id matches the handle's upper bits: unlinks it from the g_pagerFirstRegion
 * list, frees each slot it holds through Vhandler_UnmapResourcePage and marks the slot unused, then posts the node
 * back to the handle's message queue. */

/* Registers a memory region: rounds its size to whole pages, places it after the last region of the chain at g_pagerFirstRegion on an even page at or above 0x800, marks every page of its map as free, and maps it through osSendMesg_Mutex. */

ResourcePageMapping *Virtual_AcquireRecycledPage(void) {
    ResourcePageMapping *entry;
    NodeVirtualAcquireRecycledPage *node;

#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(g_pagerLruHead, ResourcePageMapping *);
#else
#line 593
    entry = g_pagerLruHead;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(entry->prev)!= 0) {
#else
#line 594
    if (entry->prev != 0) {
#endif
#line 595
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(entry->prev, ResourcePageMapping *)->next = entry->next;
#else
#line 595
        entry->prev->next = *(ResourcePageMapping * volatile *)&entry->next;
#endif
#line 596
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruHead, GUEST_GET(entry->next, ResourcePageMapping *));
#else
#line 597
        g_pagerLruHead = entry->next;
#endif
#line 598
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(entry->next, ResourcePageMapping *)->prev, 0);
#else
#line 598
        (*(ResourcePageMapping * volatile *)&entry->next)->prev = 0;
#endif
#line 599
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(entry->next)!= 0) {
#else
#line 600
    if (entry->next != 0) {
#endif
#line 601
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(entry->next, ResourcePageMapping *)->prev = entry->prev;
#else
#line 601
        entry->next->prev = *(ResourcePageMapping * volatile *)&entry->prev;
#endif
#line 602
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruTail, GUEST_GET(entry->prev, ResourcePageMapping *));
#else
#line 603
        g_pagerLruTail = entry->prev;
#endif
#line 604
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(entry->prev, ResourcePageMapping *)->next, 0);
#else
#line 604
        (*(ResourcePageMapping * volatile *)&entry->prev)->next = 0;
#endif
#line 605
    }

    Vhandler_UnmapResourcePage(entry);
    if (entry->id != 0xFFFF) {
        node = Virtual_FindRegionForPage(entry->id);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(node->data, u8 *)[entry->id - node->start] = 0xFF;
#else
#line 610
        node->data[entry->id - node->start] = 0xFF;
#endif
#line 611
        entry->id = 0xFFFF;
    }
    entry->age = 0;
    return entry;
}

void Virtual_ReleaseVirtualRegion(VirtualRegionOwnerState *allocation) {
    Region *node;
    Region *prev;
    u8 *slot;
    s32 i;
    u32 key;

    node = &g_pagerFirstRegion;
    key = allocation->handle >> 12;
    prev = 0;
    while (node != 0) {
        if (node->start == key) {
            break;
        }
        prev = node;
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, Region *);
#else
#line 632
        node = node->next;
#endif
#line 633
    }
    prev->next = node->next;
#if __SIZEOF_POINTER__ > 4
    slot = GUEST_GET(node->map, u8 *);
#else
#line 635
    slot = node->map;
#endif
#line 636
    for (i = 0; i < node->pages; i++) {
        if (*slot != 0xFF) {
            Vhandler_UnmapResourcePage(&g_pagerPageMappings[*slot]);
            g_pagerPageMappings[*slot].id = 0xFFFF;
        }
        slot++;
    }
#if __SIZEOF_POINTER__ > 4
    osSendMesg(GUEST_PTR(allocation->queue, struct OSMesgQueue *), GUEST_WORD(OSMesg, node), 1);
#else
#line 643
    osSendMesg(GUEST_PTR(allocation->queue, void *), node, 1);
#endif
#line 644
}

void Virtual_AssignVirtualRegion(RegionDesc *desc)
{
    Region *p;
    Region *prev;
    Region *r;
    unsigned int start;
    s32 pages;
    s32 count;
    u8 *map;
    s32 i;
    s32 fill;

    start = 0;
    pages = (desc->size + 4095) / 0x1000;
    p = &g_pagerFirstRegion;
    prev = 0;
#if __SIZEOF_POINTER__ > 4
    r = GUEST_GET(desc->region, Region *);
#else
#line 662
    r = desc->region;
#endif
#line 663
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(r->map, (u8 *)(r + 1));
#else
#line 663
    r->map = (u8 *)(r + 1);
#endif
#line 664
    count = (pages + 1) & ~1;
#if __SIZEOF_POINTER__ > 4
    for (; p != 0; p = GUEST_GET(p->next, Region *)) {
#else
#line 665
    for (; p != 0; p = p->next) {
#endif
#line 666
        prev = p;
        start = p->start + p->pages;
    }
    if (start & 1) {
        start++;
    }
    if (start < 0x800) {
        start = 0x800;
    }
    i = count;
    r->start = start;
    r->pages = pages;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(r->next, 0);
#else
#line 678
    r->next = 0;
#endif
#line 679
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(prev->next, r);
#else
#line 679
    prev->next = r;
#endif
#line 680
#if __SIZEOF_POINTER__ > 4
    map = GUEST_GET(r->map, u8 *);
#else
#line 680
    map = r->map;
#endif
#line 681
    fill = 0xFF;
    while (i-- != 0) {
        *map++ = fill;
    }
#if __SIZEOF_POINTER__ > 4
    osSendMesg(GUEST_GET(desc->mapping, struct OSMesgQueue *), (OSMesg)(start << 12), 1);
#else
#line 685
    osSendMesg(desc->mapping, GUEST_PTR(start << 12, void *), 1);
#endif
#line 686
}

extern char g_pagerPendingQueue[];

void Virtual_FinishPageJob(ResourcePageJob *req) {
    ResourcePageMapping *link;

#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(req->slot, u8 *) == 0xFF) {
#else
#line 693
    if (*req->slot == 0xFF) {
#endif
#line 694
#if __SIZEOF_POINTER__ > 4
        link = GUEST_GET(req->mapping, ResourcePageMapping *);
#else
#line 694
        link = req->mapping;
#endif
#line 695
        writeLink(&link->next, 0);
#if __SIZEOF_POINTER__ > 4
        writeLink(&link->prev, GUEST_GET(g_resourcePager.tail, ResourcePageMapping *));
#else
#line 696
        writeLink(&link->prev, g_resourcePager.tail);
#endif
#line 697
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(g_resourcePager.tail)!= 0) {
#else
#line 697
        if (g_resourcePager.tail != 0) {
#endif
#line 698
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(g_resourcePager.tail, NodeGskyActivateMessagePool *)->next, link);
#else
#line 698
            g_resourcePager.tail->next = link;
#endif
#line 699
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruTail, link);
#else
#line 700
        g_pagerLruTail = link;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pagerLruHead, ResourcePageMapping *) == 0) {
#else
#line 701
        if (g_pagerLruHead == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_pagerLruHead, link);
#else
#line 702
            g_pagerLruHead = link;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Vhandler_MapResourcePage(req->page, GUEST_GET(req->mapping, ResourcePageMapping *), GUEST_GET(req->thread, ResourcePageThread *)->slot, GUEST_GET(req->slot, u8 *));
#else
#line 704
        Vhandler_MapResourcePage(req->page, req->mapping, req->thread->slot, req->slot);
#endif
#line 705
#if __SIZEOF_POINTER__ > 4
        osInvalDCache(GUEST_PTR((req->page << 12), void *), 0x1000);
        osInvalICache(GUEST_PTR((req->page << 12), void *), 0x1000);
#else
#line 705
        osInvalDCache((void *)(req->page << 12), 0x1000);
        osInvalICache((void *)(req->page << 12), 0x1000);
#endif
#line 707
    } else {
#if __SIZEOF_POINTER__ > 4
        link = GUEST_GET(req->mapping, ResourcePageMapping *);
#else
#line 708
        link = req->mapping;
#endif
#line 709
        writeLink(&link->prev, 0);
#if __SIZEOF_POINTER__ > 4
        writeLink(&link->next, GUEST_GET(g_resourcePager.head, ResourcePageMapping *));
#else
#line 710
        writeLink(&link->next, g_resourcePager.head);
#endif
#line 711
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(g_resourcePager.head)!= 0) {
#else
#line 711
        if (g_resourcePager.head != 0) {
#endif
#line 712
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(g_resourcePager.head, ResourcePageMapping *)->prev, link);
#else
#line 712
            g_resourcePager.head->prev = link;
#endif
#line 713
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_pagerLruHead, link);
#else
#line 714
        g_pagerLruHead = link;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pagerLruTail, ResourcePageMapping *) == 0) {
#else
#line 715
        if (g_pagerLruTail == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_pagerLruTail, link);
#else
#line 716
            g_pagerLruTail = link;
#endif
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(req->thread, ResourcePageThread *)->state = 2;
#else
#line 719
    req->thread->state = 2;
#endif
#line 720
#if __SIZEOF_POINTER__ > 4
    osStartThread(GUEST_GET(req->thread, void *));
#else
#line 720
    osStartThread(req->thread);
#endif
#line 721
#if __SIZEOF_POINTER__ > 4
    osSendMesg(g_pagerPendingQueue, GUEST_WORD(OSMesg, req), 1);
#else
#line 721
    osSendMesg(g_pagerPendingQueue, req, 1);
#endif
#line 722
}

#if defined(VERSION_EU_X)
unsigned int func_8023D008_eu_x_padding_3DC08[2] = {
    0x0C09C7E5, 0x02203021,
};
#endif

#if defined(VERSION_DE)
unsigned int func_8023CFC8_de_padding_3DBC8[2] = {
    0x27BDFFF0, 0x3C01800D,
};
#endif

/* VHANDLER_1.CPP */
#if !(defined(VERSION_US_REV1))
const char g_virtualRegionText[15] =
    "Virtual Region\000";
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/s_virtualRegionText_Vhandler.c */
#if !defined(RAGE_NO_SDK_AUDIO) || defined(RAGE_BOOT_IMAGE_SOURCE)
const unsigned char s_virtualRegionText[15] =
    "Virtual Region";
#endif
#endif

/* VHANDLER_4.CPP */
const float k_vhandlerConstantWords[4] = {
    1.0e-06f, 2.0f, 1.0e-06f, 2.0f,
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_VIRTUAL_VHANDLER_VHANDLER_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_VIRTUAL_VHANDLER_VHANDLER_C.H"
#endif
#endif
/* end of guest layout checks */
