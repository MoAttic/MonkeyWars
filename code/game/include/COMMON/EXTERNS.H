#ifndef COMMON_EXTERNS_H
#define COMMON_EXTERNS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"



#include "COMMON/SHAREDPLAYER.H"

#include "COMMON/LISTNODE.H"

#include "COMMON/RESIDENT_EVENT_HANDLER.H"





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
