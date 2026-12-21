#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MANAGER_H
#define COMMON_MANAGER_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct Manager;

extern int g_resourceSlotOwners[];

struct CachedResource;
typedef struct CachedResource CachedResource;

struct Manager;

struct NodeCacheRunResourceCompletionWorker;
typedef struct NodeCacheRunResourceCompletionWorker NodeCacheRunResourceCompletionWorker;


struct GeometryVariantByteView;
typedef struct GeometryVariantByteView GeometryVariantByteView;



struct CMemEntry;
struct CMemEntry {
    void *resource;
    s32 size;
    s32 references;
    s32 flags;
    s32 lastUsed;
    void *owner;
    void *next;
    void *key;
    void *pending;
    void *callback;
};

struct CachedResource;
struct ResourceLoadRequest;
struct CachedResource {
    void *data;
#line 43
    s32 dataSize;
    s32 count;
    s32 flags;
    s32 stamp;
    void *owner;
#line 48
};

struct ResourceLoadRequest {
    void *node;
#line 52
    void *extra;
#line 53
    s32 key;
    s32 priority;
    s32 flags;                         /* 0x10 */
    void *tag;
#line 57
    uintptr_t owner; /* Decoder context or numeric bank id. */
    s32 mode;                          /* 0x1C */
    void *replyQueue;
#line 60
    void *next;
    void *prev;
#line 61
};

struct ResourceHashEntry;
struct ResourceLoadRequest;
struct ResourceHashEntry {
    s32 key;
    void *value;
#line 68
    s32 reservedWord;
    void *next;
#line 70
};

struct Manager;
typedef struct Manager Manager;






struct RequestCacheRunResourceCompletionWorker;
typedef struct RequestCacheRunResourceCompletionWorker RequestCacheRunResourceCompletionWorker;

struct GeometryVariantByteView;

struct Manager;

struct NodeCacheRunResourceCompletionWorker;
struct NodeCacheRunResourceCompletionWorker {
    void *data;
#line 90
    s32 pad4;
    s32 count;
    s32 flags;
};

struct NodeCacheRunResourceCompletionWorker;
struct RequestCacheRunResourceCompletionWorker;
struct RequestCacheRunResourceCompletionWorker {
    void *node;
#line 99
    void *extra;
    s32 key, priority;
    s32 flags;
};

struct OwnerStaticInstanceDrawGeometryVariant;

struct CMemEntry;
typedef struct CMemEntry CMemEntry;


struct CachedResource;






extern int Statinst_AdvanceResourceKey(void);





struct LevelActor;




struct ActorResourceStatusView;
typedef struct ActorResourceStatusView ActorResourceStatusView;

struct ActorResourceStatusView;

struct ResourceHashEntry;
typedef struct ResourceHashEntry ResourceHashEntry;



struct OwnerStaticInstanceDrawGeometryVariant;
typedef struct OwnerStaticInstanceDrawGeometryVariant OwnerStaticInstanceDrawGeometryVariant;

struct ResourceHashEntry;

struct ResourceLoadRequest;
typedef struct ResourceLoadRequest ResourceLoadRequest;

struct CacheAllocationNodeView;

struct ResourceLoadRequest;








#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
