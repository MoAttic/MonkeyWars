#include "COMMON/AUDIO_CONTEXT.H"
#include "COMMON/EXTERNS.H"
#include "TYPES.H"
#include "COMMON/AUDIO_CONTEXT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "AUDIO/PLAYER_STATE_AND_PARAMETERS.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/COMPRESSED_SEQUENCE_AND_EVENT_VIEWS.H"
#include "COMMON/TRIPLE.H"
#include "AUDIO/AUDIO_UPDATEMUSICFADE.H"
#include "include_asm.h"

/* 8025D470_2.CPP */
void *rw_audio_heap_alloc(void *a, s32 b, void *c, s32 d, s32 e);

void rw_audio_csp_new(void *sequencePlayer, InitParams *config);

extern void rw_audio_csp_stop(void *player);

void Audio_InitializeMusicPlayer(Track *state, GameAudioContext *root) {
    struct AudioParamsD844 params;
    ((state->context) = (root));
#line 25
    state->playbackState = 16;
    state->requestedSequence = -1;
    state->playbackFlags = 0;
    params.count38 = 20;
    params.count1C = 192;
    params.kind = 20;
    ((params.context) = (root->frames));
#line 32
    params.value10 = 0;
    params.value14 = 0;
    params.value18 = 0;
    state->sequencePlayer = rw_audio_heap_alloc(0, 0, root->frames, 1, 124);
    state->sequence = rw_audio_heap_alloc(0, 0, root->frames, 1, 248);
    if (!state->sequencePlayer || !state->sequence) __builtin_trap();
    rw_audio_csp_new(state->sequencePlayer, &params);
#line 39
    state->baseVolume = 50;
    state->gainOverride = 0;
    state->currentVolume = k_musicPlayerInitialUnitValue_de;
    state->fadeDuration = k_musicPlayerInitialSecondValue_de;
    state->overrideGain = k_musicPlayerInitialUnitValue_de;
    state->fadeResetValue = k_musicPlayerInitialUnitValue_de;
}

void Audio_UpdateMusicFade(void *queue) {
    Track *o = queue;
    f32 currentGain;
    f32 targetGain;
    f32 nextGain;
    s32 nextVolume;

    if (o->playbackFlags & 2) {
        rw_audio_csp_set_vol(((void *)(o->sequencePlayer)), (s16)o->fadeStartVolume);
        nextVolume = (s32) ((f32) o->fadeStartVolume - o->fadeStep);
        o->fadeStartVolume = nextVolume;
        if (nextVolume <= 0) {
            o->fadeStartVolume = 0;
            rw_audio_csp_stop(((void *)(o->sequencePlayer)));
            o->playbackFlags |= 4;
        }
    } else if (o->gainOverride != 0) {
        currentGain = o->overrideGain;
        targetGain = o->fadeResetValue;
        if (targetGain < currentGain) {
            nextGain = currentGain - g_musicFadeGainStep;
            if (targetGain <= nextGain) {
                goto store;
            }
            goto clamp;
        }
        if (currentGain < targetGain) {
            nextGain = currentGain + (0.01666666753590107f);
            if (nextGain <= targetGain) {
                goto store;
            }
clamp:
            nextGain = targetGain;
store:
            o->overrideGain = nextGain;
        }
    }
}

/* 800C90F8.CPP */
/* ROM-grounded data: src/g_audio_LoadMusicSequenceConstantWords_AudioUpdatemusicfade.c */
const float g_audio_LoadMusicSequenceConstantWords[1] = {
    0.1f,
};
