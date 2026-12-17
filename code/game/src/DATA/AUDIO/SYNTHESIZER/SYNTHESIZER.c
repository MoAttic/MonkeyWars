

/* g_audioSynthesizerSplitTextEu_Synthesizer.CPP */
#if defined(VERSION_EU)
unsigned int g_audioSynthesizerSplitTextEu[3] = {
    0xAFB10014, 0x0C0AC0DD, 0xAFB40018,
};
#endif

/* g_audioSynthesizerSplitTextUsRev1_Synthesizer.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_802BDEB4_us_rev1_padding_BEAB4 */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int g_audioSynthesizerSplitTextUsRev1[3] = {
    0x0C0B032C, 0x00000000, 0xAE020010,
};
#endif
#endif
