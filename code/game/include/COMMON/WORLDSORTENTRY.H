#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_WORLDSORTENTRY_H
#define COMMON_WORLDSORTENTRY_H
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "COMMON/SCHEDULER_TASK.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
typedef struct WorldSortEntry { s32 item; f32 distance; } WorldSortEntry;

struct Def;
struct Def {
    s32 type;
    s32 flags; /* 0x4 */
    char pad8[0x20];
    s16 id;
};
struct Def;

struct LevelActorArrayView;
typedef struct LevelActorArrayView LevelActorArrayView;



extern float g_schedulerVideoYScale;

struct NearbySpecialActorView;

struct Shared_World;





struct Panel;
struct Panel {
    s16 active;
    char pad2[0x20 - 2];
    s16 mode;
    char pad22[0x40 - 0x22];
    char row0[24];
    char row0Slots[32];
    char row1[24];
    char row1Slots[32];
    char elements[0x2E0 - 0xB0];
    s32 clientList;
    s32 audioListHead;
    s32 gfxListHead;
    s32 audioListTail;
    s32 gfxListTail;
    s32 curRSPTask;
    s32 curRDPTask;
    s32 frameCount;
    s32 doAudio;
};


extern int g_schedulerRdpBufferSetFlag;


struct SchedulerCurrentRspTaskView;
struct SchedulerCurrentRspTaskView {
    unsigned char padding_0[756];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr currentRspTask;
#else
#line 64
    void *currentRspTask;
#endif
#line 65
};

struct LevelActor;
struct LevelActorArrayView;
struct LevelActorArrayView {
    char pad[0x138];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actors;
#else
#line 71
    struct LevelActor *actors;
#endif
#line 72
    s32 pad13C;
    s32 count;
};

extern float g_sceneImageVectorTolerance;







struct OSScClientWork;
struct OSScClientWork {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 86
    struct OSScClientWork *next;
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queue;
#else
#line 87
    OSMesgQueue *queue;
#endif
#line 88
};




struct SchedulerTaskFlagsView;
typedef struct SchedulerTaskFlagsView SchedulerTaskFlagsView;



struct OSSched;




struct SchedulerCommandQueueView;
typedef struct SchedulerCommandQueueView SchedulerCommandQueueView;

struct IntPair;


extern int g_schedulerShutdownPending;




struct OSScClientWork;
struct OSScTask_s;
struct OSSched;
struct OSSched {
    char pad0[0x20];
    s16 retraceMessage; /* 0x20 */
    char pad22[0x40 - 0x22];
    OSMesgQueue interruptQueue; /* 0x40 */
    char pad58[0x78 - 0x58];
    OSMesgQueue commandQueue; /* 0x78 */
    char pad90[0x2E0 - 0x90];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr clientList;
#else
#line 125
    struct OSScClientWork *clientList;
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr audioListHead;
#else
#line 126
    struct OSScTask_s *audioListHead;
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gfxListHead;
#else
#line 127
    struct OSScTask_s *gfxListHead;
#endif
#line 128
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr audioListTail;
#else
#line 128
    struct OSScTask_s *audioListTail;
#endif
#line 129
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gfxListTail;
#else
#line 129
    struct OSScTask_s *gfxListTail;
#endif
#line 130
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curRSPTask;
#else
#line 130
    struct OSScTask_s *curRSPTask;
#endif
#line 131
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curRDPTask;
#else
#line 131
    struct OSScTask_s *curRDPTask;
#endif
#line 132
    u32 frameCount;
    s32 doAudio;
};


struct ImageSet;
struct ImageSet {
    u16 columns;
    u16 rows;
    u16 width;
    u16 height;
};

struct ImageSet;
typedef struct ImageSet ImageSet;


struct OSScClientWork;
typedef struct OSScClientWork OSScClientWork;


struct SchedulerCurrentRspTaskView;
typedef struct SchedulerCurrentRspTaskView SchedulerCurrentRspTaskView;



struct OSSched;
typedef struct OSSched OSSched;

struct NearbySpecialActorView;
typedef struct NearbySpecialActorView NearbySpecialActorView;

struct NodeSchedHandleTaskCommands;
typedef struct NodeSchedHandleTaskCommands NodeSchedHandleTaskCommands;

struct SchedulerCommandQueueView;









struct Panel;
typedef struct Panel Panel;

struct NodeSchedHandleTaskCommands;
struct NodeSchedHandleTaskCommands {
    char pad0[8];
    u32 flags;
    char padC[4];
    s32 type;
};





struct SchedulerTaskFlagsView;
struct SchedulerTaskFlagsView {
    unsigned char padding_0[4];
    s32 state;
    unsigned char padding_8[8];
    s32 taskType;
};



extern f32 g_schedulerAudioDuration;
extern s32 g_schedulerRetraceCount;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_WORLDSORTENTRY_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_WORLDSORTENTRY_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
