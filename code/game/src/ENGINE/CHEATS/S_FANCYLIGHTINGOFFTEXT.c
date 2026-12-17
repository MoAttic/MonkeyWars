
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6D90 */
extern char s_fancyLightingText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_fancyLightingText_PointerWord[1] = {
    { 0x800E6178u },
};
#else
#line 5
void * s_fancyLightingText_PointerWord[1] = {
    (void *)&s_fancyLightingText,
};
#endif

char s_fancyLightingOffText[24] = "fancy lighting:   off";
#endif
