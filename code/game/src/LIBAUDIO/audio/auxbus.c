#include "LIBAUDIO/libaudio.h"

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* alAuxBusPull: clears the aux left and right output buffers, then pulls every source filter of the bus into the command list. */
Acmd *alAuxBusPull(ALAuxBus_s *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALAuxBus_s *m = filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr *sources = GUEST_GET(m->sources, N64cGuestPtr *);
#else
#line 8
    ALFilter_s14 **sources = m->sources;
#endif
#line 9
    s32 i;

    aClearBuffer(ptr++, 0x6C0, outCount << 1);
    aClearBuffer(ptr++, 0x800, outCount << 1);

    for (i = 0; i < m->sourceCount; i++) {
#if __SIZEOF_POINTER__ > 4
        ALFilter_s14 *src = GUEST_GET(sources[i], ALFilter_s14 *);
        ptr = GUEST_GET_CB(src->handler, ALCmdHandler)(src, outp, outCount, sampleOffset, ptr);
#else
#line 15
        ptr = sources[i]->handler(sources[i], outp, outCount, sampleOffset, ptr);
#endif
#line 16
    }
    return ptr;
}
#endif

#if defined(VERSION_DE)
/* alAuxBusPull: clears the aux left and right output buffers, then pulls every source filter of the bus into the command list. */
Acmd *alAuxBusPull(ALAuxBus_s *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALAuxBus_s *m = filter;
    ALFilter_s14 **sources = m->sources;
    s32 i;

    aClearBuffer(ptr++, 0x6C0, outCount << 1);
    aClearBuffer(ptr++, 0x800, outCount << 1);

    for (i = 0; i < m->sourceCount; i++) {
        ptr = sources[i]->handler(sources[i], outp, outCount, sampleOffset, ptr);
    }
    return ptr;
}
#endif

#if defined(VERSION_US)

Acmd *alAuxBusPull(ALAuxBus_s *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALAuxBus_s *m = filter;
    ALFilter_s14 **sources = m->sources;
    s32 i;

    aClearBuffer(ptr++, 0x6C0, outCount << 1);
    aClearBuffer(ptr++, 0x800, outCount << 1);

    for (i = 0; i < m->sourceCount; i++) {
        ptr = sources[i]->handler(sources[i], outp, outCount, sampleOffset, ptr);
    }
    return ptr;
}
#endif

#if defined(VERSION_EU)
Acmd *alAuxBusPull(ALAuxBus_s *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALAuxBus_s *m = filter;
    ALFilter_s14 **sources = m->sources;
    s32 i;

    aClearBuffer(ptr++, 0x6C0, outCount << 1);
    aClearBuffer(ptr++, 0x800, outCount << 1);

    for (i = 0; i < m->sourceCount; i++) {
        ptr = sources[i]->handler(sources[i], outp, outCount, sampleOffset, ptr);
    }
    return ptr;
}
#endif

s32 alAuxBusParam(ALAuxBus_s *bus, s32 operation, s32 source) {
    int sourceCount;
    s32 *base;
    s32 count;

#if __SIZEOF_POINTER__ > 4
    base = GUEST_GET(bus->sources, s32 *);
#else
#line 79
    base = (s32 *)bus->sources;
#endif
#line 80
    if (operation == 2) {
        sourceCount = bus->sourceCount;
        count = sourceCount;
        base[count] = source;
        sourceCount = count + 1;
        bus->sourceCount = sourceCount;
    }
    return 0;
}
