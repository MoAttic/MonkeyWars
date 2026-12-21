#ifndef AUDIO_ALSNDP_H
#define AUDIO_ALSNDP_H
#include "TYPES.H"
/* Sound-player calls shared by the audio units: stop a playing sound, and release one sample of it. */
extern void rw_audio_snd_stop(void *sound);
extern void rw_audio_snd_select(void *sound, s16 sample);
#endif
