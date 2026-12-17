
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6D58 */
extern char s_infiniteAmmoText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_infiniteAmmoText_PointerWord[1] = {
    { 0x800E6140u },
};
#else
#line 5
void * s_infiniteAmmoText_PointerWord[1] = {
    (void *)&s_infiniteAmmoText,
};
#endif

char s_infiniteAmmoOffText[24] = "infinite ammo :   off";
#endif
