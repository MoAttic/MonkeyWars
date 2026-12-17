#define LIBAUDIO_HIDE_alFilterNew
#include "LIBAUDIO/libaudio.h"

void alFilterNew(void *filterStorage, void *pullHandler, void *parameterHandler, int filterType) {
    struct ALFilter_s *filter = filterStorage;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(filter->source, 0);
#else
#line 6
    filter->source = 0;
#endif
#line 7
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(filter->handler, pullHandler);
#else
#line 7
    filter->handler = pullHandler;
#endif
#line 8
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(filter->setParam, (s32 (*)(void *, s32, void *))parameterHandler);
#else
#line 8
    filter->setParam = (s32 (*)(void *, s32, void *))parameterHandler;
#endif
#line 9
    filter->inp = 0;
    filter->outp = 0;
    filter->type = filterType;
}


