extern void alCSPSetSeq(void *, void *);
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/S1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "UTIL/TRACK_SEQUENCE_AND_VOLUME.H"
#include "COMMON/COMPRESSED_SEQUENCE_AND_EVENT_VIEWS.H"
#include "n64c_guest_al.h"
#include "COMMON/STATERECAT34.H"
#include "n64c_guest_al.h"
#include "stddef.h"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* ROM-grounded data: src/g_trackCommandFallbackDuration_TrackSequenceAndVolume.c */
const float g_trackCommandFallbackDuration[1] = {
    0.1f,
};

/* ROM-grounded data: src/g_trackNormalizedVolumeScale_TrackSequenceAndVolume.c */
const float g_trackNormalizedVolumeScale[1] = {
    32767.0f,
};

/* ROM-grounded data: src/g_trackContextVolumePercentScales_TrackSequenceAndVolume.c */
const float g_trackContextVolumePercentScales[2] = {
    0.01f, 0.01f,
};

extern f32 g_sequencerContextVolumeScale[2];
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
#include "COMMON.H"
extern f32 g_sequencerFallbackDuration;

void *Sequencer_SelectTrackSequence(Track *state, s32 index) {
    s32 selection;

    void *result;
    Resource *command;
    f32 duration;
#if __SIZEOF_POINTER__ > 4
    selection = Defs_FindSortedValue(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->resourceIndexTable, void *), GUEST_GET(state->context, struct AudioPlaybackContextView *)->resourceIndexCount, index);
    if (selection != -1) {
        selection *= 2;
        result = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->songs, void *), selection | 1);
        command = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->songs, void *), selection);
#else
#line 46
    selection = Defs_FindSortedValue(GUEST_PTR(state->context->resourceIndexTable, void *), state->context->resourceIndexCount, index);
    if (selection != -1) {
        selection *= 2;
        result = SetN64_GetPackSection(GUEST_PTR(state->context->songs, void *), selection | 1);
        command = SetN64_GetPackSection(GUEST_PTR(state->context->songs, void *), selection);
#endif
#line 51
        state->baseVolume = command->baseVolume;
        #if defined(VERSION_EU)
        duration = Menu_ExpandFloatHighWord(command->durationHighWord);
#else
        duration = Menu_ExpandFloatHighWord(command->durationHighWord);
#endif
        state->fadeDuration = duration;
        if (duration <= 0.0f) state->fadeDuration = g_sequencerFallbackDuration;
        return result;
    }
    return NULL;
}

void Sequencer_SetTrackVolume(void *trackState, f32 volume) {
    Track *track = trackState;
    f32 f20 = volume;
    f32 f0 = f20 * g_sequencerVolumeScale;
    alCSPSetVol(GUEST_PTR(track->sequencePlayer, void *), (s16)(s32) f0);
    track->currentVolume = f20;
}

void Sequencer_UpdateTrackVolume(void *trackState) {
    MusicTrackVolumeView *o = trackState;
    f32 effectiveVolume;
    GameAudioContext *context;

    if (o->gainOverrideActive != 0) {
#if __SIZEOF_POINTER__ > 4
        f32 prod = GUEST_GET(o->context, struct GameAudioContext *)->green;
#else
#line 78
        f32 prod = o->context->green;
#endif
#line 79
        prod = prod * g_sequencerOverrideVolumePercentScale;
        effectiveVolume = (f32) (o->baseVolume);
        effectiveVolume = effectiveVolume * prod;
        effectiveVolume = effectiveVolume * o->currentGain;
        goto do_update;
    }
#if __SIZEOF_POINTER__ > 4
    context = GUEST_GET(o->context, GameAudioContext *);
#else
#line 85
    context = o->context;
#endif
#line 86
    effectiveVolume = (f32) (o->baseVolume) * (context->green * g_sequencerVolumePercentScale);
    if (context->dialogEnabled != 0) {
        effectiveVolume = effectiveVolume * (0.699999988079071f);
    }
    if (effectiveVolume != o->appliedVolume) {
do_update:
        alCSPSetVol(GUEST_PTR(o->sequencePlayer, void *), (s16) (s32) (effectiveVolume * g_sequencerContextVolumeScale[0]));
        o->appliedVolume = effectiveVolume;
    }
}

void Sequencer_AttachTrackSequence(Track *track) {
    s32 i;
    f32 scaled;

    i = 0;
#ifdef RAGE_NO_SDK_AUDIO
    extern void rw_audio_cseq_new(void *, const void *, const void *, s32);
#if __SIZEOF_POINTER__ > 4
    rw_audio_cseq_new(GUEST_GET(track->sequence, void *), GUEST_GET(track->midiHeader, const void *),
                      GUEST_PTR(GUEST_GET(track->context, struct AudioPlaybackContextView *)->songs, void *),
                      GUEST_GET(track->context, struct AudioPlaybackContextView *)->resourceIndexCount);
#else
    rw_audio_cseq_new(track->sequence, track->midiHeader, GUEST_PTR(track->context->songs, void *),
                      track->context->resourceIndexCount);
#endif
#else
#if __SIZEOF_POINTER__ > 4
    alCSeqNew(GUEST_GET(track->sequence, struct ALCSeq_s *), GUEST_GET(track->midiHeader, struct ALCMidiHdr *));
#else
#line 107
    alCSeqNew(track->sequence, track->midiHeader);
#endif
#line 108
#endif
    alCSPSetSeq(GUEST_PTR(track->sequencePlayer, void *), GUEST_GET(track->sequence, void *));
#if defined(RAGE_NO_SDK_AUDIO) && __SIZEOF_POINTER__ > 4
    {
        extern u32 rw_audio_control_file_bank(u32);
        alCSPSetBank(track->sequencePlayer, (s32)rw_audio_control_file_bank(GUEST_GET_WORD(track->sequenceTable)));
    }
#else
    alCSPSetBank(GUEST_PTR(track->sequencePlayer, void *),
#if __SIZEOF_POINTER__ > 4
                  GUEST_PTR(GUEST_GET(track->sequenceTable, struct IntPair *)->second, void *));
#else
#line 111
                  GUEST_PTR(track->sequenceTable->second, void *));
#endif
#endif
#line 112
    do {
        alCSPSetChlFXMix(GUEST_PTR(track->sequencePlayer, void *), i & 0xFF, 0);
        i++;
    } while (i < 20);

    scaled = (f32)track->baseVolume *
#if __SIZEOF_POINTER__ > 4
             (GUEST_GET(track->context, struct AudioPlaybackContextView *)->volumePercent * g_sequencerContextVolumeScale[1]);
#else
#line 118
             (track->context->volumePercent * g_sequencerContextVolumeScale[1]);
#endif
#line 119
    alCSPSetVol(GUEST_PTR(track->sequencePlayer, void *), (s16)(s32)(scaled * g_sequencerInitialVolumeScale));
    track->currentVolume = scaled;
}

/* ROM-grounded data: rodata/unresolved/800C9120 */
const float g_trackContextVolumeScale[1] = {
    32767.0f,
};

/* ROM-grounded data: src/g_trackSequenceVolumeFactors_TrackSequenceAndVolume.c */
const float g_trackSequenceVolumeFactors[2] = {
    0.01f, 32767.0f,
};

#if defined(VERSION_EU_X)
unsigned int k_TrackSequenceAndVolumeEncodedWords[1] = {
    0x68696373,
};
#endif
