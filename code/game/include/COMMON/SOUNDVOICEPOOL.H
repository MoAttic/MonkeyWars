#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SOUNDVOICEPOOL_H
#define COMMON_SOUNDVOICEPOOL_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
/* Sound voices move between the available and playing lists. */
typedef struct SoundVoicePool {
    IntrusiveList available;
    IntrusiveList playing;
    s32 state;
} SoundVoicePool;

struct SongHeader;







extern float g_dialogPlaybackTimingConstants[2];

extern int g_lastPausedPoolSoundHandle;



struct CLoopingSoundData_t;
struct CLoopingSoundData_t {
    s32 previous;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 31
    struct CLoopingSoundData_t *next;
#endif
#line 32
    s32 value;
    s32 state;
    CVector3 m_vSoundPos; /* 0x10: sound source in world coordinates */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_vSoundPosPtr;
#else
#line 35
    void *m_vSoundPosPtr; /* 0x1C */
#endif
#line 36
};

struct CLoopingSoundData_t;

extern float g_dialogTempoScale;





struct Track;
typedef struct Track Track;



extern void SoundVoicePool_ResetNodeNoOp(void);

extern int g_lastStoppedPoolSoundHandle;


struct Resource;
typedef struct Resource Resource;


struct BankAudioStartDialogGroup;
struct BankAudioStartDialogGroup {
    char pad0[0x2B60];
    s32 table;
    s32 count;
};

struct BankAudioStartDialogGroup;
struct DialogGroupPlayer;



extern double g_dialogUnsignedTimeCorrection;




struct AudioVoiceControlSlotView;

struct AudioPlaybackContextView;
typedef struct AudioPlaybackContextView AudioPlaybackContextView;





struct SongHeader;
typedef struct SongHeader SongHeader;

struct Bank;
struct Bank {
    char pad0[0x2B50];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr songs;
#else
#line 92
    void *songs;
#endif
#line 93
};

struct Bank;
struct DialogPlaybackPlayer;

extern int g_lastStartedPoolSoundHandle;

struct Resource;
struct Resource {
    s32 baseVolume;
    u16 durationHighWord;
};

struct DialogGroupPlayer;
typedef struct DialogGroupPlayer DialogGroupPlayer;

struct AudioPlaybackContextView;
struct AudioPlaybackContextView {
    char pad[0x2B50];
    s32 songs;
    char p54[12];
    s32 resourceIndexTable;
    s32 resourceIndexCount;
    char p68[60];
    f32 volumePercent;
    char pa8[16];
    s32 musicAttenuated;
};

struct QueueRec;
typedef struct QueueRec QueueRec;

extern void SoundVoicePool_ResetNode(void *cLoopingSoundData);

struct CLoopingSoundData_t;
typedef struct CLoopingSoundData_t CLoopingSoundData;

struct QueueRec;
struct QueueRec {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sequence;
#else
#line 132
    void *sequence;
#endif
#line 133
    s32 head;
    u8 kind;
    s32 tail;
};

struct BankAudioStartDialogGroup;
typedef struct BankAudioStartDialogGroup BankAudioStartDialogGroup;




extern int g_lastResumedPoolSoundHandle;

struct AudioPlaybackContextView;
struct IntPair;
struct ALCMidiHdr;
struct ALCSeq_s;
struct Track;
struct Track {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr context;
#else
#line 152
    struct AudioPlaybackContextView *context;
#endif
#line 153
    s32 sequenceLoaded;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sequenceTable;
#else
#line 154
    struct IntPair *sequenceTable;
#endif
#line 155
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr midiHeader;
#else
#line 155
    struct ALCMidiHdr *midiHeader;
#endif
#line 156
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sequence;
#else
#line 156
    struct ALCSeq_s *sequence;
#endif
#line 157
    u32 sequencePlayer; /* a guest word: unsigned, so a handle word is never sign extended into a pointer argument */
    s32 playbackState;
    s32 playbackFlags;
    s32 fadeStartVolume;
    s32 baseVolume;
    s32 requestedSequence;
    f32 currentVolume;
    f32 fadeDuration;
    f32 fadeStep;
    s32 gainOverride;
    f32 overrideGain;
    f32 fadeResetValue; /* fade reset value */
};










struct Bank;
typedef struct Bank Bank;

struct DialogPlaybackPlayer;
typedef struct DialogPlaybackPlayer DialogPlaybackPlayer;




struct AudioHeapD844 {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr start;
#else
#line 190
    u8 *start;
#endif
#line 191
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cursor;
#else
#line 191
    u8 *cursor;
#endif
#line 192
    u32 size;
};
struct AudioRootD844 {
    char pad0[0x1DA8];
    struct AudioHeapD844 heap;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SOUNDVOICEPOOL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SOUNDVOICEPOOL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
