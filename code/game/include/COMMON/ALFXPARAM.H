#ifndef COMMON_ALFXPARAM_H
#define COMMON_ALFXPARAM_H
#include "TYPES.H"

#include "COMMON/OSTHREAD_S.H"

#if defined(VERSION_US_REV1)
extern const unsigned char g_audioResamplerSourceText[];
#else
extern const char g_audioResamplerSourceText[];
#endif

extern int alFxParam(int *filter, int paramId, int param);

extern s32 s_sirawreadText;
extern const char g_audioAssertionConditionText[]; /* assert text in the image, not a word */
extern s32 g_audioAssertionSourceText;

extern const char g_peripheralReadAssertText[]; /* assert text in the image, not a word */
extern s32 s_pirawreadText;


extern s32 g_signalProcessorDmaAssertText;
extern s32 s_sprawdmaText;
#endif
