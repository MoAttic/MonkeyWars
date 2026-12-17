#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_onScreenFontTexture = { 0u };
#else
#line 2
unsigned char * g_onScreenFontTexture = 0;
#endif
#endif
