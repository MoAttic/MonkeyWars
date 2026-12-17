#include "LIBAUDIO/libaudio.h"





s32 _allocatePVoice(void *synth, void **selectedVoice, s16 requestedPriority) {
    s16 lowestPriority;
    s32 voiceStolen;
    s32 stolenResultCopy;
    void *candidateVoice;

    lowestPriority = requestedPriority;
#if __SIZEOF_POINTER__ > 4
    candidateVoice = GUEST_GET(((ALSynth4C *)synth)->pLameList.next, void *);
#else
#line 14
    candidateVoice = ((ALSynth4C *)synth)->pLameList.next;
#endif
#line 15
    voiceStolen = 0;
#if __SIZEOF_POINTER__ > 4
    if ((candidateVoice != 0) || (candidateVoice = GUEST_GET(((ALSynth4C *)synth)->pFreeList.next, void *), (candidateVoice != 0))) {
#else
#line 16
    if ((candidateVoice != 0) || (candidateVoice = ((ALSynth4C *)synth)->pFreeList.next, (candidateVoice != 0))) {
#endif
#line 17
        *selectedVoice = candidateVoice;
        alUnlink(candidateVoice);
        alLink(candidateVoice, &((ALSynth4C *)synth)->pAllocList.next);
    } else {
#if __SIZEOF_POINTER__ > 4
        candidateVoice = GUEST_GET(((ALSynth4C *)synth)->pAllocList.next, void *);
#else
#line 21
        candidateVoice = ((ALSynth4C *)synth)->pAllocList.next;
#endif
#line 22
        stolenResultCopy = voiceStolen;
        if (candidateVoice != 0) {
            do {
#if __SIZEOF_POINTER__ > 4
                if ((lowestPriority >= GUEST_GET(((AudioPhysicalVoiceStealView *)candidateVoice)->vvoice, struct Limit *)->limit) &&
#else
#line 25
                if ((lowestPriority >= ((AudioPhysicalVoiceStealView *)candidateVoice)->vvoice->limit) &&
#endif
#line 26
                    (((AudioPhysicalVoiceStealView *)candidateVoice)->offset == 0)) {
                    *selectedVoice = candidateVoice;
                    voiceStolen = 1;
#if __SIZEOF_POINTER__ > 4
                    lowestPriority = (s16)(u16)GUEST_GET(((AudioPhysicalVoiceStealView *)candidateVoice)->vvoice, struct Limit *)->limit;
#else
#line 29
                    lowestPriority = (s16)(u16)((AudioPhysicalVoiceStealView *)candidateVoice)->vvoice->limit;
#endif
#line 30
                }
#if __SIZEOF_POINTER__ > 4
                candidateVoice = GUEST_GET(((AudioPhysicalVoiceStealView *)candidateVoice)->next, void *);
#else
#line 31
                candidateVoice = ((AudioPhysicalVoiceStealView *)candidateVoice)->next;
#endif
#line 32
                stolenResultCopy = voiceStolen;
            } while (candidateVoice != 0);
        }
    }
    return voiceStolen;
}

