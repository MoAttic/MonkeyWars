#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LISTNODE_H
#define COMMON_LISTNODE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"






struct Lists;


struct AudioChannelVoiceNode;
typedef struct AudioChannelVoiceNode AudioChannelVoiceNode;

struct AudioSpatialVoiceManagerView;
typedef struct AudioSpatialVoiceManagerView AudioSpatialVoiceManagerView;


struct AudioVoiceListLinks;
typedef struct AudioVoiceListLinks AudioVoiceListLinks;

struct Lists;
typedef struct Lists Lists;

struct AudioPendingSoundLinks;
typedef struct AudioPendingSoundLinks AudioPendingSoundLinks;


struct AudioPendingSoundLinks;
struct AudioPendingSoundLinks {
    void *prev;
#line 69
    void *next;
#line 70
};



struct AudioSpatialVoiceManagerView;


struct AudioVoiceListLinks;


extern float g_listenerPanCenterAndRange;




struct Font;
struct Font {
    char pad0[0xC];
    void *glyphs;
#line 131
};
struct Font;



extern float g_listenerPanCenterRadiusConstants[2];

struct NodeAudioWorldRecyclePendingSoundsByIdentifier;
struct NodeAudioWorldRecyclePendingSoundsByIdentifier {
    void *prev;
#line 161
    void *next;
#line 162
    s32 unused;
    s32 value;
};





struct AudioInstrumentPackView;
typedef struct AudioInstrumentPackView AudioInstrumentPackView;

struct AudioSoundCell;

struct NodeAudioWorldRecyclePendingSoundsByIdentifier;
typedef struct NodeAudioWorldRecyclePendingSoundsByIdentifier NodeAudioWorldRecyclePendingSoundsByIdentifier;

struct NodeAudioWorldRecyclePendingSoundsByIdentifier;




struct LinkAudioWorldQueuePrioritizedSound;
struct LinkAudioWorldQueuePrioritizedSound {
    void *prev;
#line 243
    void *next;
#line 244
};



struct AudioSoundCell;
typedef struct AudioSoundCell AudioSoundCell;




struct LinkAudioWorldQueuePrioritizedSound;
typedef struct LinkAudioWorldQueuePrioritizedSound LinkAudioWorldQueuePrioritizedSound;

struct AudioPriorityQueueManagerView;


struct AudioPriorityQueueManagerView;
typedef struct AudioPriorityQueueManagerView AudioPriorityQueueManagerView;




struct ListHead;
struct ListHead {
    void *prev;
#line 292
    void *next;
#line 293
};

struct ListHead;
typedef struct ListHead ListHead;










struct LinkPair;
typedef struct LinkPair LinkPair;




struct LinkPair;

struct AudioInstrumentPackView;

extern s16 SoundInfo_GetGroup(void *);
extern s16 SoundInfo_GetSample(void *);
extern s8 SoundInfo_GetPitch(void *);
struct RecordD90;
extern s16 Channel_SelectVoiceSlot(struct RecordD90 *, s32, s32, s16, s32);
#if defined(__has_include)
#endif
#endif
