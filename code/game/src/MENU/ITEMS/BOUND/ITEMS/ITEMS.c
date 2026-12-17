
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E272C */
extern char g_Frontend_AnimateSlotSelectionMenuAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_itemsLinkWords, 4, 4)
".long g_Frontend_AnimateSlotSelectionMenuAddress\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_itemsLinkWords[1] = {
    (unsigned int)g_Frontend_AnimateSlotSelectionMenuAddress,
};
#endif
#line 8
#endif
