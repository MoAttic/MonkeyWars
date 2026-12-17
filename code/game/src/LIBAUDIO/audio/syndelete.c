#include "LIBAUDIO/libaudio.h"

void alSynDelete(ALSynth *s) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(s->head, 0);
#else
#line 4
    s->head = 0;
#endif
#line 5
}
