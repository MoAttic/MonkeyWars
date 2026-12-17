#define LIBAUDIO_HIDE_alSaveParam
#include "LIBAUDIO/libaudio.h"

/* ALSAVEPULL.CPP */
/* 802B63E4_4.CPP */

/* save_3.c */
#if defined(VERSION_EU)
Acmd *alSavePull(ALSave_u1 *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p)
{
    Acmd *ptr = p;
    ALFilter_u1 *source = filter->filter.source;

    if (!source) {
        __assert(g_audioSaveAssertConditionText, g_audioSaveText, 0x22);
    }
    ptr = source->handler(source, outp, outCount, sampleOffset, ptr);
    aSetBuffer(ptr++, 0, 0, 0, outCount << 1);
    aInterleave(ptr++, 0x440, 0x580);
    aSetBuffer(ptr++, 0, 0, 0, outCount << 2);
    aSaveBuffer(ptr++, filter->dramout);
    return ptr;
}
#endif

/* save.c */
/* 802B63E4_3.CPP */

/* save.c */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1) || defined(VERSION_DE) || defined(VERSION_US)
Acmd *alSavePull(ALSave_u1 *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p)
{
    Acmd *ptr = p;
#if __SIZEOF_POINTER__ > 4
    ALFilter_u1 *source = GUEST_GET(filter->filter.source, ALFilter_u1 *);
#else
#line 34
    ALFilter_u1 *source = filter->filter.source;
#endif
#line 35

    if (!source) {
        __assert(g_audioSaveAssertConditionText, g_audioSaveText, 0x22);
    }
#if __SIZEOF_POINTER__ > 4
    ptr = GUEST_GET_CB(source->handler, ALCmdHandler)(source, outp, outCount, sampleOffset, ptr);
#else
#line 39
    ptr = source->handler(source, outp, outCount, sampleOffset, ptr);
#endif
#line 40
    aSetBuffer(ptr++, 0, 0, 0, outCount << 1);
    aInterleave(ptr++, 0x440, 0x580);
    aSetBuffer(ptr++, 0, 0, 0, outCount << 2);
    aSaveBuffer(ptr++, filter->dramout);
    return ptr;
}
#endif

/* save_2.c */
s32 alSaveParam(ALSave *saveFilter, s32 parameterId, ALFilter_s14 *parameterValue)
{
  switch (parameterId)
  {
    case 1:
#if __SIZEOF_POINTER__ > 4
      GUEST_SET(saveFilter->filter.source, parameterValue);
#else
#line 54
      saveFilter->filter.source = parameterValue;
#endif
#line 55
      goto ret0;

    case 6:
#if __SIZEOF_POINTER__ > 4
      saveFilter->dramout = GUEST_WORD(s32, parameterValue);
#else
#line 58
      saveFilter->dramout = GUEST_WORD(int, parameterValue);
#endif
#line 59

    default:
      ret0:
    return 0;

      return 0;

  }

}

/* save_bytes.c */
#if !(defined(VERSION_US))
/* ROM-grounded data: src/g_saveAssertExpressionText.c */
const unsigned char g_saveAssertExpressionText[4] = {
    0x45, 0x58, 0x00, 0x00,
};
#endif

/* save_text.c */
#if !(defined(VERSION_US))
/* ROM-grounded data: src/audioSaveTextPoolEuXUsRev1.c */
extern const unsigned char g_audioSaveText[];
#endif
