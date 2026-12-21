#include "PORT/STORAGE_VIEW.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/LONE/RESOURCE_REQUEST_QUEUE.H"
#include "COMMON/MANAGER.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/CONTROLLER_MOTOR_STATE.H"
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "TEXTURE/CACHE_RECYCLELOADREQUEST.H"
#include "SYSTEM/LIST.H"

extern Manager g_resourceRequestManager;
extern OSMesgQueue g_resourceHeapLockQueue;
extern s32 g_resourceRecencyList;
extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, u32)
extern void *g_resourceHashBuckets;
extern struct CartridgeReadWorker g_cartridgeReadWorker;
extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)
extern void *Cache_AcquireLoadRequestWithEviction(s32, s32);
extern void *Cache_AcquireResourceNodeWithEviction(s32, s32);
extern void Cache_ReleasePendingResourceEntry(s32 unused0, void *entryAddress);
extern void Cache_InsertResourceByAddress(s32 unused, void *object);
extern s32 Cache_SubmitResourceLoadAndWait(s32 *, ResourceLoadRequest *);
extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
extern void Cartridge_ReadChunksAndWait(struct CartridgeReadWorker *, u32, s32, void *);
extern void Cartridge_SubmitReadChunks(struct CartridgeReadWorker *, u32, s32, void *, struct Queue *, uintptr_t, s32);

static inline void acquire(void) {
    s32 count = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = count;
    if (count != 1) {
        osRecvMesg(&g_resourceHeapLockQueue, 0, 1);
    }
}
static inline void release(void) {
    s32 count = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = count;
    if (count != 0) {
        osSendMesg(&g_resourceHeapLockQueue, 0, 1);
    }
}
static inline void find(u32 key, ResourceLoadRequest **out) {
    ResourceHashEntry *node = ((ResourceHashEntry *)(g_resourceHashBuckets)) + (((key<<5)^(key>>1)^(key>>9)^(key>>17))&g_resourceHashEvenIndexMask);
    if (node->key != key) goto not_initial;
    *out=((ResourceLoadRequest *)(node->value));
#line 53
    goto done;
loop_found:
    *out=((ResourceLoadRequest *)(node->value));
#line 56
    goto done;
not_initial:
    *out=0;
    if (node==0) goto done;
loop:
    if (node->key==key) goto loop_found;
    node=((ResourceHashEntry *)(node->next));
#line 63
    if (node!=0) goto loop;
done:;
}
static inline void addref(CachedResource *node) {
    node->count++;
    node->flags |= 0x100;
}
static inline void stamp(CachedResource *node) {
    node->stamp=g_resourceCacheFrameStamp;
    List_MoveIntrusiveToHead(&g_resourceRecencyList, node);
#line 73
}
static inline CachedResource *allocate(u32 size, u32 flags) {
    CachedResource *node=Cache_AcquireResourceNodeWithEviction(0,flags);
    if (node!=0) {
        addref(node);
        ((node->data) = (Cache_AllocateHeapWithEviction(0,size,(flags>>5)&1,flags)));
#line 79
        if (((uintptr_t)(node->data))!=0) {
#line 80
            node->dataSize=size;
            node->flags |= flags;
            Cache_InsertResourceByAddress(0,node);
        } else {
            if (--node->count==0) node->flags &= ~0x100;
            Cache_ReleasePendingResourceEntry(0,node);
#line 86
            node=0;
        }
    }
    return node;
}
void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size,
                          u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct) {
    ResourceLoadRequest *request;
    ResourceLoadRequest *scan;
    ResourceLoadRequest *resolved;
    CachedResource *node;
    u32 flags;
    u32 oldFlags;
    s32 busy;
    ResourceLoadRequest *allocated;

    acquire();
    find(key,&request);
    if (request!=0 && (u32)request->priority<=size) {
        addref(((CachedResource *)(request->node)));
#line 106
        stamp(((CachedResource *)(request->node)));
#line 107
        release();
        return ((void *)(request->node));
#line 109
    }
    /* Old legacy quirk erased: a direct request with no decoder waits on the cartridge worker thread. A native task step may
       not wait, so a step that can be run again has the request issued without waiting, noted as a miss, and answers 0.
       The step parks and runs again when the read lands. */
    if(direct!=0 && tag==0 && Sys_TaskAsyncActive()) {
        direct=0;
        Sys_TaskMiss();
    } else {
        direct |= g_resourceRequestManager.mask;
    }
    busy=0;
    if(direct!=0) allocated=Cache_AcquireLoadRequestWithEviction(0,mode);
    else {
        scan=((ResourceLoadRequest *)(g_resourceCompletionRequests.head));
#line 115
        while(scan!=0) {
            if(scan->key==key && size<=(u32)scan->priority) {busy=1;break;}
            scan=((ResourceLoadRequest *)(scan->next));
#line 118
        }

        if(direct==0 && busy) goto failed;
        allocated=Cache_AcquireLoadRequestWithEviction(0,mode);
    }
    request=allocated;
    if(request!=0) {
        if(tag!=0) flags=(mode&0x1C)|0x22;
        else flags=mode;
        ((request->extra) = (void *)(0));
#line 128
        node=allocate(size,flags);
        ((request->node) = (node));
#line 130
        if(((uintptr_t)(request->node))!=0) {
#line 131
            if(size&1) size++;
            request->key=key;
            request->priority=size;
            request->owner=owner;
            ((request->tag) = (tag));
#line 136
            request->mode=mode;
            List_RemoveIntrusive(&g_resourcePendingRequests,request);
            List_AppendIntrusive(&g_resourceCompletionRequests,request);
            if(direct!=0) {
                if(tag!=0) request->flags |= 4;
                release();
                Cartridge_ReadChunksAndWait(&g_cartridgeReadWorker,source,size,((void *)(((struct CachedResource *)(request->node))->data)));
#line 143
                if(tag!=0) Cache_SubmitResourceLoadAndWait(&g_resourceCacheWorker,request);
                acquire();
                if(tag!=0) request->flags &= ~4;
                resolved=Cache_FinalizeResourceLoad(0,request,0);
                if(resolved!=0 && resolved!=request) addref(((CachedResource *)(resolved->node)));
#line 148
                release();
                if(resolved!=0) return ((void *)(resolved->node));
#line 150
                return 0;
            } else {
                oldFlags=request->flags;
                request->flags=oldFlags|2;
                if(tag!=0) request->flags=oldFlags|0xE;
                release();
                {
                    void *replyQueue = &g_resourceRequestManager;
                    Cartridge_SubmitReadChunks(&g_cartridgeReadWorker,source,size,((void *)(((struct CachedResource *)(request->node))->data)),replyQueue,(uintptr_t)request,0);
#line 159
                }
                return 0;
            }
        }
        Cache_RecycleLoadRequest(0,request);
    }
failed:
    release();
    return 0;
}
