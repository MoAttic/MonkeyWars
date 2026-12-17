#include "LIBAUDIO/libaudio.h"

void alSndpDeallocate(ALSndPlayer *a, ALSndId b) {
    void *soundState;
#if __SIZEOF_POINTER__ > 4
    soundState = (b * 0x30) + GUEST_GET((((ALSndPlayer *) ((s8 *) a))->sndState), void *);
#else
#line 5
    soundState = (b * 0x30) + (((ALSndPlayer *) ((s8 *) a))->sndState);
#endif
#line 6
    if ((((ALSoundState *) ((s8 *) soundState))->state) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD((((ALSoundState *) ((s8 *) soundState))->sound), 0);
#else
#line 7
        (((ALSoundState *) ((s8 *) soundState))->sound) = 0;
#endif
#line 8
        if ((((ALSndPlayer *) ((s8 *) a))->target) == b) {
            (((ALSndPlayer *) ((s8 *) a))->target) = -1;
        }
    }
}

