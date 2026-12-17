#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef AUDIO_AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT_H
#define AUDIO_AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT_H
#include "COMMON/STATERECAT34.H"
struct AudioInstrumentPackView {
    unsigned char padding_0[11084];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr instrumentPack;
#else
#line 6
    void *instrumentPack;
#endif
#line 7
};
extern s32 Audio_GetVoiceMixValue(struct GameAudioContext *context);
extern void Audio_SetVoiceMixValue(struct GameAudioContext *context, s32 mixValue);
extern s32 Audio_CountSoundVoices(char *obj, s32 owner);
extern void * Audio_GetSoundPlayer(void *audioContext);
extern s32 Audio_PlayDialogGroup(struct GameAudioContext *audioContext, s32 group);
extern void Audio_StopContextDialog(s32 contextAddress);
extern void Audio_StopAudioByKey(struct GameAudioContext *context, s32 matchValue);
extern void Audio_StopAudioBySecondaryValue(struct GameAudioContext *context, s32 matchValue);
extern void Audio_StopAudioByMask(struct GameAudioContext *context, s32 matchMask);
extern void Audio_StopAudioExceptKey(void *context, s32 matchValue);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
