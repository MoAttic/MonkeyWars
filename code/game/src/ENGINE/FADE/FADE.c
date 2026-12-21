#include "COMMON/AUDIO_CONTEXT.H"
extern void rw_audio_csp_set_seq(void *, void *);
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
#include "RENDER/GETPACKSECTION.H"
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
    GameAudioContext *sequenceContext;
    struct Resource *sequenceInfo;
    GameAudioContext *volumeContext;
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
            sequenceContext = ((GameAudioContext *)(queue->context));
#line 76
            sortedValueResult = Defs_FindSortedValue(((void *)(sequenceContext->sequenceData)), sequenceContext->sequenceCount, requestedSequence);
#line 77
            sectionIndex = sortedValueResult;
            if (sectionIndex != -1) {
                sectionIndex *= 2;
                /* The audio worker runs this as a native task step, which has no thread a TLB miss could stop. A pack page the
                 * pager has not mapped is asked for and the read waits for the next step. Nothing is changed before this. */
                if (!Sys_TaskPagesReady(((void *)(sequenceContext->sequenceIndex)),
                                                  (2ul + 2ul * (unsigned long)sequenceContext->sequenceCount) * 4ul)) {
                    g_audioMusicRerun = 1;
                    return;
                }
                sequenceData = GetPackSection(((void *)(((struct GameAudioContext *)(queue->context))->sequenceIndex)), sectionIndex | 1);
                sequenceInfo = GetPackSection(((void *)(((struct GameAudioContext *)(queue->context))->sequenceIndex)), sectionIndex);
#line 82
                if (!Sys_TaskPagesReady(sequenceInfo, sizeof *sequenceInfo)) {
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
            ((queue->midiHeader) = (selectedSequence));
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
            extern void rw_audio_cseq_new(void *, const void *, const void *, s32);
            rw_audio_cseq_new(((void *)(queue->sequence)), ((const void *)(queue->midiHeader)),
                              ((void *)(((struct GameAudioContext *)(queue->context))->sequenceIndex)),
                              ((struct GameAudioContext *)(queue->context))->sequenceCount);
            rw_audio_csp_set_seq(((void *)(queue->sequencePlayer)), ((void *)(queue->sequence)));
            {
                extern uintptr_t rw_audio_control_file_bank(uintptr_t);
                rw_audio_csp_set_bank((void *)(__UINTPTR_TYPE__)queue->sequencePlayer, (void *)rw_audio_control_file_bank(((uintptr_t)(queue->sequenceTable))));
            }
#line 112
            do {
                rw_audio_csp_set_fx(((void *)(queue->sequencePlayer)), i & 0xFF, 0);
                i += 1;
            } while (i < 20);
            initialVolume = (f32) queue->baseVolume * (((struct GameAudioContext *)(queue->context))->green * g_musicDefaultFadeAndVolumeScale[1]);
#line 117
            rw_audio_csp_set_vol(((void *)(queue->sequencePlayer)), (s16) (s32) (initialVolume * g_musicVolumeAndFadeScale[0]));
            queue->currentVolume = initialVolume;
            rw_audio_csp_play(((void *)(queue->sequencePlayer)));
            queue->playbackFlags = 0;
            queue->playbackState = 16;
            g_musicRequestedTrack = queue->requestedSequence;
            return;
        }
        goto block_44;
    case 16:
    default:
        if ((g_musicRequestedTrack > 0) && (rw_audio_csp_state(((void *)(queue->sequencePlayer))) == 0)) {
#line 129
            g_musicRequestedTrack = 0;
            queue->requestedSequence = 0;
        } else {
            if (queue->gainOverride != 0) {
                targetVolume = (f32) queue->baseVolume;
                targetVolume *= ((struct GameAudioContext *)(queue->context))->green * g_musicVolumeAndFadeScale[1];
#line 135
                targetVolume *= queue->overrideGain;
                goto block_37;
            }
            volumeContext = ((GameAudioContext *)(queue->context));
#line 139
            targetVolume = (f32) queue->baseVolume * (volumeContext->green * g_musicPlaybackVolumeScale);
            if (volumeContext->dialogEnabled != 0) {
                targetVolume *= g_musicDuckedVolumeScale;
            }
            if (targetVolume != queue->currentVolume) {
block_37:
                rw_audio_csp_set_vol(((void *)(queue->sequencePlayer)), (s16) (s32) (targetVolume * g_musicTargetVolumeToMidiScale));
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
