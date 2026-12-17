#ifndef MENU_PLAYER_STATUS_TEXT_H
#define MENU_PLAYER_STATUS_TEXT_H
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage0Translations[];
extern N64cGuestPtr g_playerStatusMessage1Translations[];
extern N64cGuestPtr g_playerStatusMessage2Translations[];
extern N64cGuestPtr g_playerStatusMessage3Translations[];
extern N64cGuestPtr g_playerStatusMessage4Translations[];
extern N64cGuestPtr g_playerStatusMessage5Translations[];
extern N64cGuestPtr g_playerStatusMessage6Translations[];
extern N64cGuestPtr g_playerStatusMessage7Translations[];
extern N64cGuestPtr g_playerStatusMessage8Translations[];
extern N64cGuestPtr g_playerStatusMessage9Translations[];
extern N64cGuestPtr g_playerStatusMessage10Translations[];
extern N64cGuestPtr g_playerStatusMessage11Translations[];
extern N64cGuestPtr g_playerStatusMessage12Translations[];
extern N64cGuestPtr g_playerStatusMessage13Translations[];
extern N64cGuestPtr g_playerStatusMessage14Translations[];
#else
extern char *g_playerStatusMessage0Translations[];
extern char *g_playerStatusMessage1Translations[];
extern char *g_playerStatusMessage2Translations[];
extern char *g_playerStatusMessage3Translations[];
extern char *g_playerStatusMessage4Translations[];
extern char *g_playerStatusMessage5Translations[];
extern char *g_playerStatusMessage6Translations[];
extern char *g_playerStatusMessage7Translations[];
extern char *g_playerStatusMessage8Translations[];
extern char *g_playerStatusMessage9Translations[];
extern char *g_playerStatusMessage10Translations[];
extern char *g_playerStatusMessage11Translations[];
extern char *g_playerStatusMessage12Translations[];
extern char *g_playerStatusMessage13Translations[];
extern char *g_playerStatusMessage14Translations[];
#endif
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage0;
#else
#line 22
extern char *g_playerStatusMessage0;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage1;
#else
#line 23
extern char *g_playerStatusMessage1;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage2;
#else
#line 24
extern char *g_playerStatusMessage2;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage3;
#else
#line 25
extern char *g_playerStatusMessage3;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage4;
#else
#line 26
extern char *g_playerStatusMessage4;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage5;
#else
#line 27
extern char *g_playerStatusMessage5;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage6;
#else
#line 28
extern char *g_playerStatusMessage6;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage7;
#else
#line 29
extern char *g_playerStatusMessage7;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage8;
#else
#line 30
extern char *g_playerStatusMessage8;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage9;
#else
#line 31
extern char *g_playerStatusMessage9;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage10;
#else
#line 32
extern char *g_playerStatusMessage10;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage11;
#else
#line 33
extern char *g_playerStatusMessage11;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage12;
#else
#line 34
extern char *g_playerStatusMessage12;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage13;
#else
#line 35
extern char *g_playerStatusMessage13;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerStatusMessage14;
#else
#line 36
extern char *g_playerStatusMessage14;
#endif
#endif
#if __SIZEOF_POINTER__ > 4
#define RW_PST_RET(x) GUEST_GET(x, char *)
#else
#define RW_PST_RET(x) (x)
#endif
static inline char *playerStatusText0(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage0Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage0);
#else
#line 43
    return RW_PST_RET(g_playerStatusMessage0);
#endif
#endif
}
static inline char *playerStatusText1(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage1Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage1);
#else
#line 50
    return RW_PST_RET(g_playerStatusMessage1);
#endif
#endif
}
static inline char *playerStatusText2(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage2Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage2);
#else
#line 57
    return RW_PST_RET(g_playerStatusMessage2);
#endif
#endif
}
static inline char *playerStatusText3(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage3Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage3);
#else
#line 64
    return RW_PST_RET(g_playerStatusMessage3);
#endif
#endif
}
static inline char *playerStatusText4(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage4Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage4);
#else
#line 71
    return RW_PST_RET(g_playerStatusMessage4);
#endif
#endif
}
static inline char *playerStatusText5(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage5Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage5);
#else
#line 78
    return RW_PST_RET(g_playerStatusMessage5);
#endif
#endif
}
static inline char *playerStatusText6(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage6Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage6);
#else
#line 85
    return RW_PST_RET(g_playerStatusMessage6);
#endif
#endif
}
static inline char *playerStatusText7(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage7Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage7);
#else
#line 92
    return RW_PST_RET(g_playerStatusMessage7);
#endif
#endif
}
static inline char *playerStatusText8(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage8Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage8);
#else
#line 99
    return RW_PST_RET(g_playerStatusMessage8);
#endif
#endif
}
static inline char *playerStatusText9(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage9Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage9);
#else
#line 106
    return RW_PST_RET(g_playerStatusMessage9);
#endif
#endif
}
static inline char *playerStatusText10(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage10Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage10);
#else
#line 113
    return RW_PST_RET(g_playerStatusMessage10);
#endif
#endif
}
static inline char *playerStatusText11(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage11Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage11);
#else
#line 120
    return RW_PST_RET(g_playerStatusMessage11);
#endif
#endif
}
static inline char *playerStatusText12(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage12Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage12);
#else
#line 127
    return RW_PST_RET(g_playerStatusMessage12);
#endif
#endif
}
static inline char *playerStatusText13(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage13Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage13);
#else
#line 134
    return RW_PST_RET(g_playerStatusMessage13);
#endif
#endif
}
static inline char *playerStatusText14(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage14Translations[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
    return RW_PST_RET(g_playerStatusMessage14);
#else
#line 141
    return RW_PST_RET(g_playerStatusMessage14);
#endif
#endif
}
#undef RW_PST_RET
#endif
