#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_STATERECAT34_H
#define COMMON_STATERECAT34_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"









extern float g_defaultMusicGain;

extern float g_musicFadeGainStep;



extern float g_sequencerInitialVolumeScale;

struct Track;















extern float g_sequencerVolumePercentScale;

extern float g_sequencerVolumeScale;
extern float g_sequencerOverrideVolumePercentScale;







struct ALWaveTable_s;
extern s32 alLoadParam(void *, s32, struct ALWaveTable_s *);
extern s32 alEnvmixerParam(void *, s32, void *);

struct GameAudioContext;
#if defined(__has_include)
#endif
#endif
