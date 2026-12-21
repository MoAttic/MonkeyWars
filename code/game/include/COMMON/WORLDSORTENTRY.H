#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WORLDSORTENTRY_H
#define COMMON_WORLDSORTENTRY_H
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "COMMON/SCHEDULER_TASK.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
typedef struct WorldSortEntry { void *item; f32 distance; } WorldSortEntry;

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
    OSMesgQueue row0[1];
    OSMesg row0Slots[8];
    OSMesgQueue row1[1];
    OSMesg row1Slots[8];
    char elements[0x2E0 - 0xB0];
    void *clientList;
    void *audioListHead;
    void *gfxListHead;
    void *audioListTail;
    void *gfxListTail;
    void *curRSPTask;
    void *curRDPTask;
    s32 frameCount;
    s32 doAudio;
};


extern int g_schedulerRdpBufferSetFlag;


struct SchedulerCurrentRspTaskView;
struct SchedulerCurrentRspTaskView {
    unsigned char padding_0[756];
    void *currentRspTask;
#line 65
};

struct LevelActor;
struct LevelActorArrayView;
struct LevelActorArrayView {
    char pad[0x138];
    void *actors;
#line 72
    s32 pad13C;
    s32 count;
};

extern float g_sceneImageVectorTolerance;







struct OSScClientWork;
struct OSScClientWork {
    void *next;
#line 87
    void *queue;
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
    OSMesg interruptSlots[8];
    OSMesgQueue commandQueue; /* 0x78 */
    OSMesg commandSlots[8];
    char task[0x230];
    void *clientList;
#line 126
    void *audioListHead;
#line 127
    void *gfxListHead;
#line 128
    void *audioListTail;
#line 129
    void *gfxListTail;
#line 130
    void *curRSPTask;
#line 131
    void *curRDPTask;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
