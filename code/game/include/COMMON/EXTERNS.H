#ifndef COMMON_EXTERNS_H
#define COMMON_EXTERNS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"



#include "COMMON/SHAREDPLAYER.H"
extern void Audio_ResolveInstrumentSectionZero(void *instrument, s16 index);

#include "COMMON/LISTNODE.H"
extern int Audio_IsSoundInstanceLimitReached(AudioInstanceLimitOwner *obj, int id);

#include "COMMON/RESIDENT_EVENT_HANDLER.H"




extern void AudioWorld_RecyclePendingSoundsByKey(void *channelOwner, s32 matchingKey);
extern void AudioWorld_RecyclePendingSoundsByTrack(struct AudioPendingSoundListOwner *, s32);

extern void rw_audio_snd_priority(char *, short, unsigned char);
extern void rw_audio_snd_fx(char *, unsigned char);

#include "COMMON/VECTOR4F.H"

extern s32 g_musicRequestedTrack;
extern s32 g_musicStartupFrameCount;
extern f32 g_musicDefaultFadeAndVolumeScale[2];
extern f32 g_musicVolumeAndFadeScale[2];
extern f32 g_musicPlaybackVolumeScale;
extern f32 g_musicDuckedVolumeScale;
extern f32 g_musicTargetVolumeToMidiScale;
extern f32 g_musicCurrentVolumeToMidiScale;
extern f32 g_musicFadeDurationLimits[2];
#endif
