#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_AUDIO_CONTEXT_H
#define COMMON_AUDIO_CONTEXT_H
#include "TYPES.H"
#include "AUDIO/PLAYER_STATE_AND_PARAMETERS.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/PARAMSRECAT8V3.H"
#include "COMMON/LISTNODE.H"
#include "AUDIO/SONG_PLAYER_VIEWS.H"
#include "COMMON/ALBANK_S.H"
struct GameplayCamera;
typedef struct GameAudioContext GameAudioContext;
struct GameAudioContext {
    char pad0[0x24];
    s32 maximumSoundCount;
    s32 eventCount;
    void *soundHeap;
#line 14
    char pad30[0x7C - 0x30];
    void *font;
#line 16
    void *resource;
#line 17
    ALSndPlayer list[1]; /* +0x84, a single SDK sound player */
    s32 soundState; /* +0xD8, separately cleared before player construction */
    s16 handles[16]; /* +0xDC */
    u16 allocatedSounds;
    u8 reservedFE[4];
    s16 selectedHandle; /* +0x102 */
    s32 frame; /* 0x104 */
    s32 soundCounter; /* +0x108 */
    s32 playIdCounter; /* +0x10C: recursive-lock protected playback id */
    MenuRules lock;
    s32 lastInstrument; /* +0x130: previous randomized variant */
    s32 track; /* 0x134 */
    struct ChannelSet view[1];
    Track panel;
    ALHeap frames[1]; /* +0x1DA8; probe 20261019T012542972565Z */
    void *menu[1];
#line 34
    Voice voices[17]; /* 0x1DBC */
    void *soundData;
#line 36
    void *instrumentIndex;
#line 37
    void *sequenceIndex;
#line 38
    s32 instrumentCount;
    void *instrumentData;
#line 40
    void *envelopeData;
#line 41
    void *sequenceData;
#line 42
    s32 sequenceCount;
    u8 reserved2B68[8];
    void *table2B70;
#line 45
    void *table2B74;
#line 46
    void *table2B78;
#line 47
    s32 tableCount2B7C, tableCount2B80, tableCount2B84;
    void *selectedEntry;
#line 49
    s16 selectedSound; /* +0x2B8C: sound-bank entry being started, -1 idle */
    char pad2B8E[2];
    s32 selectedOwner; /* +0x2B90: owner id while its voices start, -1 otherwise */
    u8 randomPan; /* +0x2B94: random 0..127 pan of the last sound effect (0x40 centre) */
    char pad2B95[3];
    void *listenerCamera;
#line 55
    s32 effectMixOffset;
    f32 red;
    f32 green;
    f32 blue;
    s32 voiceMixValue;
    s32 spatialPanMode;
    s32 spatialAudioEnabled;
    s32 dialogEnabled;
    f32 alpha;
    struct DialogGroupPlayer dialog[1];
};
/* The game's audio context: SoundElement_InitializeContext initialises it through Sound_InitializeContext. */
extern struct GameAudioContext g_soundElementContext;

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
