#include "COMMON/EXTERNS.H"
#include "TYPES.H"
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
void *alHeapDBAlloc(void *a, s32 b, void *c, s32 d, s32 e);

void alCSPNew(void *sequencePlayer, InitParams *config);

extern void alCSPStop(void *player);

void Audio_InitializeMusicPlayer(struct AudioStateD844 *state, struct AudioRootD844 *root) {
    struct AudioParamsD844 params;
    void *player;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->root, root);
#else
#line 24
    state->root = root;
#endif
#line 25
    state->mode = 16;
    state->index = -1;
    state->flags = 0;
    params.count38 = 20;
    params.count1C = 192;
    params.kind = 20;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(params.context, &GUEST_GET(state->root, struct AudioRootD844 *)->heap);
#else
#line 31
    params.context = &state->root->heap;
#endif
#line 32
    params.value10 = 0;
    params.value14 = 0;
    params.value18 = 0;
#if __SIZEOF_POINTER__ > 4
#ifdef RAGE_NO_SDK_AUDIO
    {
        /* The player and its allocation are named only by these records, so the audio heap gives handle words of native
         * objects: a word stays good only while its object lives. */
        extern u32 rw_audio_heap_handle(const char *, s32, void *, s32, s32);
        u32 playerWord = rw_audio_heap_handle(0, 0, &GUEST_GET(state->root, struct AudioRootD844 *)->heap, 1, 124);
        GUEST_SET_WORD(state->player, playerWord);
        player = GUEST_PTR(playerWord, void *);
        alCSPNew(player, &params);
        GUEST_SET_WORD(state->allocation, rw_audio_heap_handle(0, 0, &GUEST_GET(state->root, struct AudioRootD844 *)->heap, 1, 248));
    }
#else
    player = GUEST_PTR(alHeapDBAlloc(0, 0, &GUEST_GET(state->root, struct AudioRootD844 *)->heap, 1, 124), void *);
    GUEST_SET(state->player, player);
    alCSPNew(player, &params);
    GUEST_SET(state->allocation, GUEST_PTR(alHeapDBAlloc(0, 0, &GUEST_GET(state->root, struct AudioRootD844 *)->heap, 1, 248), void *));
#endif
#else
#line 35
    player = alHeapDBAlloc(0, 0, &state->root->heap, 1, 124);
    state->player = player;
    alCSPNew(player, &params);
    state->allocation = alHeapDBAlloc(0, 0, &state->root->heap, 1, 248);
#endif
#line 39
    state->timer = 50;
    state->counter = 0;
    state->first = k_musicPlayerInitialUnitValue_de;
    state->second = k_musicPlayerInitialSecondValue_de;
    state->third = k_musicPlayerInitialUnitValue_de;
    state->fourth = k_musicPlayerInitialUnitValue_de;
}

void Audio_UpdateMusicFade(void *queue) {
    MusicTrackVolumeView *o = queue;
    f32 currentGain;
    f32 targetGain;
    f32 nextGain;
    s32 nextVolume;

    if (o->flags & 2) {
        alCSPSetVol(GUEST_PTR(o->sequencePlayer, void *), (s16)o->volume);
        nextVolume = (s32) ((f32) o->volume - o->fadeStep);
        o->volume = nextVolume;
        if (nextVolume <= 0) {
            o->volume = 0;
            alCSPStop(GUEST_PTR(o->sequencePlayer, void *));
            o->flags |= 4;
        }
    } else if (o->gainOverrideActive != 0) {
        currentGain = o->currentGain;
        targetGain = o->targetGain;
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
            o->currentGain = nextGain;
        }
    }
}

/* 800C90F8.CPP */
/* ROM-grounded data: src/g_audio_LoadMusicSequenceConstantWords_AudioUpdatemusicfade.c */
const float g_audio_LoadMusicSequenceConstantWords[1] = {
    0.1f,
};
