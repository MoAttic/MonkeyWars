#ifndef MENU_PLAYER_STATUS_TEXT_H
#define MENU_PLAYER_STATUS_TEXT_H
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_playerStatusMessage0Translations[];
extern void *g_playerStatusMessage1Translations[];
extern void *g_playerStatusMessage2Translations[];
extern void *g_playerStatusMessage3Translations[];
extern void *g_playerStatusMessage4Translations[];
extern void *g_playerStatusMessage5Translations[];
extern void *g_playerStatusMessage6Translations[];
extern void *g_playerStatusMessage7Translations[];
extern void *g_playerStatusMessage8Translations[];
extern void *g_playerStatusMessage9Translations[];
extern void *g_playerStatusMessage10Translations[];
extern void *g_playerStatusMessage11Translations[];
extern void *g_playerStatusMessage12Translations[];
extern void *g_playerStatusMessage13Translations[];
extern void *g_playerStatusMessage14Translations[];
#else
extern void *g_playerStatusMessage0;
extern void *g_playerStatusMessage1;
extern void *g_playerStatusMessage2;
extern void *g_playerStatusMessage3;
extern void *g_playerStatusMessage4;
extern void *g_playerStatusMessage5;
extern void *g_playerStatusMessage6;
extern void *g_playerStatusMessage7;
extern void *g_playerStatusMessage8;
extern void *g_playerStatusMessage9;
extern void *g_playerStatusMessage10;
extern void *g_playerStatusMessage11;
extern void *g_playerStatusMessage12;
extern void *g_playerStatusMessage13;
extern void *g_playerStatusMessage14;
#endif
#define RW_PST_RET(x) ((char *)(x))
static inline char *playerStatusText0(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage0Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage0);
#endif
}
static inline char *playerStatusText1(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage1Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage1);
#endif
}
static inline char *playerStatusText2(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage2Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage2);
#endif
}
static inline char *playerStatusText3(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage3Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage3);
#endif
}
static inline char *playerStatusText4(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage4Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage4);
#endif
}
static inline char *playerStatusText5(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage5Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage5);
#endif
}
static inline char *playerStatusText6(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage6Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage6);
#endif
}
static inline char *playerStatusText7(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage7Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage7);
#endif
}
static inline char *playerStatusText8(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage8Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage8);
#endif
}
static inline char *playerStatusText9(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage9Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage9);
#endif
}
static inline char *playerStatusText10(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage10Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage10);
#endif
}
static inline char *playerStatusText11(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage11Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage11);
#endif
}
static inline char *playerStatusText12(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage12Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage12);
#endif
}
static inline char *playerStatusText13(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage13Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage13);
#endif
}
static inline char *playerStatusText14(void) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    return RW_PST_RET(g_playerStatusMessage14Translations[g_languageIndex]);
#else
    return RW_PST_RET(g_playerStatusMessage14);
#endif
}
#undef RW_PST_RET
#endif
