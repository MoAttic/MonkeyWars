
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E2314 */
extern char addrLow_SmpFrameAnim_UpdateFrameSequence[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LevelGetselectedresourceidPointerWords1, 4, 12)
".long addrLow_SmpFrameAnim_UpdateFrameSequence,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_LevelGetselectedresourceidPointerWords1[3] = {
    (unsigned int)addrLow_SmpFrameAnim_UpdateFrameSequence, 0x00000000, 0x00000000,
};
#endif
#line 8
#endif
