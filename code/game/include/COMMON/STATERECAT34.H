#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_STATERECAT34_H
#define COMMON_STATERECAT34_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"

extern void SoundElement_StopAudioByKey(s32 matchingKey);




extern void SoundElement_StopSoundsByIdentifier(s32 soundId);


extern void SoundElement_UpdateContext(void);


extern float g_defaultMusicGain;

extern float g_musicFadeGainStep;



extern float g_sequencerInitialVolumeScale;

struct Track;







extern void SoundElement_InitializeContext(void);








extern float g_sequencerVolumePercentScale;

extern float g_sequencerVolumeScale;
extern float g_sequencerOverrideVolumePercentScale;


extern int SoundElement_PlayFlatInstrument(int index);



extern void SoundElement_StopDialog(void);

extern void SoundElement_StopAudioByMask(s32 matchingFlags);

struct ALWaveTable_s;
extern s32 alLoadParam(void *, s32, struct ALWaveTable_s *);
extern s32 alEnvmixerParam(void *, s32, void *);

struct GameAudioContext;
extern s32 Sound_PlaySoundAtPosition(struct GameAudioContext *, s32, CVector3, void *trackedPosition, s32);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
