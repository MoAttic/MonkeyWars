
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6CE4 */
extern char s_weaponVisText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_SShadowstextWords1[1] = {
    { 0x800E60CCu },
};
#else
#line 5
void *g_SShadowstextWords1[1] = {
    s_weaponVisText,
};
#endif

char s_shadowsText[24] = "3d shadows    :    on";
#endif
