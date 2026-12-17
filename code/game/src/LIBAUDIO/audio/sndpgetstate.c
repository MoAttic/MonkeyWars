#include "LIBAUDIO/libaudio.h"

s32 alSndpGetState(ALSndPlayer *soundPlayer) {
#if __SIZEOF_POINTER__ > 4
    return (((ALSoundState *) ((s8 *) ((((ALSndPlayer *) ((s8 *) soundPlayer))->target * 0x30) + GUEST_GET(((ALSndPlayer *) ((s8 *) soundPlayer))->sndState, void *))))->state);
#else
#line 4
    return (((ALSoundState *) ((s8 *) ((((ALSndPlayer *) ((s8 *) soundPlayer))->target * 0x30) + ((ALSndPlayer *) ((s8 *) soundPlayer))->sndState)))->state);
#endif
#line 5
}

