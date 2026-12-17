#include "include_asm.h"

/* g_SchedHandlerspcompletionEncodedWordsBlock1.CPP */
/* ROM-grounded data: rodata/writable/800D299C */
#ifdef VERSION_DE
unsigned int g_SchedHandlerspcompletionEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x48800000, 0x00000001, 0x00000000, 0x800E4C00,
    0x00000800, 0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000,
};
#endif
#ifdef VERSION_EU
unsigned int g_SchedHandlerspcompletionEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x48800000, 0x00000001, 0x00000000, 0x800F4C00,
    0x00000800, 0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000,
};
#endif
#ifdef VERSION_EU_X
unsigned int g_SchedHandlerspcompletionEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x48800000, 0x00000001, 0x00000000, 0x800EEC00,
    0x00000800, 0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000,
};
#endif
#ifdef VERSION_US
unsigned int g_SchedHandlerspcompletionEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x48800000, 0x00000001, 0x00000000, 0x800E2C00,
    0x00000800, 0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000,
};
#endif
#ifdef VERSION_US_REV1
struct {
    float f0[4];
    unsigned int w4[11];
} g_SchedHandlerspcompletionEncodedWordsBlock1 = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0x48800000, 0x00000001, 0x00000000, 0x800E8C00, 0x00000800, 0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000 },
};
#endif

#if !(defined(VERSION_US) || defined(VERSION_US_REV1))
#if defined(VERSION_DE)
unsigned int D_src_55fe5453[63] = {
    0x00293DF0, 0x00293E6C, 0x00293E9C, 0x00293EB8, 0x00293F44, 0x00293FF0, 0x0029412C, 0x00294134,
    0x00294158, 0x002940D8, 0x002940F8, 0x00290A90, 0x002941B8, 0x002941DC, 0x00294200, 0x002942F0,
    0x00294320, 0x00294340, 0x0029436C, 0x00294374, 0x0029437C, 0x00294384, 0x002943A0, 0x00290C24,
    0x002943C4, 0x00294410, 0x00294418, 0x00294434, 0x00294488, 0x002944A8, 0x00294530, 0x00294560,
    0x00294580, 0x002944C4, 0x002944F4, 0x00294514, 0x0029459C, 0x002945D8, 0x002945F8, 0x002946A4,
    0x002947A8, 0x00293CE4, 0x00294614, 0x002947A8, 0x00293CE4, 0x002947B0, 0x002947B8, 0x002947C0,
    0x00294848, 0x002948C0, 0x00294938, 0x0029496C, 0x002949FC, 0x00294A74, 0x00294B6C, 0x00294B74,
    0x00294B7C, 0x00294B84, 0x00294B8C, 0x00294B94, 0x00294AA8, 0x00294AB0, 0x00294B64,
};
#endif
#if defined(VERSION_EU)
unsigned int D_src_55fe5453[63] = {
    0x00293F04, 0x00293F80, 0x00293FB0, 0x00293FCC, 0x00294058, 0x00294104, 0x00294240, 0x00294248,
    0x0029426C, 0x002941EC, 0x0029420C, 0x00290BA0, 0x002942DC, 0x00294300, 0x00294324, 0x00294414,
    0x00294444, 0x00294464, 0x00294490, 0x00294498, 0x002944A0, 0x002944A8, 0x002944C4, 0x00290D44,
    0x002944E8, 0x00294534, 0x0029453C, 0x00294558, 0x002945AC, 0x002945CC, 0x00294654, 0x00294684,
    0x002946A4, 0x002945E8, 0x00294618, 0x00294638, 0x002946C0, 0x002946FC, 0x0029471C, 0x002947C8,
    0x002948CC, 0x00293DF8, 0x00294738, 0x002948CC, 0x00293DF8, 0x002948D4, 0x002948DC, 0x002948E4,
    0x0029496C, 0x002949E4, 0x00294A5C, 0x00294A90, 0x00294B20, 0x00294B98, 0x00294C90, 0x00294C98,
    0x00294CA0, 0x00294CA8, 0x00294CB0, 0x00294CB8, 0x00294BCC, 0x00294BD4, 0x00294C88,
};
#endif
#if defined(VERSION_EU_X)
unsigned int D_src_55fe5453[63] = {
    0x00293F34, 0x00293FB0, 0x00293FE0, 0x00293FFC, 0x00294088, 0x00294134, 0x00294270, 0x00294278,
    0x0029429C, 0x0029421C, 0x0029423C, 0x00290BD0, 0x0029430C, 0x00294330, 0x00294354, 0x00294444,
    0x00294474, 0x00294494, 0x002944C0, 0x002944C8, 0x002944D0, 0x002944D8, 0x002944F4, 0x00290D74,
    0x00294518, 0x00294564, 0x0029456C, 0x00294588, 0x002945DC, 0x002945FC, 0x00294684, 0x002946B4,
    0x002946D4, 0x00294618, 0x00294648, 0x00294668, 0x002946F0, 0x0029472C, 0x0029474C, 0x002947F8,
    0x002948FC, 0x00293E28, 0x00294768, 0x002948FC, 0x00293E28, 0x00294904, 0x0029490C, 0x00294914,
    0x0029499C, 0x00294A14, 0x00294A8C, 0x00294AC0, 0x00294B50, 0x00294BC8, 0x00294CC0, 0x00294CC8,
    0x00294CD0, 0x00294CD8, 0x00294CE0, 0x00294CE8, 0x00294BFC, 0x00294C04, 0x00294CB8,
};
#endif
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded exact candidate, normalized from prior lane proof. */
extern char g_setN64_InitializeFrontendScreenStateEntry[];
extern char g_setN64_ExitSessionAndDisablePaksEntry[];
extern char g_setN64_DrawRoundTimeoutSessionEntry[];
extern char g_setN64_ResetSceneForIntroEntry[];
extern char g_setN64_AdvanceIntroForMemorySizeEntry[];
extern char g_setN64_DrawIntroBackdropEntry[];
extern char g_setN64_InitializeMode2Entry[];
extern char g_setN64_AdvanceToModeFiveEntry[];
extern char g_setN64_DrawCenteredIntroTextEntry[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_SchedHandlerspcompletionEncodedWords, 4, 36)
".long g_setN64_InitializeFrontendScreenStateEntry,g_setN64_ExitSessionAndDisablePaksEntry,g_setN64_DrawRoundTimeoutSessionEntry,g_setN64_ResetSceneForIntroEntry,g_setN64_AdvanceIntroForMemorySizeEntry,g_setN64_DrawIntroBackdropEntry,g_setN64_InitializeMode2Entry,g_setN64_AdvanceToModeFiveEntry\n"
".long g_setN64_DrawCenteredIntroTextEntry\n"
N64C_ASM_DATA_END);
#else
#line 89
unsigned int g_SchedHandlerspcompletionEncodedWords[9] = {
    (unsigned int)g_setN64_InitializeFrontendScreenStateEntry, (unsigned int)g_setN64_ExitSessionAndDisablePaksEntry, (unsigned int)g_setN64_DrawRoundTimeoutSessionEntry, (unsigned int)g_setN64_ResetSceneForIntroEntry, (unsigned int)g_setN64_AdvanceIntroForMemorySizeEntry, (unsigned int)g_setN64_DrawIntroBackdropEntry, (unsigned int)g_setN64_InitializeMode2Entry, (unsigned int)g_setN64_AdvanceToModeFiveEntry,
    (unsigned int)g_setN64_DrawCenteredIntroTextEntry,
};
#endif
#line 93
#endif
