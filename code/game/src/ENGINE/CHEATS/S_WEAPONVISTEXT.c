
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6CC8 */
extern char s_weaponHiddenText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_weaponHiddenText_PointerWord[1] = {
    { 0x800E60B0u },
};
#else
#line 5
void * s_weaponHiddenText_PointerWord[1] = {
    (void *)&s_weaponHiddenText,
};
#endif

char s_weaponVisText[24] = "weapon        :   vis";
#endif
