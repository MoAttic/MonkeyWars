#include "LIBAUDIO/libaudio.h"











void alSynStopVoice(ALSynth *s, ALVoice *voice)
{
    struct ALSynth4C *synth = (struct ALSynth4C *)s;
  int updateSampleTime;
  void *controlUpdate;
  void *voiceFilter;
  ALSetParam fn;
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0)
#else
#line 20
  if ((((ALVoice *)(voice))->pvoice) != 0)
#endif
#line 21
  {
    controlUpdate = __allocParam();
    if (controlUpdate != 0)
    {
#if __SIZEOF_POINTER__ > 4
      updateSampleTime = (synth->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 25
      updateSampleTime = (synth->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 26
      ((AudioStopVoiceUpdate *)(controlUpdate))->type = AL_FILTER_STOP_VOICE;
      ((AudioStopVoiceUpdate *)(controlUpdate))->next = 0;
      ((AudioStopVoiceUpdate *)(controlUpdate))->delta = updateSampleTime;
#if __SIZEOF_POINTER__ > 4
      voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 29
      voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
      fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 30
      fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 31
      fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
    }
  }
}
