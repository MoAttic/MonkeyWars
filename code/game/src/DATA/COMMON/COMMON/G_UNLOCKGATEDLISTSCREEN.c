#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_unlockGatedListScreen = { 0u };
#else
#line 2
void * g_unlockGatedListScreen = 0;
#endif
#endif
