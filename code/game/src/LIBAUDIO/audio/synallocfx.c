#include "LIBAUDIO/libaudio.h"


extern s32 alMainBusParam(void *bus, s32 param, void *source);




ALFxRef *alSynAllocFX(ALSynth *synth, s16 busNumber, ALSynConfig *config, ALHeap *heap) {
    s32 scaled = busNumber * 0x4C;
    s32 auxiliaryBus;

#if __SIZEOF_POINTER__ > 4
    alFxNew(GUEST_PTR(((s32)GUEST_GET_WORD(synth->auxBus)), struct ALFx *) + scaled + 0x20, config, heap);
    auxiliaryBus = ((s32)GUEST_GET_WORD(synth->auxBus)) + scaled;
    alFxParam(GUEST_PTR((auxiliaryBus + 0x20), int *), 1, auxiliaryBus);
    alMainBusParam(GUEST_GET(synth->mainBus, void *), 2, GUEST_PTR(((s32)GUEST_GET_WORD(synth->auxBus)) + scaled + 0x20, void *));
    return GUEST_PTR(((s32)GUEST_GET_WORD(synth->auxBus)), void **) + scaled + 0x20;
#else
#line 13
    alFxNew(GUEST_PTR(synth->auxBus + scaled + 0x20, void *), config, heap);
    auxiliaryBus = (s32)synth->auxBus + scaled;
    alFxParam((int *)(auxiliaryBus + 0x20), 1, auxiliaryBus);
    alMainBusParam(synth->mainBus, 2, GUEST_PTR(synth->auxBus + scaled + 0x20, void *));
    return GUEST_PTR(synth->auxBus + scaled + 0x20, void *);
#endif
#line 18
}

