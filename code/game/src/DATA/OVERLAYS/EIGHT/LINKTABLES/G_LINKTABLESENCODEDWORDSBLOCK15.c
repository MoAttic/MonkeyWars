
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E44A4_unclaimed_E5104 */
extern char g_frontend_HandlePakProfileInputEntry[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LinktablesEncodedWordsBlock15, 4, 12)
".long g_frontend_HandlePakProfileInputEntry,0x0000000B,0x00000013\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_LinktablesEncodedWordsBlock15[3] = {
    (unsigned int)g_frontend_HandlePakProfileInputEntry, 0x0000000B, 0x00000013,
};
#endif
#line 8
#endif
