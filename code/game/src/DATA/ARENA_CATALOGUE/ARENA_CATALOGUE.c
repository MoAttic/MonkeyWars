

/* 800E4F60.CPP */
#if !(defined(VERSION_DE))
/* ROM-grounded data: rodata/writable/800E4F60 */
#ifdef VERSION_EU
unsigned short k_OvldatZeroWords[] = {
    0x0000, 0x0000, 0x0000,
#if defined(VERSION_EU)
    0x032D,
#endif
};
#endif
#ifdef VERSION_EU_X
unsigned short k_OvldatZeroWords[] = {
    0x0000, 0x0000, 0x0000,
#if defined(VERSION_EU_X)
    0x0331,
#endif
};
#endif
#ifdef VERSION_US
unsigned short k_OvldatZeroWords[] = {
    0x0000, 0x0000, 0x0000,
#if defined(VERSION_US)
    0x032D,
#endif
};
#endif
#ifdef VERSION_US_REV1
unsigned int k_OvldatZeroWords[1] = {
    0x00000000,
};
#endif
#endif

/* 800E4F64.CPP */
#if defined(VERSION_US_REV1)
#if !defined(VERSION_US_REV1) || !defined(RAGE_NO_SDK_AUDIO) || defined(RAGE_BOOT_IMAGE_SOURCE)
unsigned int g_catalogueArenaRecordWords[160] = {
    0x0000032D, 0x0000032F, 0x00000002, 0x00000000, 0x00000312, 0x00000330, 0x00000002, 0x00000001,
    0x00000311, 0x0000035C, 0x00000002, 0x00000002, 0x00000313, 0x00000343, 0x00000002, 0x00000003,
    0x0000031F, 0x00000321, 0x00000002, 0x00000004, 0x00000324, 0x00000314, 0x00000002, 0x00000005,
    0x0000034C, 0x00000349, 0x00000001, 0x00000006, 0x00000355, 0x0000035A, 0x00000000, 0x00000007,
    0x00000338, 0x0000033B, 0x00000003, 0x00000008, 0x00000320, 0x00000331, 0x00000002, 0x00000009,
    0x0000033F, 0x0000033D, 0x00000003, 0x0000000A, 0x00000323, 0x0000035B, 0x00000002, 0x0000000B,
    0x00000319, 0x0000031E, 0x00000002, 0x0000000C, 0x00000334, 0x00000342, 0x00000003, 0x0000000D,
    0x00000322, 0x00000325, 0x00000002, 0x0000000E, 0x0000034B, 0x0000034E, 0x00000001, 0x0000000F,
    0x00000354, 0x00000357, 0x00000000, 0x00000010, 0x0000031A, 0x0000031C, 0x00000002, 0x00000011,
    0x00000329, 0x00000326, 0x00000002, 0x00000012, 0x00000328, 0x0000032B, 0x00000002, 0x00000013,
    0x0000033E, 0x00000340, 0x00000003, 0x00000014, 0x00000344, 0x00000347, 0x00000001, 0x00000015,
    0x0000031B, 0x0000031D, 0x00000002, 0x00000016, 0x00000353, 0x00000356, 0x00000000, 0x00000017,
    0x00000327, 0x0000032A, 0x00000002, 0x00000018, 0x00000333, 0x00000336, 0x00000003, 0x00000019,
    0x00000345, 0x00000348, 0x00000001, 0x0000001A, 0x0000032E, 0x0000032C, 0x00000002, 0x0000001B,
    0x00000332, 0x00000335, 0x00000003, 0x0000001C, 0x0000034A, 0x0000034D, 0x00000001, 0x0000001D,
    0x00000350, 0x00000341, 0x00000003, 0x0000001E, 0x0000034F, 0x00000351, 0x00000003, 0x0000001F,
    0x0000033A, 0x00000337, 0x00000003, 0x00000020, 0x00000359, 0x00000358, 0x00000000, 0x00000021,
    0x00000346, 0x00000352, 0x00000001, 0x00000022, 0x00000339, 0x0000033C, 0x00000003, 0x00000023,
    0x00000316, 0xFFFFFFFF, 0x00000002, 0x00000000, 0x00000318, 0xFFFFFFFF, 0x00000003, 0x00000000,
    0x00000317, 0xFFFFFFFF, 0x00000001, 0x00000000, 0x00000315, 0xFFFFFFFF, 0x00000000, 0x00000000,
};
#endif
#endif

/* 800E51E4.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_cupCategoryZeroArenaControls[5] = {
    0x00000315, 0x00000355, 0x00000354, 0x00000353, 0x00000359,
};
#endif

/* 800E51F8.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_cupCategoryOneArenaControls[7] = {
    0x00000317, 0x00000346, 0x00000345, 0x00000344, 0x0000034C, 0x0000034B, 0x0000034A,
};
#endif

/* 800E5214.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_cupCategoryThreeArenaControls[11] = {
    0x00000318, 0x00000334, 0x00000333, 0x00000332, 0x0000033A, 0x00000339, 0x00000338, 0x0000033F,
    0x0000033E, 0x00000350, 0x0000034F,
};
#endif

/* 800E5240.CPP */
#if defined(VERSION_US_REV1)
unsigned int g_cupCategoryTwoArenaControls[17] = {
    0x00000316, 0x00000313, 0x00000324, 0x00000323, 0x00000322, 0x00000329, 0x00000328, 0x00000327,
    0x0000032E, 0x0000032D, 0x00000312, 0x00000311, 0x0000031F, 0x00000320, 0x00000319, 0x0000031A,
    0x0000031B,
};
#endif

/* 800E5284.CPP */
#if defined(VERSION_US_REV1)
extern char addrLow_CScenarioSetup_OpenScenarioSetupScreen[];
extern char g_frontend_DrawSetupResultPanelsEntry[];
extern char addrLow_ScenarioSetup_UpdateSetupTransition[];
extern char addrLow_ScenarioSetup_CloseSetupScreen[];
extern char addrLow_ScenarioSetup_ReturnSetupEventZeroAlt[];
extern char addrLow_ScenarioSetup_BeginSetupConfirmation[];
extern char addrLow_ScenarioSetup_SelectPreviousCatalogueItem[];
extern char addrLow_ScenarioSetup_SelectNextSetupItem[];
extern char addrLow_ScenarioSetup_SelectPreviousCatalogueCategory[];
extern char addrLow_ScenarioSetup_SelectNextCatalogueCategory[];
extern char addrLow_ScenarioSetup_EndSetupInput[];
extern char addrLow_ScenarioSetup_RefreshSetupScreen[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_scenarioSetupMenuEventHandlerWords, 4, 156)
".long 0x00000E08,0x00000014,addrLow_ScenarioSetup_UpdateSetupTransition,0x00000E07,0x00000014,addrLow_ScenarioSetup_ReturnSetupEventZeroAlt,0x0000000A,0x00000014\n"
".long addrLow_ScenarioSetup_BeginSetupConfirmation,0x00000E06,0x00000014,addrLow_CScenarioSetup_OpenScenarioSetupScreen,0x00000E03,0x00000014,addrLow_ScenarioSetup_CloseSetupScreen,0x00000E0A\n"
".long 0x00000014,g_frontend_DrawSetupResultPanelsEntry,0x00000002,0x00000014,addrLow_ScenarioSetup_EndSetupInput,0x00000001,0x00000014,addrLow_ScenarioSetup_RefreshSetupScreen\n"
".long 0x00000005,0x00000014,addrLow_ScenarioSetup_SelectPreviousCatalogueItem,0x00000006,0x00000014,addrLow_ScenarioSetup_SelectNextSetupItem,0x00000008,0x00000014\n"
".long addrLow_ScenarioSetup_SelectNextCatalogueCategory,0x00000007,0x00000014,addrLow_ScenarioSetup_SelectPreviousCatalogueCategory,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 110
unsigned int g_scenarioSetupMenuEventHandlerWords[39] = {
    0x00000E08, 0x00000014, (unsigned int)addrLow_ScenarioSetup_UpdateSetupTransition, 0x00000E07, 0x00000014, (unsigned int)addrLow_ScenarioSetup_ReturnSetupEventZeroAlt, 0x0000000A, 0x00000014,
    (unsigned int)addrLow_ScenarioSetup_BeginSetupConfirmation, 0x00000E06, 0x00000014, (unsigned int)addrLow_CScenarioSetup_OpenScenarioSetupScreen, 0x00000E03, 0x00000014, (unsigned int)addrLow_ScenarioSetup_CloseSetupScreen, 0x00000E0A,
    0x00000014, (unsigned int)g_frontend_DrawSetupResultPanelsEntry, 0x00000002, 0x00000014, (unsigned int)addrLow_ScenarioSetup_EndSetupInput, 0x00000001, 0x00000014, (unsigned int)addrLow_ScenarioSetup_RefreshSetupScreen,
    0x00000005, 0x00000014, (unsigned int)addrLow_ScenarioSetup_SelectPreviousCatalogueItem, 0x00000006, 0x00000014, (unsigned int)addrLow_ScenarioSetup_SelectNextSetupItem, 0x00000008, 0x00000014,
    (unsigned int)addrLow_ScenarioSetup_SelectNextCatalogueCategory, 0x00000007, 0x00000014, (unsigned int)addrLow_ScenarioSetup_SelectPreviousCatalogueCategory, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 117
#endif

/* 800E5320.CPP */
#if defined(VERSION_US_REV1)
/* Big-endian u32 words read only as u16 resource ids at +2 (g_scenarioResultRowWidgetIds, ResourceBank):
   halfword pairs keep the id at +2 on either host byte order. */
unsigned short k_Ovldat9EncodedWords[80] = {
    0x0000, 0x023E, 0x0000, 0x0262, 0x0000, 0x0241, 0x0000, 0x0246, 0x0000, 0x024A, 0x0000, 0x024E, 0x0000, 0x0252, 0x0000, 0x0256,
    0x0000, 0x025A, 0x0000, 0x025B, 0x0000, 0x023F, 0x0000, 0x0263, 0x0000, 0x0243, 0x0000, 0x0247, 0x0000, 0x024B, 0x0000, 0x024F,
    0x0000, 0x0253, 0x0000, 0x0257, 0x0000, 0x025C, 0x0000, 0x025D, 0x0000, 0x0240, 0x0000, 0x0264, 0x0000, 0x0244, 0x0000, 0x0248,
    0x0000, 0x024C, 0x0000, 0x0250, 0x0000, 0x0254, 0x0000, 0x0258, 0x0000, 0x025E, 0x0000, 0x025F, 0x0000, 0x0242, 0x0000, 0x0265,
    0x0000, 0x0245, 0x0000, 0x0249, 0x0000, 0x024D, 0x0000, 0x0251, 0x0000, 0x0255, 0x0000, 0x0259, 0x0000, 0x0260, 0x0000, 0x0261,
};
#endif
