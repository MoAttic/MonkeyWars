#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LISTHEADER_H
#define COMMON_LISTHEADER_H
struct SharedPlayer;
struct LevelActor;
#ifndef COMMON_LISTHEADER_BODY_H
#define COMMON_LISTHEADER_BODY_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ListLinkHeader;
struct ListLinkHeader {
    void *head;
#line 15
    void *tail;
#line 16
    int count;
};

struct ListHeader;
typedef struct ListHeader ListHeader;

struct ListHeader;
struct ListHeader {
    void *head;
#line 25
    void *tail;
#line 26
    s32 count;
};

extern s16 Lists_ChooseWeightedEntry(s16 *weightedEntries);

struct Lists18;
typedef struct Lists18 Lists18;

extern void Link_SetActorStateBit(struct LevelActor *levelActor,
                                  struct Dest *behavior,
                                  struct Trigger *triggerRecord);

struct Trigger;
typedef struct Trigger Trigger;


struct ListLinkHeader;
typedef struct ListLinkHeader ListLinkHeader;

struct Lists18;
struct Lists18 {
    ListLinkHeader active;
    ListLinkHeader inactive;
};

extern void Link_SetTriggerTrackCallback(struct LevelActor *levelActor,
                                         struct Dest *behavior,
                                         struct Trigger *triggerRecord);

extern void Link_ClearActorStateBit(struct LevelActor *levelActor,
                                    struct Dest *behavior,
                                    struct Trigger *triggerRecord);

struct WeightedTable;
struct WeightedTable {
    s16 count;
    s16 entries[25][2]; /* 24 choices and the terminating entry */
    s16 reserved; /* Complete 0x68-byte caller storage. */
};



extern void Lists_InitFromPool(ListHeader *lists, void *pool, s32 stride, s32 count);



extern void Link_SetTriggerTrack(struct Trigger *triggerRecord);

struct Trigger;
struct Trigger {
    s32 mask;
    u16 actor;
    u16 trackArgument;
    u16 action;
    u16 owner;
    struct {
        struct {
            u16 messageArgument;
            u8 state;
            u8 id;
        } bytes;
    } flags;
    u8 sound;
    u8 table;
    u8 entry;
    u8 pad13;
};

struct WeightedTable;
typedef struct WeightedTable WeightedTable;


struct Dest;
extern s32 Action_ShowTriggerMessage(struct LevelActor *object, struct Dest *guard, struct SharedPlayer *actor);

extern CVector3 g_particleZeroVector;

#endif
#if defined(__has_include)
#endif
#endif
