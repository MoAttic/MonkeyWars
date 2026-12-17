
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E5E74_unclaimed_E6EF0 */
extern char g_singleRegionText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_OptionWords1[1] = {
    { 0x800E62E0u },
};
#else
#line 5
void *g_OptionWords1[1] = {
    g_singleRegionText,
};
#endif

char s_sendAllLinksText[16] = "send all links";
#endif
