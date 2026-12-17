
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6F58 */
extern char s_globalScalerText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_globalScalerText_PointerWord[1] = {
    { 0x800E6340u },
};
#else
#line 5
void * s_globalScalerText_PointerWord[1] = {
    (void *)&s_globalScalerText,
};
#endif

char s_musicNoneText[24] = "music         :  none";
#endif
