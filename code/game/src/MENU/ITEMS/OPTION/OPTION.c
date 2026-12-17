#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/RG.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "OVLGAME/SHAREDRECAT224.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, s32)
#if RAGE_NATIVE_SETTINGS
extern int n64c_enable_all_cheats(void);
#define MENU_OPTION_AVAILABILITY_FLAGS (n64c_enable_all_cheats() ? -1 : g_menuOptionAvailabilityFlags)
#else
#define MENU_OPTION_AVAILABILITY_FLAGS g_menuOptionAvailabilityFlags
#endif

/* Updates the option item's flag bit and selects its associated text pointer. */
s32 Option_UpdateOptionBit0Item(TextBoundsText *optionItem) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 1) {
        optionItem->flags |= 0x01000000;
    } else {
        optionItem->flags &= 0xFEFFFFFF;
    }
    if (g_gameSettings & 1) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(optionItem->text, &g_menuOptionBit0EnabledText);
#else
#line 18
        optionItem->text = &g_menuOptionBit0EnabledText;
#endif
#line 19
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(optionItem->text, &g_menuOptionBit0DisabledText);
#else
#line 20
        optionItem->text = &g_menuOptionBit0DisabledText;
#endif
#line 21
    }
    return 0;
}


/* Toggles bit 1 of the settings flag word g_gameSettings and returns 0. */
s32 Option_ToggleOptionBit1(void) {
    g_gameSettings ^= 2;
    return 0;
}

#if !(defined(VERSION_US_REV1))
s32 Option_UpdateOptionBit1Item(TextBoundsText *item) {
    extern s32 g_gameSettings, g_menuOptionAvailabilityFlags;
    extern s32 g_menuOptionBit1EnabledText, g_menuOptionBit1DisabledText;
    if (MENU_OPTION_AVAILABILITY_FLAGS & 2) item->flags |= 0x01000000; else item->flags &= 0xFEFFFFFF;
    if (g_gameSettings & 2) item->text = &g_menuOptionBit1EnabledText; else item->text = &g_menuOptionBit1DisabledText;
    return 0;
}
#endif

#if defined(VERSION_US_REV1)
extern s32 g_menuOptionBit1EnabledText;
extern s32 g_menuOptionBit1DisabledText;

/* Updates the option item's flag bit and selects its associated text pointer. */
s32 Option_RefreshOptionBit1Item(struct MenuOptionLabel *optionItem) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 2) {
        optionItem->flags |= 0x01000000;
    } else {
        optionItem->flags &= 0xFEFFFFFF;
    }
    if (g_gameSettings & 2) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(optionItem->text, &g_menuOptionBit1EnabledText);
#else
#line 54
        optionItem->text = &g_menuOptionBit1EnabledText;
#endif
#line 55
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(optionItem->text, &g_menuOptionBit1DisabledText);
#else
#line 56
        optionItem->text = &g_menuOptionBit1DisabledText;
#endif
#line 57
    }
    return 0;
}
#endif

/* Toggles bit 4 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit2(void) {
    g_gameSettings ^= 4;
    return 0;
}

/* Refreshes option item item from bit 0x4 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit2EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit2DisabledText otherwise; returns zero. */



s32 Option_UpdateOptionBit2Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x4) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x4) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit2EnabledText);
#else
#line 83
        item->label = g_menuOptionBit2EnabledText;
#endif
#line 84
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit2DisabledText);
#else
#line 85
        item->label = g_menuOptionBit2DisabledText;
#endif
#line 86
    }
    return 0;
}

/* Toggles bit 8 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit3(void) {
    g_gameSettings ^= 8;
    return 0;
}

/* Refreshes option item item from bit 0x8 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit3EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit3DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit3Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x8) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x8) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit3EnabledText);
#else
#line 111
        item->label = g_menuOptionBit3EnabledText;
#endif
#line 112
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit3DisabledText);
#else
#line 113
        item->label = g_menuOptionBit3DisabledText;
#endif
#line 114
    }
    return 0;
}

/* Toggles bit 0x10 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit4(void) {
    g_gameSettings ^= 0x10;
    return 0;
}

/* Refreshes option item item from bit 0x10 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit4EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit4DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit4Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x10) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x10) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit4EnabledText);
#else
#line 139
        item->label = g_menuOptionBit4EnabledText;
#endif
#line 140
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit4DisabledText);
#else
#line 141
        item->label = g_menuOptionBit4DisabledText;
#endif
#line 142
    }
    return 0;
}

/* Toggles bit 0x20 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit5(void) {
    g_gameSettings ^= 0x20;
    return 0;
}

/* Refreshes option item item from bit 0x20 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit5EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit5DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit5Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x20) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x20) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit5EnabledText);
#else
#line 167
        item->label = g_menuOptionBit5EnabledText;
#endif
#line 168
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit5DisabledText);
#else
#line 169
        item->label = g_menuOptionBit5DisabledText;
#endif
#line 170
    }
    return 0;
}

/* Toggles bit 0x40 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit6(void) {
    g_gameSettings ^= 0x40;
    return 0;
}

/* Refreshes option item item from bit 0x40 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit6EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit6DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit6Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x40) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x40) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit6EnabledText);
#else
#line 195
        item->label = g_menuOptionBit6EnabledText;
#endif
#line 196
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit6DisabledText);
#else
#line 197
        item->label = g_menuOptionBit6DisabledText;
#endif
#line 198
    }
    return 0;
}

/* Toggles bit 0x80 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit7(void) {
    g_gameSettings ^= 0x80;
    return 0;
}

/* Refreshes option item item from bit 0x80 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit7EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit7DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit7Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x80) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x80) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit7EnabledText);
#else
#line 223
        item->label = g_menuOptionBit7EnabledText;
#endif
#line 224
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit7DisabledText);
#else
#line 225
        item->label = g_menuOptionBit7DisabledText;
#endif
#line 226
    }
    return 0;
}

/* Toggles bit 0x100 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit8(void) {
    g_gameSettings ^= 0x100;
    return 0;
}

/* Refreshes option item item from bit 0x100 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit8EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit8DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit8Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x100) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x100) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit8EnabledText);
#else
#line 251
        item->label = g_menuOptionBit8EnabledText;
#endif
#line 252
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit8DisabledText);
#else
#line 253
        item->label = g_menuOptionBit8DisabledText;
#endif
#line 254
    }
    return 0;
}

/* Toggles bit 0x200 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit9(void) {
    g_gameSettings ^= 0x200;
    return 0;
}

/* Refreshes option item item from bit 0x200 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit9EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit9DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit9Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x200) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x200) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit9EnabledText);
#else
#line 279
        item->label = g_menuOptionBit9EnabledText;
#endif
#line 280
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit9DisabledText);
#else
#line 281
        item->label = g_menuOptionBit9DisabledText;
#endif
#line 282
    }
    return 0;
}

/* Toggles bit 0x400 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit10(void) {
    g_gameSettings ^= 0x400;
    return 0;
}

/* Refreshes option item item from bit 0x400 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit10EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit10DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit10Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x400) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x400) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit10EnabledText);
#else
#line 307
        item->label = g_menuOptionBit10EnabledText;
#endif
#line 308
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit10DisabledText);
#else
#line 309
        item->label = g_menuOptionBit10DisabledText;
#endif
#line 310
    }
    return 0;
}

/* Toggles bit 0x800 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit11(void) {
    g_gameSettings ^= 0x800;
    return 0;
}

/* Refreshes option item item from bit 0x800 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit11EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit11DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit11Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x800) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x800) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit11EnabledText);
#else
#line 335
        item->label = g_menuOptionBit11EnabledText;
#endif
#line 336
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit11DisabledText);
#else
#line 337
        item->label = g_menuOptionBit11DisabledText;
#endif
#line 338
    }
    return 0;
}

/* Toggles bit 0x1000 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit12(void) {
    g_gameSettings ^= 0x1000;
    return 0;
}

/* Refreshes option item item from bit 0x1000 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit12EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit12DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit12Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x1000) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x1000) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit12EnabledText);
#else
#line 363
        item->label = g_menuOptionBit12EnabledText;
#endif
#line 364
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit12DisabledText);
#else
#line 365
        item->label = g_menuOptionBit12DisabledText;
#endif
#line 366
    }
    return 0;
}

/* Toggles bit 0x2000 of the option word g_gameSettings and returns zero; the functions after it in this
   run each toggle the next bit. */

s32 Option_ToggleOptionBit13(void) {
    g_gameSettings ^= 0x2000;
    return 0;
}

/* Refreshes option item item from bit 0x2000 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit13EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit13DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit13Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x2000) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x2000) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit13EnabledText);
#else
#line 391
        item->label = g_menuOptionBit13EnabledText;
#endif
#line 392
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit13DisabledText);
#else
#line 393
        item->label = g_menuOptionBit13DisabledText;
#endif
#line 394
    }
    return 0;
}

/* Toggles bit 0x4000 of the option word g_gameSettings and returns zero; it is one of a run of
   functions that each toggle one bit of that word. */

s32 Option_ToggleOptionBit14(void) {
    g_gameSettings ^= 0x4000;
    return 0;
}

/* Refreshes option item item from bit 0x4000 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit14EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit14DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit14Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x4000) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x4000) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit14EnabledText);
#else
#line 419
        item->label = g_menuOptionBit14EnabledText;
#endif
#line 420
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit14DisabledText);
#else
#line 421
        item->label = g_menuOptionBit14DisabledText;
#endif
#line 422
    }
    return 0;
}

/* Toggles bit 0x8000 of the option word g_gameSettings and returns zero; it is one of a run of
   functions that each toggle one bit of that word. */

s32 Option_ToggleOptionBit15(void) {
    g_gameSettings ^= 0x8000;
    return 0;
}

/* Refreshes option item item from bit 0x8000 of the option words: the item's flag 0x1000000 at 0x8
   follows the bit in g_menuOptionAvailabilityFlags, and its text pointer at 0x14 becomes g_menuOptionBit15EnabledText when the bit is
   set in g_gameSettings and g_menuOptionBit15DisabledText otherwise; returns zero. Adapted from Option_UpdateOptionBit2Item with the bit changed. */



s32 Option_UpdateOptionBit15Item(struct MenuOptionLabelView *item) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 0x8000) {
        item->flags |= 0x1000000;
    } else {
        item->flags &= ~0x1000000;
    }
    if (g_gameSettings & 0x8000) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit15EnabledText);
#else
#line 447
        item->label = g_menuOptionBit15EnabledText;
#endif
#line 448
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->label, g_menuOptionBit15DisabledText);
#else
#line 449
        item->label = g_menuOptionBit15DisabledText;
#endif
#line 450
    }
    return 0;
}

#if defined(VERSION_DE)
unsigned int func_8043DADC_de_padding_1A3ADC[1] = {
    0x3C048012,
};
#endif

#if defined(VERSION_US_REV1)
unsigned int func_8043DADC_de_padding_1ABCBC[1] = {
    0x8FBF0024,
};
#endif

#if defined(VERSION_US)
unsigned int func_8043DADC_de_padding_1A1CBC[1] = {
    0x6153697A,
};
#endif

#if defined(VERSION_EU_X)
unsigned int func_8043DADC_de_padding_12EAFC[1] = {
    0x2A020004,
};
#endif

#if defined(VERSION_EU)
unsigned int func_8043E9CC_eu_padding_1B49CC[1] = {
    0x1622005B,
};
#endif
