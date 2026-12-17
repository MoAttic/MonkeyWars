

/* 802ABDBC_14.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
unsigned char g_MaincodeTrailingBytesBlock8[4] = { 0x00, 0xA0, 0x88, 0x21 };
#endif

/* 802ABDBC_15.CPP */

/* 802ABDBC_7.CPP */
#if defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
extern char g_PAKInterface_ActivatePlayerPanelActionPackedAddress242[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr func_802AC3EC_us_rev1[1] = {
    { 0x00431021u },
};
#else
#line 14
void *func_802AC3EC_us_rev1[1] = {
    (void *)(g_PAKInterface_ActivatePlayerPanelActionPackedAddress242 + 1897),
};
#endif
#endif
