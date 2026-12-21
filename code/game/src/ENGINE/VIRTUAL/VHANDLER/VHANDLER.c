#include "PORT/STORAGE_VIEW.H"
#include "n64c_guest_os.h"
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
extern void osSetEventMesg(s32 count, void *list, OSMesg message);
static void Vhandler_PagerDispatcherStep(void *message, unsigned guest_word, void *arg);
static void Vhandler_PageLoadStep(void *message, unsigned guest_word, void *arg);

static inline void fill(void *dst, u8 value, s32 n) {
    u8 *p = dst;

    while (n--) {
        *p++ = value;
    }
}

void Vhandler_InitializePagerEuroExtended(void) {
    u32 i;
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
    ((g_resourcePager.head) = (void *)(0));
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
    ((g_resourcePager.regions.map) = (g_resourcePager.lookup));
#line 79
    ((g_resourcePager.regions.next) = (void *)(0));
#line 80
    ((g_resourcePager.regions.source) = (void *)(0x16e000u | 0xB0000000u));
#line 81
    g_resourcePager.fD72 = 0;
    /* Overlay functions and data are linked into the native executable. */
    g_resourcePager.fD70 = 0;
    for (i = 0; i < 8; i++) {
        osSendMesg(&g_resourcePager.jobs, ((OSMesg)(&g_resourcePager.channels[i])), 1);
#line 92
    }
    g_resourcePager.f20 = 0;
    osSetEventMesg(12, &g_resourcePager.completion, (OSMesg)&g_resourcePager.f20);
    XPlus_FillMemory(g_resourcePager.pool, 99, 0x200);
    XPlus_FillMemory(g_resourcePager.pool2, 98, sizeof(g_resourcePager.pool2));
    Sys_TaskCreate(g_resourcePager.queue, 99, 147, &g_resourcePager.completion, Vhandler_PagerDispatcherStep, 0);
    Sys_TaskCreate(g_resourcePager.queueData, 98, 148, &g_resourcePager.pending, Vhandler_PageLoadStep, 0);
    osStartThread(g_resourcePager.queue);
    osStartThread(g_resourcePager.queueData);
}

/* VHANDLER_2.CPP */
/* Array views share measured storage: FF F2A - FF B5B = 0x3CF;
 * the two four-byte-stride index streams occupy adjacent bytes. */

extern void *g_pagerLruHead;

static __inline__ ResourcePageMapping *readLink(void **value) { return ((ResourcePageMapping *)(*value)); }

static __inline__ void writeLink(void **where, ResourcePageMapping *value) { ((*where) = (value)); }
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
                if (readLink(&entry->prev) != 0) ((readLink(&entry->prev)->next) = (readLink(&entry->next)));
#line 160
                else { ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruHead, (void *)(readLink(&entry->next)))); ((readLink(&entry->next)->prev) = (void *)(0)); }
#line 161
                if (readLink(&entry->next) != 0) ((readLink(&entry->next)->prev) = (readLink(&entry->prev)));
#line 162
                else { ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruTail, (void *)(readLink(&entry->prev)))); ((readLink(&entry->prev)->next) = (void *)(0)); }
#line 163
                writeLink(&entry->next, 0);
                writeLink(&entry->prev, ((ResourcePageMapping *)(g_resourcePager.tail)));
#line 165
                if (((uintptr_t)(g_resourcePager.tail))!= 0) ((((NodeGskyActivateMessagePool *)(g_resourcePager.tail))->next) = (entry));
#line 166
                ((g_pagerLruTail) = (entry));
                if (((ResourcePageMapping *)(g_pagerLruHead)) == 0) ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruHead, (void *)(entry)));
            }
        } else {
            g_pagerTlbSlots[(s16)slot].team = item->index;
            if (pair[1] != 0xFF) {
                entry = &g_resourcePager.slots[pair[1]].chain;
                g_pagerTlbSlots[(s16)slot].slot = entry->index;
                entry->slot = slot;
                if (readLink(&entry->prev) != 0) ((readLink(&entry->prev)->next) = (readLink(&entry->next)));
#line 176
                else { ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruHead, (void *)(readLink(&entry->next)))); ((readLink(&entry->next)->prev) = (void *)(0)); }
#line 177
                if (readLink(&entry->next) != 0) ((readLink(&entry->next)->prev) = (readLink(&entry->prev)));
#line 178
                else { ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruTail, (void *)(readLink(&entry->prev)))); ((readLink(&entry->prev)->next) = (void *)(0)); }
#line 179
                writeLink(&entry->next, 0);
                writeLink(&entry->prev, ((ResourcePageMapping *)(g_resourcePager.tail)));
#line 181
                if (((uintptr_t)(g_resourcePager.tail))!= 0) ((((NodeGskyActivateMessagePool *)(g_resourcePager.tail))->next) = (entry));
#line 182
                ((g_pagerLruTail) = (entry));
                if (((ResourcePageMapping *)(g_pagerLruHead)) == 0) ((ResourcePageMapping *)ptr_set_ret(&g_pagerLruHead, (void *)(entry)));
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
        first = (((u32)(&g_pagerPageStorage)) & 0x3FFFFFF) + (g_pagerTlbSlots[mapped].team << 12);
    else first = -1;
    osMapTLB(mapped, 0, unused, first,
        g_pagerTlbSlots[(s16)slot].slot != 0xFF ? (((u32)(&g_pagerPageStorage)) & 0x3FFFFFF) + (g_pagerTlbSlots[(s16)slot].slot << 12) : -1, 7);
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
                      (((s32)(&g_pagerPageStorage)) & 0x3FFFFFF) + (g_pagerTlbSlots[slot].team << 12), -1, 7);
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
                          (((s32)(&g_pagerPageStorage)) & 0x3FFFFFF) + (g_pagerTlbSlots[slot].slot << 12), 7);
#line 225
        }
    }
    mapping->slot = 0xFF;
}

u64 osGetTime(void);
void *Virtual_FindRegionForPage(u32);
void osSetIntMask(s32);

static __inline__ void detachPage(ResourcePageMapping *mapping) {
    if (readLink(&mapping->prev)) ((readLink(&mapping->prev)->next) = (readLink(&mapping->next)));
#line 237
    else {
        ((g_pagerLruHead) = (readLink(&mapping->next)));
        ((readLink(&mapping->next)->prev) = (void *)(0));
#line 240
    }
    if (readLink(&mapping->next)) ((readLink(&mapping->next)->prev) = (readLink(&mapping->prev)));
#line 242
    else {
        ((g_pagerLruTail) = (readLink(&mapping->prev)));
        ((readLink(&mapping->prev)->next) = (void *)(0));
#line 245
    }
}
/* The pager uses the same two-pointer list operations as its worker. */
/* The LRU list as the pager helpers see it: head g_pagerLruHead, tail g_pagerLruTail, reached through a list pointer. */
typedef struct PageList { void *head, *tail; } PageList;
static __inline__ ResourcePageMapping *oldestPage(PageList *list) {
    return ((ResourcePageMapping *)(list->head));
}
static __inline__ void appendPage(Field_void_4 *list, void *node) {
    void *tail;
    ((*(void **)node) = (void *)(0));
    ((Field_void_4 *)node)->value = list->value;
    tail = ((void *)(list->value));
    if (tail) ((*(void **)tail) = (node));
    ((list->value) = (node));
    if (!((uintptr_t)(*(void **)list))) ((*(void **)list) = (node));
}
static __inline__ Region *findPageRegion(u32 page) {
    Region *region;
    for (region = &g_resourcePager.regions; region != 0; region = ((Region *)(region->next))) {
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
    thread = (ResourcePageThread *)osGetCurrFaultedThread();
#line 281
    kind = thread->message & 0x7C;
    if (kind == 4 || kind == 8) {
        g_resourcePager.counters.requests++;
        page = thread->address >> 12;
        region = findPageRegion(page);
        if (region) {
            g_resourcePager.counters.lastAddress = thread->address;
            slot = &((u8 *)(region->map))[page - region->start];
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
            { OSMesg jobMsg; osRecvMesg(&g_resourcePager.jobs, &jobMsg, 1); job = ((ResourcePageJob *)(jobMsg)); }
#line 301
            g_resourcePager.counters.misses++;
            ((job->source) = (void *)(((uintptr_t)(region->source)) + (u32)(page - region->start) * 4096u));
#line 303
            job->size = 4096;
            mapping = oldestPage((PageList *)&g_pagerLruHead);
            detachPage(mapping);
            Vhandler_UnmapResourcePage(mapping);
            if (mapping->id != 0xFFFF) {
                Region *previousRegion = Virtual_FindRegionForPage(mapping->id);
                ((u8 *)(previousRegion->map))[mapping->id - previousRegion->start] = 0xFF;
#line 310
                mapping->id = 0xFFFF;
            }
            mapping->age = 0;
            ((job->mapping) = (mapping));
#line 314
            job->page = page;
            ((job->slot) = (slot));
#line 316
            ((job->thread) = (thread));
#line 317
            osSendMesg(&g_resourcePager.pending, ((OSMesg)(job)), 1);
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
            region = ((Region *)(region->next));
#line 385
            allocatedBytes += pagesValue << 12;
        } while (region != 0);
    }

    out = g_pagerStatisticBuffer;
    ordered = out;
    *ordered = allocatedBytes;
    ordered[-3] = maximumAge;
    ordered[-2] = minimumAge;
    __builtin_memcpy(&out[-1], &((CompactOptionsPageView *)((ResourcePageMapping *)(g_pagerLruHead)))->flagWord, sizeof(s32));
}

void Vhandler_MapBootstrapAddressRange(void) {
    osMapTLB(31, 0x1FE000, 0x200000, 0, 0x100000, 7);
}

void Vhandler_GetPagerCounters(struct PagerCounters *outCounters) {
    *outCounters = g_resourcePager.counters;
}

/* Resource manager request, run as a native task step with no thread and no stack: dispatches on the request type to
 * Vhandler_HandleResourcePageRequest, Virtual_FinishPageJob, Virtual_ReleaseVirtualRegion or Virtual_AssignVirtualRegion. */
static void Vhandler_PagerDispatcherStep(void *message, unsigned guest_word, void *arg) {
    (void)arg;
    (void)message;
    switch (((Request *)(message))->type) {
    case 0:
        Vhandler_HandleResourcePageRequest();
        break;
    case 1:
        Virtual_FinishPageJob(((ResourcePageJob *)(message)));
        break;
    case 3:
        Virtual_AssignVirtualRegion(((RegionDesc *)(message)));
        break;
    case 2:
        Virtual_ReleaseVirtualRegion(((VirtualRegionOwnerState *)(message)));
        break;
    }
}


/* Resource page reader step, run as a native task with no thread and no stack: takes one page job from the pending
 * queue, reads the page from the cartridge into its slot of the page array (inside the step, since a native task step
 * never blocks, see Cartridge_ReadChunksAndWait), then returns the job to the manager. */
static void Vhandler_PageLoadStep(void *message, unsigned guest_word, void *arg) {
    (void)arg;
    (void)message;
    {
        ResourcePageJob *job = ((ResourcePageJob *)(message));
        if (*((u8 *)(job->slot)) == 0xFF) {
            s32 pageOff = ((ResourcePageMapping *)(job->mapping))->index << 12;
            Cartridge_ReadChunksAndWait(g_cartridgeReadWorker, ((uintptr_t)(job->source)), (s32)((job->size + 1) & ~1),
                             (u8 *)&g_pagerPageStorage + pageOff);
        }
        ((Request *)job)->type = 1;
    }
    osSendMesg(&g_resourcePager.completion, (OSMesg)message, 1);
}

typedef struct PageChain {
    void *head;
    void *tail;
} PageChain;

/* Unlinks a mapping from a doubly linked chain. */
void Vhandler_RemovePageChainNode(PageChain *list, ResourcePageMapping *node) {
    if (((uintptr_t)(node->prev))!= 0) {
#line 517
        ((ResourcePageMapping *)(node->prev))->next = node->next;
#line 518
    } else {
        list->head = node->next;
#line 520
        ((((ResourcePageMapping *)(node->next))->prev) = (void *)(0));
#line 521
    }
    if (((uintptr_t)(node->next))!= 0) {
#line 523
        ((ResourcePageMapping *)(node->next))->prev = node->prev;
#line 524
    } else {
        list->tail = node->prev;
#line 526
        ((((ResourcePageMapping *)(node->prev))->next) = (void *)(0));
#line 527
    }
}

/* VHANDLER_5.CPP */
/* VHANDLER_4.CPP */

void Virtual_AppendPageChainNode(Field_void_4 *pageChain, void *pageNode) {
    void *previousTail;

    ((*(void **)pageNode) = (void *)(0));
    ((Field_void_4 *)(pageNode))->value = pageChain->value;
    previousTail = ((void *)(pageChain->value));
    if (previousTail != 0) {
        ((*(void **)previousTail) = (pageNode));
    }
    ((pageChain->value) = (pageNode));
    if (((uintptr_t)(*(void **)pageChain)) == 0) {
        ((*(void **)pageChain) = (pageNode));
    }
}

void Virtual_PrependPageChainNode(Field_void_4 *pageChain, Field_void_4 *pageNode) {
    void *previousHead;

    ((pageNode->value) = (void *)(0));
    *(void **)pageNode = *(void **)pageChain;
    previousHead = ((void *)(*(void **)pageChain));
    if (previousHead != 0) {
        ((((Field_void_4 *)(previousHead))->value) = (pageNode));
    }
    ((*(void **)pageChain) = (pageNode));
    if (((uintptr_t)(pageChain->value)) == 0) {
        ((pageChain->value) = (pageNode));
    }
}

void *Virtual_FindRegionForPage(u32 virtualPage) {
    NodeVirtualFindRegionForPage *region;
    u16 firstPage;

    region = (NodeVirtualFindRegionForPage *)&g_pagerFirstRegion;
    if (&g_pagerFirstRegion != 0) {
    loop_1:
        firstPage = region->f4;
        if ((virtualPage < firstPage) || (virtualPage >= (u32)(firstPage + region->f6))) {
            region = ((NodeVirtualFindRegionForPage *)(region->next));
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

    entry = ((ResourcePageMapping *)(g_pagerLruHead));
    if (((uintptr_t)(entry->prev))!= 0) {
#line 595
        ((ResourcePageMapping *)(entry->prev))->next = entry->next;
#line 596
    } else {
        ((g_pagerLruHead) = (((ResourcePageMapping *)(entry->next))));
#line 598
        ((((ResourcePageMapping *)(entry->next))->prev) = (void *)(0));
#line 599
    }
    if (((uintptr_t)(entry->next))!= 0) {
#line 601
        ((ResourcePageMapping *)(entry->next))->prev = entry->prev;
#line 602
    } else {
        ((g_pagerLruTail) = (((ResourcePageMapping *)(entry->prev))));
#line 604
        ((((ResourcePageMapping *)(entry->prev))->next) = (void *)(0));
#line 605
    }

    Vhandler_UnmapResourcePage(entry);
    if (entry->id != 0xFFFF) {
        node = Virtual_FindRegionForPage(entry->id);
        ((u8 *)(node->data))[entry->id - node->start] = 0xFF;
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
        node = ((Region *)(node->next));
#line 633
    }
    prev->next = node->next;
    slot = ((u8 *)(node->map));
#line 636
    for (i = 0; i < node->pages; i++) {
        if (*slot != 0xFF) {
            Vhandler_UnmapResourcePage(&g_pagerPageMappings[*slot]);
            g_pagerPageMappings[*slot].id = 0xFFFF;
        }
        slot++;
    }
    osSendMesg(((struct OSMesgQueue *)(allocation->queue)), ((OSMesg)(node)), 1);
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
    r = ((Region *)(desc->region));
#line 663
    ((r->map) = ((u8 *)(r + 1)));
#line 664
    count = (pages + 1) & ~1;
    for (; p != 0; p = ((Region *)(p->next))) {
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
    ((r->next) = (void *)(0));
#line 679
    ((prev->next) = (r));
#line 680
    map = ((u8 *)(r->map));
#line 681
    fill = 0xFF;
    while (i-- != 0) {
        *map++ = fill;
    }
    osSendMesg(((struct OSMesgQueue *)(desc->mapping)), (OSMesg)(start << 12), 1);
#line 686
}

extern char g_pagerPendingQueue[];

void Virtual_FinishPageJob(ResourcePageJob *req) {
    ResourcePageMapping *link;

    if (*((u8 *)(req->slot)) == 0xFF) {
#line 694
        link = ((ResourcePageMapping *)(req->mapping));
#line 695
        writeLink(&link->next, 0);
        writeLink(&link->prev, ((ResourcePageMapping *)(g_resourcePager.tail)));
#line 697
        if (((uintptr_t)(g_resourcePager.tail))!= 0) {
#line 698
            ((((NodeGskyActivateMessagePool *)(g_resourcePager.tail))->next) = (link));
#line 699
        }
        ((g_pagerLruTail) = (link));
        if (((ResourcePageMapping *)(g_pagerLruHead)) == 0) {
            ((g_pagerLruHead) = (link));
        }
        Vhandler_MapResourcePage(req->page, ((ResourcePageMapping *)(req->mapping)), ((ResourcePageThread *)(req->thread))->slot, ((u8 *)(req->slot)));
#line 705
#line 707
    } else {
        link = ((ResourcePageMapping *)(req->mapping));
#line 709
        writeLink(&link->prev, 0);
        writeLink(&link->next, ((ResourcePageMapping *)(g_resourcePager.head)));
#line 711
        if (((uintptr_t)(g_resourcePager.head))!= 0) {
#line 712
            ((((ResourcePageMapping *)(g_resourcePager.head))->prev) = (link));
#line 713
        }
        ((g_pagerLruHead) = (link));
        if (((ResourcePageMapping *)(g_pagerLruTail)) == 0) {
            ((g_pagerLruTail) = (link));
        }
    }
    ((ResourcePageThread *)(req->thread))->state = 2;
#line 720
    osStartThread(((void *)(req->thread)));
#line 721
    osSendMesg(g_pagerPendingQueue, ((OSMesg)(req)), 1);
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
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const unsigned char s_virtualRegionText[15] =
    "Virtual Region";
#endif
#endif

/* VHANDLER_4.CPP */
const float k_vhandlerConstantWords[4] = {
    1.0e-06f, 2.0f, 1.0e-06f, 2.0f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
