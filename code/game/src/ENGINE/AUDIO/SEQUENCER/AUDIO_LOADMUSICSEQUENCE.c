#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/OSTHREAD_S.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "COMMON/STATERECAT34.H"
#include "AUDIO/AUDIO_LOADMUSICSEQUENCE.H"
#include "TYPES.H"
#include "OS/AUDIO_STOPMUSIC.H"

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ENTRYRECAT18V3.H"
#include "COMMON/S1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "UTIL/TRACK_SEQUENCE_AND_VOLUME.H"
#include "COMMON/STATERECAT34.H"
#include "n64c_guest_al.h"
#include "stddef.h"
#include "stddef.h"
#include "RENDER/SETN64_GETPACKSECTION.H"
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
#include "COMMON.H"
extern f32 g_musicSequenceFallbackDuration;

s32 Audio_LoadMusicSequence(Track *state, s32 index) {
    s32 selection;

    struct ALCMidiHdr *result;
    struct ALCMidiHdr *selected;
    Resource *command;
    f32 duration;
#if __SIZEOF_POINTER__ > 4
    selection = Defs_FindSortedValue(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->resourceIndexTable, void *), GUEST_GET(state->context, struct AudioPlaybackContextView *)->resourceIndexCount, index);
    if (selection != -1) {
        selection *= 2;
        selected = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->songs, void *), selection | 1);
        command = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(state->context, struct AudioPlaybackContextView *)->songs, void *), selection);
#else
#line 34
    selection = Defs_FindSortedValue(GUEST_PTR(state->context->resourceIndexTable, void *), state->context->resourceIndexCount, index);
    if (selection != -1) {
        selection *= 2;
        selected = SetN64_GetPackSection(GUEST_PTR(state->context->songs, void *), selection | 1);
        command = SetN64_GetPackSection(GUEST_PTR(state->context->songs, void *), selection);
#endif
#line 39
        state->baseVolume = command->baseVolume;
        #if defined(VERSION_EU)
        duration = Menu_ExpandFloatHighWord(command->durationHighWord);
#else
        duration = Menu_ExpandFloatHighWord(command->durationHighWord);
#endif
        state->fadeDuration = duration;
        if (duration <= 0.0f) state->fadeDuration = g_musicSequenceFallbackDuration;
        result = selected;
    } else {
        result = NULL;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->midiHeader, result);
#else
#line 51
    state->midiHeader = result;
#endif
#line 52
    return result != NULL;
}

/* Sets the sound fade state and derives its step from the clamped duration. */

void Audio_FadeOutMusic(MusicFadeState *musicState) {
    f32 fadeDuration;

    fadeDuration = musicState->fadeDuration;
    musicState->fadeMode = 2;
    musicState->playbackState = 32;
    musicState->currentMidiVolume = (s32) (musicState->volume * 32767.0f);
    if (!(fadeDuration >= 0.1f)) {
        fadeDuration = 0.1f;
    }
    musicState->fadeDuration = fadeDuration;
    musicState->requestedSequence = 0;
    musicState->fadeStep = (f32) ((f32) musicState->currentMidiVolume / (fadeDuration * 60.0f));
}

void Audio_EnableMusicGainOverride(Track *track) {
    track->gainOverride = 1;
    track->fadeResetValue = 0;
}

/** Clear offset 0x38 and initialize offset 0x40 from g_defaultMusicGain. */
void Audio_DisableMusicGainOverride(Track *track) {
    track->fadeResetValue = g_defaultMusicGain;
    track->gainOverride = 0;
}

s32 alCSPStop(void *);
void Audio_StopMusic(s32 a) {
#if __SIZEOF_POINTER__ > 4
    (((struct MusicStopState *) (GUEST_PTR(a, s8 *)))->stopSentinel) = -1;
    alCSPStop(GUEST_PTR((((struct MusicStopState *) (GUEST_PTR(a, s8 *)))->sequencePlayer), void *));
#else
#line 85
    (((struct MusicStopState *) ((s8 *) a))->stopSentinel) = -1;
    alCSPStop(GUEST_PTR((((struct MusicStopState *) ((s8 *) a))->sequencePlayer), void *));
#endif
#line 87
}
