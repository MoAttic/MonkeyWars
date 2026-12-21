#include "COMMON/AUDIO_CONTEXT.H"
extern void rw_audio_csp_set_seq(void *, void *);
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
#include "RENDER/GETPACKSECTION.H"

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
    selection = Defs_FindSortedValue(((void *)(((struct GameAudioContext *)(state->context))->sequenceData)), ((struct GameAudioContext *)(state->context))->sequenceCount, index);
    if (selection != -1) {
        selection *= 2;
        result = GetPackSection(((void *)(((struct GameAudioContext *)(state->context))->sequenceIndex)), selection | 1);
        command = GetPackSection(((void *)(((struct GameAudioContext *)(state->context))->sequenceIndex)), selection);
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
    rw_audio_csp_set_vol(((void *)(track->sequencePlayer)), (s16)(s32) f0);
    track->currentVolume = f20;
}

void Sequencer_UpdateTrackVolume(void *trackState) {
    Track *o = trackState;
    f32 effectiveVolume;
    GameAudioContext *context;

    if (o->gainOverride != 0) {
        f32 prod = ((struct GameAudioContext *)(o->context))->green;
#line 79
        prod = prod * g_sequencerOverrideVolumePercentScale;
        effectiveVolume = (f32) (o->baseVolume);
        effectiveVolume = effectiveVolume * prod;
        effectiveVolume = effectiveVolume * o->overrideGain;
        goto do_update;
    }
    context = ((GameAudioContext *)(o->context));
#line 86
    effectiveVolume = (f32) (o->baseVolume) * (context->green * g_sequencerVolumePercentScale);
    if (context->dialogEnabled != 0) {
        effectiveVolume = effectiveVolume * (0.699999988079071f);
    }
    if (effectiveVolume != o->currentVolume) {
do_update:
        rw_audio_csp_set_vol(((void *)(o->sequencePlayer)), (s16) (s32) (effectiveVolume * g_sequencerContextVolumeScale[0]));
        o->currentVolume = effectiveVolume;
    }
}

void Sequencer_AttachTrackSequence(Track *track) {
    s32 i;
    f32 scaled;

    i = 0;
    extern void rw_audio_cseq_new(void *, const void *, const void *, s32);
    rw_audio_cseq_new(((void *)(track->sequence)), ((const void *)(track->midiHeader)),
                      ((void *)(((struct GameAudioContext *)(track->context))->sequenceIndex)),
                      ((struct GameAudioContext *)(track->context))->sequenceCount);
    rw_audio_csp_set_seq(((void *)(track->sequencePlayer)), ((void *)(track->sequence)));
    {
        extern uintptr_t rw_audio_control_file_bank(uintptr_t);
        rw_audio_csp_set_bank((void *)(__UINTPTR_TYPE__)track->sequencePlayer, (void *)rw_audio_control_file_bank(((uintptr_t)(track->sequenceTable))));
    }
#line 112
    do {
        rw_audio_csp_set_fx(((void *)(track->sequencePlayer)), i & 0xFF, 0);
        i++;
    } while (i < 20);

    scaled = (f32)track->baseVolume *
             (((struct GameAudioContext *)(track->context))->green * g_sequencerContextVolumeScale[1]);
#line 119
    rw_audio_csp_set_vol(((void *)(track->sequencePlayer)), (s16)(s32)(scaled * g_sequencerInitialVolumeScale));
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
