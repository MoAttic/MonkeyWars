
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6EDC */
extern char s_allRegionsText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_PakUpdatechoicetextWords1[1] = {
    { 0x800E62D0u },
};
#else
#line 5
void *g_PakUpdatechoicetextWords1[1] = {
    s_allRegionsText,
};
#endif

char g_singleRegionText[16] = "single region";
#endif
