#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/RG.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "PORT/GAME_OPTIONS.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, s32)
#define MENU_OPTION_AVAILABILITY_FLAGS (G_OptionToggle("g_enableAllCheats") ? -1 : g_menuOptionAvailabilityFlags)

/* Updates the option item's flag bit and selects its associated text pointer. */
s32 Option_UpdateOptionBit0Item(TextBoundsText *optionItem) {
    if (MENU_OPTION_AVAILABILITY_FLAGS & 1) {
        optionItem->flags |= 0x01000000;
    } else {
        optionItem->flags &= 0xFEFFFFFF;
    }
    if (g_gameSettings & 1) {
        ((optionItem->text) = (&g_menuOptionBit0EnabledText));
#line 19
    } else {
        ((optionItem->text) = (&g_menuOptionBit0DisabledText));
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
        ((optionItem->text) = (&g_menuOptionBit1EnabledText));
#line 55
    } else {
        ((optionItem->text) = (&g_menuOptionBit1DisabledText));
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
        ((item->label) = (g_menuOptionBit2EnabledText));
#line 84
    } else {
        ((item->label) = (g_menuOptionBit2DisabledText));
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
        ((item->label) = (g_menuOptionBit3EnabledText));
#line 112
    } else {
        ((item->label) = (g_menuOptionBit3DisabledText));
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
        ((item->label) = (g_menuOptionBit4EnabledText));
#line 140
    } else {
        ((item->label) = (g_menuOptionBit4DisabledText));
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
        ((item->label) = (g_menuOptionBit5EnabledText));
#line 168
    } else {
        ((item->label) = (g_menuOptionBit5DisabledText));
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
        ((item->label) = (g_menuOptionBit6EnabledText));
#line 196
    } else {
        ((item->label) = (g_menuOptionBit6DisabledText));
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
        ((item->label) = (g_menuOptionBit7EnabledText));
#line 224
    } else {
        ((item->label) = (g_menuOptionBit7DisabledText));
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
        ((item->label) = (g_menuOptionBit8EnabledText));
#line 252
    } else {
        ((item->label) = (g_menuOptionBit8DisabledText));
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
        ((item->label) = (g_menuOptionBit9EnabledText));
#line 280
    } else {
        ((item->label) = (g_menuOptionBit9DisabledText));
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
        ((item->label) = (g_menuOptionBit10EnabledText));
#line 308
    } else {
        ((item->label) = (g_menuOptionBit10DisabledText));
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
        ((item->label) = (g_menuOptionBit11EnabledText));
#line 336
    } else {
        ((item->label) = (g_menuOptionBit11DisabledText));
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
        ((item->label) = (g_menuOptionBit12EnabledText));
#line 364
    } else {
        ((item->label) = (g_menuOptionBit12DisabledText));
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
        ((item->label) = (g_menuOptionBit13EnabledText));
#line 392
    } else {
        ((item->label) = (g_menuOptionBit13DisabledText));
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
        ((item->label) = (g_menuOptionBit14EnabledText));
#line 420
    } else {
        ((item->label) = (g_menuOptionBit14DisabledText));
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
        ((item->label) = (g_menuOptionBit15EnabledText));
#line 448
    } else {
        ((item->label) = (g_menuOptionBit15DisabledText));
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
