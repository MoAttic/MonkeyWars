#include "PORT/STORAGE_VIEW.H"

#if defined(VERSION_US_REV1)
extern char g_actorHandlerRun1_us_rev1[];
extern char g_actorHandlerRun3_us_rev1[];
extern char g_actorHandlerRun6_us_rev1[];
extern char g_actorHandlerRun8_us_rev1[];
extern char g_actorHandlerRun11_us_rev1[];
extern char g_actorHandlerRun14_us_rev1[];
extern char g_actorHandlerRun17_us_rev1[];
extern char g_ResourcesEncodedWordsBlock44[];
extern char g_ResourcesEncodedWordsBlock69[];
extern char g_ResourcesEncodedWordsBlock67[];
extern char g_ResourcesEncodedWordsBlock6[];
extern char g_ResourcesEncodedWordsBlock73[];
extern char g_ResourcesEncodedWordsBlock15[];
extern char g_ResourcesEncodedWordsBlock51[];
extern unsigned char g_supportingPlatformCollisionQuery[];
#define g_supportingPlatformCollisionQuery STORAGE_VIEW(g_supportingPlatformCollisionQuery, char[])
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ResourcesEncodedWordsBlock1[37] = {
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u }, { 0x800CDBA0u }, { 0x800CDBF0u }, { 0x800CDC40u },
    { 0x800CDC90u }, { 0x800CDCE0u }, { 0x800CDD30u }, { 0x800CDD80u }, { 0x800CDDD0u }, { 0x800CDE20u }, { 0x800CDE70u }, { 0x800CDEC0u },
    { 0x800CDF10u }, { 0x800CDF60u }, { 0x800CDFB0u }, { 0x801043B8u }, { 0u }, { 0u }, { 0u }, { 0u },
    { 0u }, { 0u }, { 0u }, { 0u }, { 0u },
};
#else
#line 18
void *k_ResourcesEncodedWordsBlock1[37] = {
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, g_actorHandlerRun1_us_rev1, g_actorHandlerRun3_us_rev1, g_actorHandlerRun6_us_rev1,
    g_actorHandlerRun8_us_rev1, g_actorHandlerRun11_us_rev1, g_actorHandlerRun14_us_rev1, g_actorHandlerRun17_us_rev1,
    g_ResourcesEncodedWordsBlock44, g_ResourcesEncodedWordsBlock69, g_ResourcesEncodedWordsBlock67, g_ResourcesEncodedWordsBlock6,
    g_ResourcesEncodedWordsBlock73, g_ResourcesEncodedWordsBlock15, g_ResourcesEncodedWordsBlock51, (void *)(g_supportingPlatformCollisionQuery + 128),
    0, 0, 0, 0,
    0, 0, 0, 0,
    0,
};
#endif
#endif
