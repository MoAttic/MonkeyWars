
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6C90 */
extern char s_personText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_PakUpdateownermodetextWords1[1] = {
    { 0x800E6078u },
};
#else
#line 5
void *g_PakUpdateownermodetextWords1[1] = {
    s_personText,
};
#endif

char s_thirdPersonDebugText[24] = "person        :   3rd";
#endif
