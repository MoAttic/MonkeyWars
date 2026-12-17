#include "LIBAUDIO/libaudio.h"

/** Store the low byte of the third argument in an indexed 0x30-byte record. */
void alSndpSetPriority(ALSndPlayer *object, short index, unsigned char value) {
#if __SIZEOF_POINTER__ > 4
    (GUEST_GET(object->sndState, ALSoundState *))[index].priority = value;
#else
#line 5
    ((ALSoundState *)object->sndState)[index].priority = value;
#endif
#line 6
}
