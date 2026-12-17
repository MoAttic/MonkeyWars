
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6D3C */
extern char s_editLightText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_editLightText_PointerWord[1] = {
    { 0x800E6130u },
};
#else
#line 5
void * s_editLightText_PointerWord[1] = {
    (void *)&s_editLightText,
};
#endif

char s_infiniteAmmoText[24] = "infinite ammo :    on";
#endif
