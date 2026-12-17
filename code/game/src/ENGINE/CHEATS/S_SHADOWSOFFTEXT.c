
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6D00 */
extern char s_shadowsText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_shadowsText_PointerWord[1] = {
    { 0x800E60E8u },
};
#else
#line 5
void * s_shadowsText_PointerWord[1] = {
    (void *)&s_shadowsText,
};
#endif

char s_shadowsOffText[24] = "3d shadows    :   off";
#endif
