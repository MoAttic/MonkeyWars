#include "DATA/SCENARIO_SETUP/G_ARENACOMPATIBILITYTABLE.H"

/* 800E4A84.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_arenaCompatibilityTable[192] = {
    0x000001A6, 0x00000158, 0x00000170, 0x000001A6, 0x00000157, 0x00000168, 0x00000158, 0x00000157,
    0x0000016E, 0x00000157, 0x00000159, 0x0000015A, 0x00000157, 0x0000019C, 0x00000175, 0x00000159,
    0x0000019C, 0x0000019B, 0x0000019C, 0x000001A7, 0x0000019D, 0x0000019C, 0x0000015D, 0x0000017C,
    0x0000019C, 0x0000015B, 0x0000019F, 0x0000015B, 0x0000015D, 0x0000016F, 0x0000015B, 0x00000162,
    0x00000180, 0x00000162, 0x0000015E, 0x00000172, 0x00000162, 0x0000015F, 0x00000181, 0x0000015F,
    0x000001A3, 0x000001A1, 0x0000015F, 0x00000160, 0x0000017F, 0x00000160, 0x000001A3, 0x000001A0,
    0x000001A3, 0x0000018A, 0x000001A5, 0x000001A3, 0x000001A8, 0x000001A4, 0x00000161, 0x00000167,
    0x000001B6, 0x00000161, 0x0000018A, 0x0000018B, 0x00000161, 0x000001A3, 0x000001A2, 0x00000163,
    0x00000167, 0x00000197, 0x00000163, 0x00000161, 0x00000185, 0x00000163, 0x0000015E, 0x00000187,
    0x00000164, 0x00000167, 0x000001B7, 0x00000164, 0x00000163, 0x00000184, 0x00000164, 0x0000015D,
    0x00000183, 0x0000015D, 0x00000163, 0x00000182, 0x0000015D, 0x0000015E, 0x0000017D, 0x0000015D,
    0x00000162, 0x00000173, 0x0000015E, 0x00000161, 0x00000186, 0x0000015E, 0x000001A3, 0x0000017E,
    0x0000015E, 0x0000015F, 0x00000171, 0x000001A8, 0x0000016D, 0x000001A9, 0x000001A8, 0x00000169,
    0x0000017A, 0x00000169, 0x0000016D, 0x00000176, 0x00000169, 0x0000016A, 0x00000177, 0x0000016D,
    0x0000016C, 0x000001AA, 0x0000016D, 0x0000016A, 0x000001AB, 0x0000016C, 0x0000016B, 0x00000188,
    0x0000016A, 0x0000016C, 0x00000189, 0x0000016A, 0x0000016B, 0x00000178, 0x0000016B, 0x0000017B,
    0x000001AD, 0x0000016B, 0x000001AF, 0x000001AC, 0x0000017B, 0x000001AF, 0x000001AE, 0x000001AF,
    0x0000018D, 0x000001B0, 0x000001AF, 0x000001B2, 0x000001B1, 0x0000018D, 0x0000018C, 0x00000190,
    0x0000018D, 0x00000179, 0x0000018E, 0x000001B2, 0x0000018D, 0x000001B3, 0x000001B2, 0x00000179,
    0x000001B4, 0x00000179, 0x0000018C, 0x0000018F, 0x00000179, 0x0000018A, 0x00000174, 0x0000018C,
    0x0000018A, 0x000001B5, 0x0000018A, 0x00000167, 0x000001B9, 0x0000018A, 0x00000165, 0x000001BA,
    0x00000167, 0x00000165, 0x00000198, 0x000001A7, 0x00000166, 0x0000019A, 0x000001A7, 0x00000165,
    0x000001B8, 0x00000166, 0x00000165, 0x00000199, 0x00000165, 0x00000191, 0x00000196, 0x00000191,
    0x00000192, 0x00000194, 0x00000192, 0x00000193, 0x00000195, 0x00000193, 0x0000019E, 0x0000015C,
};
#endif

/* 800E4D84.CPP */
#if defined(VERSION_US_REV1)
extern char g_Results_CreateResultsOptionsScreenPackedAddress242[];
extern char g_Results_ShowResultsPlayerModelsPackedAddress242[];
extern char g_Results_AnimateResultsOptionsScreenPackedAddress242[];
extern char g_Results_RenderResultsOptionsPreviewPackedAddress242[];
extern char g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242[];
extern char g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborTwoPackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborThreePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborOnePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborZeroPackedAddress242[];
extern char g_CTrialCatalogue_ExitTrialCataloguePackedAddress242[];
extern char g_CTrialCatalogue_ConfirmTrialStagePackedAddress242[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_MenuEventHandlersPointerWords4, 4, 156)
".long 0x00000E07,0x0000000A,g_Results_ShowResultsPlayerModelsPackedAddress242,0x00000E08,0x0000000A,g_Results_AnimateResultsOptionsScreenPackedAddress242,0x0000000A,0x0000000A\n"
".long g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242,0x00000E0A,0x0000000A,g_Results_RenderResultsOptionsPreviewPackedAddress242,0x00000E06,0x0000000A,g_Results_CreateResultsOptionsScreenPackedAddress242,0x00000E03\n"
".long 0x0000000A,g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242,0x00000002,0x0000000A,g_CTrialCatalogue_ExitTrialCataloguePackedAddress242,0x00000001,0x0000000A,g_CTrialCatalogue_ConfirmTrialStagePackedAddress242\n"
".long 0x00000005,0x0000000A,g_CTrialCatalogue_SelectNeighborTwoPackedAddress242,0x00000006,0x0000000A,g_CTrialCatalogue_SelectNeighborThreePackedAddress242,0x00000008,0x0000000A\n"
".long g_CTrialCatalogue_SelectNeighborZeroPackedAddress242,0x00000007,0x0000000A,g_CTrialCatalogue_SelectNeighborOnePackedAddress242,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 47
unsigned int g_MenuEventHandlersPointerWords4[39] = {
    0x00000E07, 0x0000000A, (unsigned int)g_Results_ShowResultsPlayerModelsPackedAddress242, 0x00000E08, 0x0000000A, (unsigned int)g_Results_AnimateResultsOptionsScreenPackedAddress242, 0x0000000A, 0x0000000A,
    (unsigned int)g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242, 0x00000E0A, 0x0000000A, (unsigned int)g_Results_RenderResultsOptionsPreviewPackedAddress242, 0x00000E06, 0x0000000A, (unsigned int)g_Results_CreateResultsOptionsScreenPackedAddress242, 0x00000E03,
    0x0000000A, (unsigned int)g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242, 0x00000002, 0x0000000A, (unsigned int)g_CTrialCatalogue_ExitTrialCataloguePackedAddress242, 0x00000001, 0x0000000A, (unsigned int)g_CTrialCatalogue_ConfirmTrialStagePackedAddress242,
    0x00000005, 0x0000000A, (unsigned int)g_CTrialCatalogue_SelectNeighborTwoPackedAddress242, 0x00000006, 0x0000000A, (unsigned int)g_CTrialCatalogue_SelectNeighborThreePackedAddress242, 0x00000008, 0x0000000A,
    (unsigned int)g_CTrialCatalogue_SelectNeighborZeroPackedAddress242, 0x00000007, 0x0000000A, (unsigned int)g_CTrialCatalogue_SelectNeighborOnePackedAddress242, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 54
#endif

/* 800E4E20.CPP */
#if defined(VERSION_US_REV1)
extern char g_Results_CreateResultsOptionsScreenPackedAddress242[];
extern char g_Results_ShowResultsPlayerModelsPackedAddress242[];
extern char g_Results_AnimateResultsOptionsScreenPackedAddress242[];
extern char g_Results_RenderResultsOptionsPreviewPackedAddress242[];
extern char g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242[];
extern char g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborTwoPackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborThreePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborOnePackedAddress242[];
extern char g_CTrialCatalogue_SelectNeighborZeroPackedAddress242[];
extern char g_CTrialCatalogue_ExitTrialCataloguePackedAddress242[];
extern char g_CTrialCatalogue_ConfirmTrialStagePackedAddress242[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_MenuEventHandlersPointerWords5, 4, 156)
".long 0x00000E07,0x0000000F,g_Results_ShowResultsPlayerModelsPackedAddress242,0x00000E08,0x0000000F,g_Results_AnimateResultsOptionsScreenPackedAddress242,0x0000000A,0x0000000F\n"
".long g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242,0x00000E0A,0x0000000F,g_Results_RenderResultsOptionsPreviewPackedAddress242,0x00000E06,0x0000000F,g_Results_CreateResultsOptionsScreenPackedAddress242,0x00000E03\n"
".long 0x0000000F,g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242,0x00000002,0x0000000F,g_CTrialCatalogue_ExitTrialCataloguePackedAddress242,0x00000001,0x0000000F,g_CTrialCatalogue_ConfirmTrialStagePackedAddress242\n"
".long 0x00000005,0x0000000F,g_CTrialCatalogue_SelectNeighborTwoPackedAddress242,0x00000006,0x0000000F,g_CTrialCatalogue_SelectNeighborThreePackedAddress242,0x00000008,0x0000000F\n"
".long g_CTrialCatalogue_SelectNeighborZeroPackedAddress242,0x00000007,0x0000000F,g_CTrialCatalogue_SelectNeighborOnePackedAddress242,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 70
unsigned int g_MenuEventHandlersPointerWords5[39] = {
    0x00000E07, 0x0000000F, (unsigned int)g_Results_ShowResultsPlayerModelsPackedAddress242, 0x00000E08, 0x0000000F, (unsigned int)g_Results_AnimateResultsOptionsScreenPackedAddress242, 0x0000000A, 0x0000000F,
    (unsigned int)g_CTrialCatalogue_HandleTrialOptionReleasePackedAddress242, 0x00000E0A, 0x0000000F, (unsigned int)g_Results_RenderResultsOptionsPreviewPackedAddress242, 0x00000E06, 0x0000000F, (unsigned int)g_Results_CreateResultsOptionsScreenPackedAddress242, 0x00000E03,
    0x0000000F, (unsigned int)g_CTrialCatalogue_CloseTrialOptionsScreenPackedAddress242, 0x00000002, 0x0000000F, (unsigned int)g_CTrialCatalogue_ExitTrialCataloguePackedAddress242, 0x00000001, 0x0000000F, (unsigned int)g_CTrialCatalogue_ConfirmTrialStagePackedAddress242,
    0x00000005, 0x0000000F, (unsigned int)g_CTrialCatalogue_SelectNeighborTwoPackedAddress242, 0x00000006, 0x0000000F, (unsigned int)g_CTrialCatalogue_SelectNeighborThreePackedAddress242, 0x00000008, 0x0000000F,
    (unsigned int)g_CTrialCatalogue_SelectNeighborZeroPackedAddress242, 0x00000007, 0x0000000F, (unsigned int)g_CTrialCatalogue_SelectNeighborOnePackedAddress242, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 77
#endif

/* 800E4EBC.CPP */
#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_GArenacompatibilitytablePointerWords1, 4, 52)
".long 0x3F19999A,0x00000E06,0x0000000E,g_Frontend_ClearLoadingHintsPackedAddress242,0x00000002,0x0000000E,g_Frontend_CloseMatchMenuPackedAddress242,0x00000001\n"
".long 0x0000000E,g_Frontend_HandleMatchMenuMessagePackedAddress242,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 81
unsigned int g_GArenacompatibilitytablePointerWords1[13] = {
    0x3F19999A, 0x00000E06, 0x0000000E, (unsigned int)g_Frontend_ClearLoadingHintsPackedAddress242, 0x00000002, 0x0000000E, (unsigned int)g_Frontend_CloseMatchMenuPackedAddress242, 0x00000001,
    0x0000000E, (unsigned int)g_Frontend_HandleMatchMenuMessagePackedAddress242, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 85
#endif
