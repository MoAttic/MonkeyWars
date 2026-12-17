#include "include_asm.h"
#include "MENU/PAK_LOAD.H"

#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakThresholdBelow50Text, g_pakThresholdBelow150Text, g_pakThresholdBelow300Text, g_pakThresholdBelow500Text, g_pakThresholdBelow800Text, g_pakThresholdBelow1300Text;
#else
#line 5
extern char *g_pakThresholdBelow50Text, *g_pakThresholdBelow150Text, *g_pakThresholdBelow300Text, *g_pakThresholdBelow500Text, *g_pakThresholdBelow800Text, *g_pakThresholdBelow1300Text;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakThresholdBelow2000Text, g_pakThresholdBelow3000Text, g_pakThresholdBelow4500Text, g_pakThresholdBelow6500Text, g_pakThresholdBelow9999Text, g_pakThresholdAtLeast9999Text;
#else
#line 6
extern char *g_pakThresholdBelow2000Text, *g_pakThresholdBelow3000Text, *g_pakThresholdBelow4500Text, *g_pakThresholdBelow6500Text, *g_pakThresholdBelow9999Text, *g_pakThresholdAtLeast9999Text;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct { char pad0[0x14]; N64cGuestPtr text; } PakThresholdLabel;
#else
#line 7
typedef struct { char pad0[0x14]; char **text; } PakThresholdLabel;
#endif
/* Copies the 12-byte rank label chosen by the value g_pakProfileRankScore (banded 0, 50, 150, 300, 500, 800, 1300, 2000, 3000, 4500, 6500, 9999) into the text 8 bytes in; returns zero. */
s32 Snapshot_UpdateThresholdLabel(PakThresholdLabel *label) {
    u32 v = g_pakLoadedProfile.values[2];
    char *src = 0;
    char *dst;
    s32 i;
#if __SIZEOF_POINTER__ > 4
    if (v < 50) src = GUEST_GET(g_pakThresholdBelow50Text, char *);
#else
#line 14
    if (v < 50) src = g_pakThresholdBelow50Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 50 && v < 150) src = GUEST_GET(g_pakThresholdBelow150Text, char *);
#else
#line 15
    else if (v >= 50 && v < 150) src = g_pakThresholdBelow150Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 150 && v < 300) src = GUEST_GET(g_pakThresholdBelow300Text, char *);
#else
#line 16
    else if (v >= 150 && v < 300) src = g_pakThresholdBelow300Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 300 && v < 500) src = GUEST_GET(g_pakThresholdBelow500Text, char *);
#else
#line 17
    else if (v >= 300 && v < 500) src = g_pakThresholdBelow500Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 500 && v < 800) src = GUEST_GET(g_pakThresholdBelow800Text, char *);
#else
#line 18
    else if (v >= 500 && v < 800) src = g_pakThresholdBelow800Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 800 && v < 1300) src = GUEST_GET(g_pakThresholdBelow1300Text, char *);
#else
#line 19
    else if (v >= 800 && v < 1300) src = g_pakThresholdBelow1300Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 1300 && v < 2000) src = GUEST_GET(g_pakThresholdBelow2000Text, char *);
#else
#line 20
    else if (v >= 1300 && v < 2000) src = g_pakThresholdBelow2000Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 2000 && v < 3000) src = GUEST_GET(g_pakThresholdBelow3000Text, char *);
#else
#line 21
    else if (v >= 2000 && v < 3000) src = g_pakThresholdBelow3000Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 3000 && v < 4500) src = GUEST_GET(g_pakThresholdBelow4500Text, char *);
#else
#line 22
    else if (v >= 3000 && v < 4500) src = g_pakThresholdBelow4500Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 4500 && v < 6500) src = GUEST_GET(g_pakThresholdBelow6500Text, char *);
#else
#line 23
    else if (v >= 4500 && v < 6500) src = g_pakThresholdBelow6500Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if (v >= 6500 && v < 9999) src = GUEST_GET(g_pakThresholdBelow9999Text, char *);
#else
#line 24
    else if (v >= 6500 && v < 9999) src = g_pakThresholdBelow9999Text;
#endif
#if __SIZEOF_POINTER__ > 4
    else if ((s32)v >= 9999) src = GUEST_GET(g_pakThresholdAtLeast9999Text, char *);
#else
#line 25
    else if ((s32)v >= 9999) src = g_pakThresholdAtLeast9999Text;
#endif
    dst = *label->text;
    dst += 8;
    if (src != 0) {
        i = 0;
        do { *dst++ = *src++; i++; } while (i < 12);
    }
    return 0;
}
#endif
