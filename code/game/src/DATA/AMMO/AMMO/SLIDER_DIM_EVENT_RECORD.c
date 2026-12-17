
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E2394 */
extern char g_SmpSlider_DimSliderItemsAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_sliderDimEventRecordUsRev1, 4, 12)
".long 0x00007530,g_SmpSlider_DimSliderItemsAddress,0x0000000F\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_sliderDimEventRecordUsRev1[3] = {
    0x00007530, (unsigned int)g_SmpSlider_DimSliderItemsAddress, 0x0000000F,
};
#endif
#line 8
#endif
