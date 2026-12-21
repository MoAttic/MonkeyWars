extern void alCSPSetSeq(void *, void *);
#include "COMMON/SOUNDVOICEPOOL.H"
#include "stddef.h"
#include "COMMON/VERSION_CALLS.H"

/* Advances streamed music through fade, retry, loading and playback states while updating volume. */
#include "TYPES.H"
#include "COMMON/EXTERNS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LISTNODE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/VECTOR4F.H"
#include "n64c_guest_al.h"
#include "TEXTURE/SOUND_UPDATEAUDIOCONTEXT.H"
#include "TYPES.H"
#include "n64c_guest_al.h"
#include "COMMON/STATERECAT34.H"
#include "n64c_guest_al.h"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/COMPRESSED_SEQUENCE_AND_EVENT_VIEWS.H"
#include "n64c_guest_al.h"
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
extern f32 Menu_ExpandFloatHighWord(int);
static inline f32 fade_rate(Track *track,f32 time,f32 rate) {track->fadeDuration=time;return (f32)track->fadeStartVolume/(time*rate);}
/* Set when the music update returned to wait for a page the pager was asked for: the resume runs it again. */
int g_audioMusicRerun;

void Audio_UpdateMusicPlayback(Track *queue) {
    f32 sequenceFadeDuration;
    f32 initialVolume;
    f32 targetVolume;
    f32 fadeDuration;
    s32 unusedValue;
    s32 requestedSequence;
    s32 sectionIndex;
    s32 startupFrames;
    s32 sortedValueResult;
    s32 playbackState;
    s32 i;
    s32 nextPlaybackState;
    struct ALCMidiHdr *sequenceData;
    AudioPlaybackContextView *sequenceContext;
    struct Resource *sequenceInfo;
    AudioPlaybackContextView *volumeContext;
    struct ALCMidiHdr *selectedSequence;
    playbackState = queue->playbackState;
    switch (playbackState) { /* irregular */
    case 32:
        if (queue->playbackFlags & 4) {
            queue->playbackFlags = 0;
            g_musicRequestedTrack = -1;
            if (queue->requestedSequence >= 0) {
                queue->playbackState = 64;
                return;
            }
            queue->playbackState = 16;
            return;
        }
        return;
    case 256:
        if (queue->playbackFlags & 8) {
            queue->playbackState = 128;
            queue->playbackFlags = 0;
            return;
        }
        startupFrames = g_musicStartupFrameCount + 1;
        g_musicStartupFrameCount = startupFrames;
        if (startupFrames >= 10) {
            g_musicRequestedTrack = -1;
            queue->playbackState = 64;
            return;
        }
        break;
    case 64:
        requestedSequence = queue->requestedSequence;
        nextPlaybackState = 16;
        if (requestedSequence != -1) {
#if __SIZEOF_POINTER__ > 4
            sequenceContext = GUEST_GET(queue->context, AudioPlaybackContextView *);
#else
#line 75
            sequenceContext = queue->context;
#endif
#line 76
            sortedValueResult = Defs_FindSortedValue(GUEST_PTR(sequenceContext->resourceIndexTable, void *), sequenceContext->resourceIndexCount, requestedSequence);
#line 77
            sectionIndex = sortedValueResult;
            if (sectionIndex != -1) {
                sectionIndex *= 2;
                /* The audio worker runs this as a native task step, which has no thread a TLB miss could stop. A pack page the
                 * pager has not mapped is asked for and the read waits for the next step. Nothing is changed before this. */
                if (!native_task_pages_ready(GUEST_PTR(sequenceContext->songs, void *),
                                                  (2ul + 2ul * (unsigned long)sequenceContext->resourceIndexCount) * 4ul)) {
                    g_audioMusicRerun = 1;
                    return;
                }
#if __SIZEOF_POINTER__ > 4
                sequenceData = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(queue->context, struct AudioPlaybackContextView *)->songs, void *), sectionIndex | 1);
                sequenceInfo = SetN64_GetPackSection(GUEST_PTR(GUEST_GET(queue->context, struct AudioPlaybackContextView *)->songs, void *), sectionIndex);
#else
#line 80
                sequenceData = SetN64_GetPackSection(GUEST_PTR(queue->context->songs, void *), sectionIndex | 1);
                sequenceInfo = SetN64_GetPackSection(GUEST_PTR(queue->context->songs, void *), sectionIndex);
#endif
#line 82
                if (!native_task_pages_ready(sequenceInfo, sizeof *sequenceInfo)) {
                    g_audioMusicRerun = 1;
                    return;
                }
                queue->baseVolume = (s32) sequenceInfo->baseVolume;
                sequenceFadeDuration = Menu_ExpandFloatHighWord(sequenceInfo->durationHighWord);
                queue->fadeDuration = sequenceFadeDuration;
                if (sequenceFadeDuration <= 0.0f) {
                    queue->fadeDuration = g_musicDefaultFadeAndVolumeScale[0];
                }
                selectedSequence = sequenceData;
            } else {
                selectedSequence = NULL;
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(queue->midiHeader, selectedSequence);
#else
#line 92
            queue->midiHeader = selectedSequence;
#endif
#line 93
            if (selectedSequence == NULL) {
                queue->playbackState = 256;
                g_musicStartupFrameCount = 0;
                queue->playbackFlags = 0;
                return;
            }
            queue->playbackState = 128;
            queue->sequenceLoaded = 1;
        case 128:
            i = 0;
#ifdef RAGE_NO_SDK_AUDIO
            extern void rw_audio_cseq_new(void *, const void *, const void *, s32);
#if __SIZEOF_POINTER__ > 4
            rw_audio_cseq_new(GUEST_GET(queue->sequence, void *), GUEST_GET(queue->midiHeader, const void *),
                              GUEST_PTR(GUEST_GET(queue->context, struct AudioPlaybackContextView *)->songs, void *),
                              GUEST_GET(queue->context, struct AudioPlaybackContextView *)->resourceIndexCount);
#else
            rw_audio_cseq_new(queue->sequence, queue->midiHeader, GUEST_PTR(queue->context->songs, void *),
                              queue->context->resourceIndexCount);
#endif
#else
#if __SIZEOF_POINTER__ > 4
            alCSeqNew(GUEST_GET(queue->sequence, struct ALCSeq_s *), GUEST_GET(queue->midiHeader, struct ALCMidiHdr *));
#else
#line 108
            alCSeqNew(queue->sequence, queue->midiHeader);
#endif
#line 109
#endif
            alCSPSetSeq(GUEST_PTR(queue->sequencePlayer, void *), GUEST_GET(queue->sequence, void *));
#if __SIZEOF_POINTER__ > 4
#ifdef RAGE_NO_SDK_AUDIO
            {
                extern u32 rw_audio_control_file_bank(u32);
                alCSPSetBank(queue->sequencePlayer, (s32)rw_audio_control_file_bank(GUEST_GET_WORD(queue->sequenceTable)));
            }
#else
            alCSPSetBank(GUEST_PTR(queue->sequencePlayer, void *), GUEST_PTR(GUEST_GET(queue->sequenceTable, struct IntPair *)->second, void *));
#endif
#else
#line 111
            alCSPSetBank(GUEST_PTR(queue->sequencePlayer, void *), GUEST_PTR(queue->sequenceTable->second, void *));
#endif
#line 112
            do {
                alCSPSetChlFXMix(GUEST_PTR(queue->sequencePlayer, void *), i & 0xFF, 0);
                i += 1;
            } while (i < 20);
#if __SIZEOF_POINTER__ > 4
            initialVolume = (f32) queue->baseVolume * (GUEST_GET(queue->context, struct AudioPlaybackContextView *)->volumePercent * g_musicDefaultFadeAndVolumeScale[1]);
#else
#line 116
            initialVolume = (f32) queue->baseVolume * (queue->context->volumePercent * g_musicDefaultFadeAndVolumeScale[1]);
#endif
#line 117
            alCSPSetVol(GUEST_PTR(queue->sequencePlayer, void *), (s16) (s32) (initialVolume * g_musicVolumeAndFadeScale[0]));
            queue->currentVolume = initialVolume;
            alCSPPlay(GUEST_PTR(queue->sequencePlayer, void *));
            queue->playbackFlags = 0;
            queue->playbackState = 16;
            g_musicRequestedTrack = queue->requestedSequence;
            return;
        }
        goto block_44;
    case 16:
    default:
#if __SIZEOF_POINTER__ > 4
        if ((g_musicRequestedTrack > 0) && (alCSPGetState(GUEST_PTR(queue->sequencePlayer, void *)) == 0)) {
#else
#line 128
        if ((g_musicRequestedTrack > 0) && (alCSPGetState((void *)queue->sequencePlayer) == 0)) {
#endif
#line 129
            g_musicRequestedTrack = 0;
            queue->requestedSequence = 0;
        } else {
            if (queue->gainOverride != 0) {
                targetVolume = (f32) queue->baseVolume;
#if __SIZEOF_POINTER__ > 4
                targetVolume *= GUEST_GET(queue->context, struct AudioPlaybackContextView *)->volumePercent * g_musicVolumeAndFadeScale[1];
#else
#line 134
                targetVolume *= queue->context->volumePercent * g_musicVolumeAndFadeScale[1];
#endif
#line 135
                targetVolume *= queue->overrideGain;
                goto block_37;
            }
#if __SIZEOF_POINTER__ > 4
            volumeContext = GUEST_GET(queue->context, AudioPlaybackContextView *);
#else
#line 138
            volumeContext = queue->context;
#endif
#line 139
            targetVolume = (f32) queue->baseVolume * (volumeContext->volumePercent * g_musicPlaybackVolumeScale);
            if (volumeContext->musicAttenuated != 0) {
                targetVolume *= g_musicDuckedVolumeScale;
            }
            if (targetVolume != queue->currentVolume) {
block_37:
                alCSPSetVol(GUEST_PTR(queue->sequencePlayer, void *), (s16) (s32) (targetVolume * g_musicTargetVolumeToMidiScale));
                queue->currentVolume = targetVolume;
            }
        }
        if (queue->requestedSequence != g_musicRequestedTrack) {
            if (g_musicRequestedTrack > 0) {
                fadeDuration = queue->fadeDuration;
                queue->playbackFlags = 2;
                queue->playbackState = 32;
                queue->fadeStartVolume = (s32) (queue->currentVolume * g_musicCurrentVolumeToMidiScale);
                if (!(fadeDuration >= g_musicFadeDurationLimits[0])) {
                    fadeDuration = g_musicFadeDurationLimits[0];
                }
                queue->fadeStep = fade_rate(queue,fadeDuration,g_musicFadeDurationLimits[1]);
                return;
            }
            nextPlaybackState = 64;
            queue->playbackFlags = 0;
block_44:
            queue->playbackState = nextPlaybackState;
        }
        break;
    }
}
