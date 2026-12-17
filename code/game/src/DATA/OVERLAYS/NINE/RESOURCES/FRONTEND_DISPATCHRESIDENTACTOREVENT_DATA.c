#include "DATA/SCENARIO_SETUP/FRONTEND_DISPATCHRESIDENTACTOREVENT_DATA.H"

/* 800E55C8.CPP */
#if defined(VERSION_US_REV1)
extern char g_Frontend_CreatePauseConfirmationPackedAddress242[];
extern char g_Timed_DestroyPauseConfirmationPackedAddress242[];
extern char g_Timed_SetConfirmationInputModePackedAddress242[];
extern char g_Timed_FinishPauseConfirmationTransitionPackedAddress242[];
extern char g_Frontend_ReturnConfirmationEventZeroPackedAddress242[];
extern char g_Frontend_ConsumeConfirmationEventPackedAddress242[];
extern char g_Timed_UpdateTimedScreenPackedAddress242[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_MenuEventHandlersPointerWords2, 4, 96)
".long 0x00000E07,0x0000001F,g_Timed_SetConfirmationInputModePackedAddress242,0x00000E08,0x0000001F,g_Frontend_ReturnConfirmationEventZeroPackedAddress242,0x00000E0A,0x0000001F\n"
".long g_Timed_FinishPauseConfirmationTransitionPackedAddress242,0x00000E06,0x0000001F,g_Frontend_CreatePauseConfirmationPackedAddress242,0x00000E03,0x0000001F,g_Timed_DestroyPauseConfirmationPackedAddress242,0x00000001\n"
".long 0x0000001F,g_Timed_UpdateTimedScreenPackedAddress242,0x00000002,0x0000001F,g_Frontend_ConsumeConfirmationEventPackedAddress242,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 12
unsigned int g_MenuEventHandlersPointerWords2[24] = {
    0x00000E07, 0x0000001F, (unsigned int)g_Timed_SetConfirmationInputModePackedAddress242, 0x00000E08, 0x0000001F, (unsigned int)g_Frontend_ReturnConfirmationEventZeroPackedAddress242, 0x00000E0A, 0x0000001F,
    (unsigned int)g_Timed_FinishPauseConfirmationTransitionPackedAddress242, 0x00000E06, 0x0000001F, (unsigned int)g_Frontend_CreatePauseConfirmationPackedAddress242, 0x00000E03, 0x0000001F, (unsigned int)g_Timed_DestroyPauseConfirmationPackedAddress242, 0x00000001,
    0x0000001F, (unsigned int)g_Timed_UpdateTimedScreenPackedAddress242, 0x00000002, 0x0000001F, (unsigned int)g_Frontend_ConsumeConfirmationEventPackedAddress242, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 17
#endif

/* 800E5628.CPP */
#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_MenuEventHandlersPointerWords3, 4, 96)
".long 0x00000E07,0x00000020,g_Timed_SetConfirmationInputModePackedAddress243,0x00000E08,0x00000020,g_Frontend_ReturnConfirmationEventZeroPackedAddress243,0x00000E0A,0x00000020\n"
".long g_Timed_FinishPauseConfirmationTransitionPackedAddress243,0x00000E06,0x00000020,g_Frontend_CreatePauseConfirmationPackedAddress243,0x00000E03,0x00000020,g_Timed_DestroyPauseConfirmationPackedAddress243,0x00000001\n"
".long 0x00000020,g_Timed_UpdateTimedScreenPackedAddress243,0x00000002,0x00000020,g_Frontend_ConsumeConfirmationEventPackedAddress243,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 21
unsigned int g_MenuEventHandlersPointerWords3[24] = {
    0x00000E07, 0x00000020, (unsigned int)g_Timed_SetConfirmationInputModePackedAddress243, 0x00000E08, 0x00000020, (unsigned int)g_Frontend_ReturnConfirmationEventZeroPackedAddress243, 0x00000E0A, 0x00000020,
    (unsigned int)g_Timed_FinishPauseConfirmationTransitionPackedAddress243, 0x00000E06, 0x00000020, (unsigned int)g_Frontend_CreatePauseConfirmationPackedAddress243, 0x00000E03, 0x00000020, (unsigned int)g_Timed_DestroyPauseConfirmationPackedAddress243, 0x00000001,
    0x00000020, (unsigned int)g_Timed_UpdateTimedScreenPackedAddress243, 0x00000002, 0x00000020, (unsigned int)g_Frontend_ConsumeConfirmationEventPackedAddress243, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 26
#endif

/* 800E5688.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E555C_unclaimed_E61C8_unclaimed_E6228_unclaimed_E6288 */
unsigned int g_FrontendDispatchresidentactoreventWords1[2] = {
    0x7175042E, 0x656F7300,
};
#endif
