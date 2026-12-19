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
extern s32 g_resourceRecencyList;
extern unsigned char g_resourceHashEvenIndexMask[];
#define g_resourceHashEvenIndexMask STORAGE_VIEW(g_resourceHashEvenIndexMask, u32)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resourceHashBuckets;
#else
#line 18
extern ResourceHashEntry *g_resourceHashBuckets;
#endif
extern struct CartridgeReadWorker g_cartridgeReadWorker;
extern unsigned char g_resourceCacheFrameStamp[];
#define g_resourceCacheFrameStamp STORAGE_VIEW(g_resourceCacheFrameStamp, s32)
extern void List_MoveIntrusiveToHead(void *, s32);
extern void *Cache_AcquireLoadRequestWithEviction(s32, s32);
extern void *Cache_AcquireResourceNodeWithEviction(s32, s32);
extern void Cache_ReleasePendingResourceEntry(s32 unused0, s32 entryAddress);
extern void Cache_InsertResourceByAddress(s32 unused, void *object);
extern s32 Cache_SubmitResourceLoadAndWait(s32 *, ResourceLoadRequest *);
extern ResourceLoadRequest *Cache_FinalizeResourceLoad(s32 unused, ResourceLoadRequest *request, s32 dropReference);
extern void Cartridge_ReadChunksAndWait(struct CartridgeReadWorker *, u32, s32, void *);
extern void Cartridge_SubmitReadChunks(struct CartridgeReadWorker *, u32, s32, void *, struct Queue *, s32, s32);

static inline void acquire(void) {
    s32 count = g_resourceHeapLockUsers + 1;
    g_resourceHeapLockUsers = count;
    if (count != 1) {
        osRecvMesg(g_resourceRequestManager.lock, 0, 1);
    }
}
static inline void release(void) {
    s32 count = g_resourceHeapLockUsers - 1;
    g_resourceHeapLockUsers = count;
    if (count != 0) {
        osSendMesg(g_resourceRequestManager.lock, 0, 1);
    }
}
static inline void find(u32 key, ResourceLoadRequest **out) {
#if __SIZEOF_POINTER__ > 4
    ResourceHashEntry *node = GUEST_GET(g_resourceHashBuckets, ResourceHashEntry *) + (((key<<5)^(key>>1)^(key>>9)^(key>>17))&g_resourceHashEvenIndexMask);
#else
#line 50
    ResourceHashEntry *node = g_resourceHashBuckets + (((key<<5)^(key>>1)^(key>>9)^(key>>17))&g_resourceHashEvenIndexMask);
#endif
    if (node->key != key) goto not_initial;
#if __SIZEOF_POINTER__ > 4
    *out=GUEST_GET(node->value, ResourceLoadRequest *);
#else
#line 52
    *out=node->value;
#endif
#line 53
    goto done;
loop_found:
#if __SIZEOF_POINTER__ > 4
    *out=GUEST_GET(node->value, ResourceLoadRequest *);
#else
#line 55
    *out=node->value;
#endif
#line 56
    goto done;
not_initial:
    *out=0;
    if (node==0) goto done;
loop:
    if (node->key==key) goto loop_found;
#if __SIZEOF_POINTER__ > 4
    node=GUEST_GET(node->next, ResourceHashEntry *);
#else
#line 62
    node=node->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
    List_MoveIntrusiveToHead(&g_resourceRecencyList,GUEST_WORD(s32, node));
#else
#line 72
    List_MoveIntrusiveToHead(&g_resourceRecencyList,(s32)node);
#endif
#line 73
}
static inline CachedResource *allocate(u32 size, u32 flags) {
    CachedResource *node=Cache_AcquireResourceNodeWithEviction(0,flags);
    if (node!=0) {
        addref(node);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->data, Cache_AllocateHeapWithEviction(0,size,(flags>>5)&1,flags));
#else
#line 78
        node->data=Cache_AllocateHeapWithEviction(0,size,(flags>>5)&1,flags);
#endif
#line 79
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->data)!=0) {
#else
#line 79
        if (node->data!=0) {
#endif
#line 80
            node->dataSize=size;
            node->flags |= flags;
            Cache_InsertResourceByAddress(0,node);
        } else {
            if (--node->count==0) node->flags &= ~0x100;
#if __SIZEOF_POINTER__ > 4
            Cache_ReleasePendingResourceEntry(0,GUEST_WORD(s32, node));
#else
#line 85
            Cache_ReleasePendingResourceEntry(0,(s32)node);
#endif
#line 86
            node=0;
        }
    }
    return node;
}
void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size,
                          u32 mode, s32 owner, void *tag, const char *spare, u32 direct) {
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
#if __SIZEOF_POINTER__ > 4
        addref(GUEST_GET(request->node, CachedResource *));
#else
#line 105
        addref(request->node);
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
        stamp(GUEST_GET(request->node, CachedResource *));
#else
#line 106
        stamp(request->node);
#endif
#line 107
        release();
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(request->node, void *);
#else
#line 108
        return request->node;
#endif
#line 109
    }
    /* Old N64 quirk erased: a direct request with no decoder waits on the cartridge worker thread. A native task step may
       not wait, so a step that can be run again has the request issued without waiting, noted as a miss, and answers 0.
       The step parks and runs again when the read lands. */
    if(direct!=0 && tag==0 && n64c_native_task_async_active()) {
        direct=0;
        n64c_native_task_miss();
    } else {
        direct |= g_resourceRequestManager.mask;
    }
    busy=0;
    if(direct!=0) allocated=Cache_AcquireLoadRequestWithEviction(0,mode);
    else {
#if __SIZEOF_POINTER__ > 4
        scan=GUEST_GET(g_resourceRequestManager.active.head, ResourceLoadRequest *);
#else
#line 114
        scan=g_resourceRequestManager.active.head;
#endif
#line 115
        while(scan!=0) {
            if(scan->key==key && size<=(u32)scan->priority) {busy=1;break;}
#if __SIZEOF_POINTER__ > 4
            scan=GUEST_GET(scan->next, ResourceLoadRequest *);
#else
#line 117
            scan=scan->next;
#endif
#line 118
        }

        if(direct==0 && busy) goto failed;
        allocated=Cache_AcquireLoadRequestWithEviction(0,mode);
    }
    request=allocated;
    if(request!=0) {
        if(tag!=0) flags=(mode&0x1C)|0x22;
        else flags=mode;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(request->extra, 0);
#else
#line 127
        request->extra=0;
#endif
#line 128
        node=allocate(size,flags);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(request->node, node);
#else
#line 129
        request->node=node;
#endif
#line 130
#if __SIZEOF_POINTER__ > 4
        if(GUEST_GET_WORD(request->node)!=0) {
#else
#line 130
        if(request->node!=0) {
#endif
#line 131
            if(size&1) size++;
            request->key=key;
            request->priority=size;
            request->owner=owner;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_CB(request->tag, tag);
#else
#line 135
            request->tag=tag;
#endif
#line 136
            request->mode=mode;
            List_RemoveIntrusive(&g_resourceRequestManager.pending,request);
            List_AppendIntrusive(&g_resourceRequestManager.active,request);
            if(direct!=0) {
                if(tag!=0) request->flags |= 4;
                release();
#if __SIZEOF_POINTER__ > 4
                Cartridge_ReadChunksAndWait(&g_cartridgeReadWorker,source,size,GUEST_GET(GUEST_GET(request->node, struct CachedResource *)->data, void *));
#else
#line 142
                Cartridge_ReadChunksAndWait(&g_cartridgeReadWorker,source,size,request->node->data);
#endif
#line 143
                if(tag!=0) Cache_SubmitResourceLoadAndWait(&g_resourceCacheWorker,request);
                acquire();
                if(tag!=0) request->flags &= ~4;
                resolved=Cache_FinalizeResourceLoad(0,request,0);
#if __SIZEOF_POINTER__ > 4
                if(resolved!=0 && resolved!=request) addref(GUEST_GET(resolved->node, CachedResource *));
#else
#line 147
                if(resolved!=0 && resolved!=request) addref(resolved->node);
#endif
#line 148
                release();
#if __SIZEOF_POINTER__ > 4
                if(resolved!=0) return GUEST_GET(resolved->node, void *);
#else
#line 149
                if(resolved!=0) return resolved->node;
#endif
#line 150
                return 0;
            } else {
                oldFlags=request->flags;
                request->flags=oldFlags|2;
                if(tag!=0) request->flags=oldFlags|0xE;
                release();
                {
                    void *replyQueue = &g_resourceRequestManager;
#if __SIZEOF_POINTER__ > 4
                    Cartridge_SubmitReadChunks(&g_cartridgeReadWorker,source,size,GUEST_GET(GUEST_GET(request->node, struct CachedResource *)->data, void *),replyQueue,GUEST_WORD(s32, request),0);
#else
#line 158
                    Cartridge_SubmitReadChunks(&g_cartridgeReadWorker,source,size,request->node->data,replyQueue,(s32)request,0);
#endif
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
