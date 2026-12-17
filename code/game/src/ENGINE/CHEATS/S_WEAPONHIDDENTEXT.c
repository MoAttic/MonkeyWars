
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6CAC */
extern char s_thirdPersonDebugText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr s_thirdPersonDebugText_PointerWord[1] = {
    { 0x800E6094u },
};
#else
#line 5
void * s_thirdPersonDebugText_PointerWord[1] = {
    (void *)&s_thirdPersonDebugText,
};
#endif

char s_weaponHiddenText[24] = "weapon        :hidden";
#endif
