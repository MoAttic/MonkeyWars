
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800C70E8 */
extern char addrLow_Weaponai_UpdateHeldFire[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_NavEncodedWords[2] = {
    { 0x002327BCu }, { 0x002327BCu },
};
#else
#line 5
void *g_NavEncodedWords[2] = {
    (void *)(addrLow_Weaponai_UpdateHeldFire + 1064), (void *)(addrLow_Weaponai_UpdateHeldFire + 1064),
};
#endif
#endif
