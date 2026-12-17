
#if defined(VERSION_US_REV1)
extern char g_residentStrings1_us_rev1[];
extern char g_debuglinkTextBytes[];
extern char s_controllerPakText[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock22[10] = {
    { 0x800CB564u }, { 0x800CB560u }, { 0x800CB550u }, { 0u }, { 0u }, { 0u }, { 0x800CB574u }, { 0u },
    { 0x800CB588u }, { 0u },
};
#else
#line 6
void *k_ConstantsEncodedWordsBlock22[10] = {
    g_residentStrings1_us_rev1, g_debuglinkTextBytes, s_controllerPakText, 0,
    0, 0, (void *)(g_residentStrings1_us_rev1 + 16), 0,
    (void *)(g_residentStrings1_us_rev1 + 36), 0,
};
#endif
#endif
