#ifndef AUDIO_MUSIC_TRACK_H
#define AUDIO_MUSIC_TRACK_H
#include "TYPES.H"
typedef struct Track Track;
struct Track {
    void *context;
#line 153
    s32 sequenceLoaded;
    void *sequenceTable;
#line 155
    void *midiHeader;
#line 156
    void *sequence;
#line 157
    void *sequencePlayer;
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
#endif
