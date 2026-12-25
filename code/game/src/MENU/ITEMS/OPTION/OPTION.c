#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/RG.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "PORT/GAME_OPTIONS.H"

/* Each option row toggles one bit of the settings word. Its item lights (flag 0x1000000) when the same bit of the
   unlocked word is set, and names the state of the setting. */

/** Item flag of a row the player may pick. */
static const u32 ITEM_AVAILABLE = 0x01000000u;

extern s32 g_menuOptionBit1EnabledText;
extern s32 g_menuOptionBit1DisabledText;

/* The item flags of a row: available when its bit is unlocked. */
static s32 row_flags(s32 flags, u32 bit) {
    const s32 unlocked = G_OptionToggle("g_enableAllCheats") ? -1 : (s32)g_gameSettings.unlockedLevels;

    if (((u32)unlocked & bit) != 0) {
        return (s32)((u32)flags | ITEM_AVAILABLE);
    }
    return (s32)((u32)flags & ~ITEM_AVAILABLE);
}

/* Tells whether the setting of a row is on. */
static int row_is_on(u32 bit) {
    return (g_gameSettings.flags & bit) != 0;
}

/* Flips the setting of a row and returns zero. */
static s32 row_toggle(u32 bit) {
    g_gameSettings.flags ^= bit;
    return 0;
}

/* Refreshes a label row with the text of its state and returns zero. */
static s32 row_refresh(struct MenuOptionLabelView *item, u32 bit, void *enabled, void *disabled) {
    item->flags = row_flags(item->flags, bit);
    item->label = row_is_on(bit) ? enabled : disabled;
    return 0;
}

s32 Option_UpdateOptionBit0Item(TextBoundsText *optionItem) {
    optionItem->flags = row_flags(optionItem->flags, 0x1u);
    optionItem->text = row_is_on(0x1u) ? (void *)&g_menuOptionBit0EnabledText : (void *)&g_menuOptionBit0DisabledText;
    return 0;
}

s32 Option_ToggleOptionBit1(void) {
    return row_toggle(0x2u);
}

s32 Option_RefreshOptionBit1Item(struct MenuOptionLabelView *optionItem) {
    return row_refresh(optionItem, 0x2u, &g_menuOptionBit1EnabledText, &g_menuOptionBit1DisabledText);
}

s32 Option_ToggleOptionBit2(void) {
    return row_toggle(0x4u);
}

s32 Option_UpdateOptionBit2Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x4u, g_menuOptionBit2EnabledText, g_menuOptionBit2DisabledText);
}

s32 Option_ToggleOptionBit3(void) {
    return row_toggle(0x8u);
}

s32 Option_UpdateOptionBit3Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x8u, g_menuOptionBit3EnabledText, g_menuOptionBit3DisabledText);
}

s32 Option_ToggleOptionBit4(void) {
    return row_toggle(0x10u);
}

s32 Option_UpdateOptionBit4Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x10u, g_menuOptionBit4EnabledText, g_menuOptionBit4DisabledText);
}

s32 Option_ToggleOptionBit5(void) {
    return row_toggle(0x20u);
}

s32 Option_UpdateOptionBit5Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x20u, g_menuOptionBit5EnabledText, g_menuOptionBit5DisabledText);
}

s32 Option_ToggleOptionBit6(void) {
    return row_toggle(0x40u);
}

s32 Option_UpdateOptionBit6Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x40u, g_menuOptionBit6EnabledText, g_menuOptionBit6DisabledText);
}

s32 Option_ToggleOptionBit7(void) {
    return row_toggle(0x80u);
}

s32 Option_UpdateOptionBit7Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x80u, g_menuOptionBit7EnabledText, g_menuOptionBit7DisabledText);
}

s32 Option_ToggleOptionBit8(void) {
    return row_toggle(0x100u);
}

s32 Option_UpdateOptionBit8Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x100u, g_menuOptionBit8EnabledText, g_menuOptionBit8DisabledText);
}

s32 Option_ToggleOptionBit9(void) {
    return row_toggle(0x200u);
}

s32 Option_UpdateOptionBit9Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x200u, g_menuOptionBit9EnabledText, g_menuOptionBit9DisabledText);
}

s32 Option_ToggleOptionBit10(void) {
    return row_toggle(0x400u);
}

s32 Option_UpdateOptionBit10Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x400u, g_menuOptionBit10EnabledText, g_menuOptionBit10DisabledText);
}

s32 Option_ToggleOptionBit11(void) {
    return row_toggle(0x800u);
}

s32 Option_UpdateOptionBit11Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x800u, g_menuOptionBit11EnabledText, g_menuOptionBit11DisabledText);
}

s32 Option_ToggleOptionBit12(void) {
    return row_toggle(0x1000u);
}

s32 Option_UpdateOptionBit12Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x1000u, g_menuOptionBit12EnabledText, g_menuOptionBit12DisabledText);
}

s32 Option_ToggleOptionBit13(void) {
    return row_toggle(0x2000u);
}

s32 Option_UpdateOptionBit13Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x2000u, g_menuOptionBit13EnabledText, g_menuOptionBit13DisabledText);
}

s32 Option_ToggleOptionBit14(void) {
    return row_toggle(0x4000u);
}

s32 Option_UpdateOptionBit14Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x4000u, g_menuOptionBit14EnabledText, g_menuOptionBit14DisabledText);
}

s32 Option_ToggleOptionBit15(void) {
    return row_toggle(0x8000u);
}

s32 Option_UpdateOptionBit15Item(struct MenuOptionLabelView *item) {
    return row_refresh(item, 0x8000u, g_menuOptionBit15EnabledText, g_menuOptionBit15DisabledText);
}
