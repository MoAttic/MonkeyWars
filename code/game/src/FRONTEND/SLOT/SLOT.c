#include "include_asm.h"
#include "COMMON/SCREEN.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/LABEL.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "TYPES.H"

struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);

/* 8041BEA8_7.CPP */
#if defined(VERSION_US_REV1) || defined(VERSION_US) || defined(VERSION_EU) || defined(VERSION_DE) || defined(VERSION_EU_X)
/* Builds the player-selection menu block at 0x800E3590 for one menu tree: it allocates the block
 * with a 528-byte window request, remembers the tree and the pool SmpOverlay_CreateOverlayNode_Slot returns for it,
 * arms the tree's four option groups with id 513, hands the pool back to SmpOverlay_SetObjectValue, and
 * keeps the windows 492, 491, 486, 563, 510, 512, 511 and their lookup results in the block. The
 * window geometry is nudged by whole groups of four pixels so each window snaps to a 4-pixel grid;
 * the menu item window 488 and the two label windows 496/497 get fixed alpha bytes 110/120, window
 * 493 gets 110, and window 511 is cleared before the block is handed to Focus_AdvanceActiveSlot_Menu. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/LABEL.H"
#include "COMMON/ANIMATION.H"
#include "TYPES.H"

/* g_profileStatisticsScreen and its 528-byte block layout are spelled once in the closed hub as
 * SlotSelectionMenuBlock, shared with the neighbouring menu units that keep their own views over
 * the same block. */

/* The hub spells Focus_AdvanceActiveSlot_Menu; these two stay here, matching how the landed units that own
 * them define them: SmpOverlay_SetObjectValue writes the word at +0x6C of the object it is handed, and
 * Focus_ShowUnlockedEntries takes the style word this block keeps at +0x0FC. */

/* The pool and style helpers take a word, while this unit and the window lookups carry the menu
 * tree as a pointer; the cast carries that pointer through unchanged. */
/* Resource ids of this screen are numbered per version: de -4, eu-x 4 relative to us. */
static inline s32 slotRes(s32 id) {
#if defined(VERSION_DE)
    return id - 4;
#elif defined(VERSION_EU_X)
    return id + 4;
#else
    return id;
#endif
}

s32 Frontend_CreateSlotSelectionMenu(void *menuTree) {
    SlotSelectionWidget *item;
    s32 shift;
    s32 adjust;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_profileStatisticsScreen, (SlotSelectionMenuBlock *) Cache_AllocateMemory(528));
#else
#line 49
    g_profileStatisticsScreen = (SlotSelectionMenuBlock *) Cache_AllocateMemory(528);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->root, menuTree);
#else
#line 50
    g_profileStatisticsScreen->root = menuTree;
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->list = GUEST_WORD(s32, SmpOverlay_CreateOverlayNode(GUEST_PTR(GUEST_WORD(s32, menuTree), MenuOverlayOwnerView *), 4));
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, menuTree), MenuMultiUserOwnerView *), 0, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, menuTree), MenuMultiUserOwnerView *), 1, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, menuTree), MenuMultiUserOwnerView *), 2, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(GUEST_WORD(s32, menuTree), MenuMultiUserOwnerView *), 3, slotRes(513));
#else
#line 51
    g_profileStatisticsScreen->list = GUEST_WORD(int, SmpOverlay_CreateOverlayNode(GUEST_PTR(menuTree, void *), 4));
    SmpOverlay_ShowSlotById(GUEST_PTR(menuTree, void *), 0, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(menuTree, void *), 1, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(menuTree, void *), 2, slotRes(513));
    SmpOverlay_ShowSlotById(GUEST_PTR(menuTree, void *), 3, slotRes(513));
#endif
#line 56
    /* SmpOverlay_CreateOverlayNode_Slot is published to this unit as handing back a word while SmpOverlay_SetObjectValue is
     * published as taking the pool object that word names; the cast puts that object view back on
     * the pool stored at +0x004 and carries it through unchanged. */
#if __SIZEOF_POINTER__ > 4
    SmpOverlay_SetObjectValue(GUEST_PTR(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->list, struct Object6C *), 1);
#else
#line 59
    SmpOverlay_SetObjectValue((struct Object6C *) g_profileStatisticsScreen->list, 1);
#endif
#line 60

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->menuPhase = 1;
#else
#line 61
    g_profileStatisticsScreen->menuPhase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->reservedWord = 4;
#else
#line 62
    g_profileStatisticsScreen->reservedWord = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, Node_FindWidgetByResourceId(menuTree, slotRes(492)));
#else
#line 63
    g_profileStatisticsScreen->item492 = Node_FindWidgetByResourceId(menuTree, slotRes(492));
#endif
#line 64
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->x = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->x - GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->w;
#else
#line 64
    g_profileStatisticsScreen->item492->x = g_profileStatisticsScreen->item492->x - g_profileStatisticsScreen->item492->w;
#endif
#line 65
#if __SIZEOF_POINTER__ > 4
    shift = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->w;
#else
#line 65
    shift = g_profileStatisticsScreen->item492->w;
#endif
#line 66
    if (shift < 0) {
        shift += 3;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->round492 = shift >> 2;
#else
#line 69
    g_profileStatisticsScreen->round492 = shift >> 2;
#endif
#if __SIZEOF_POINTER__ > 4
    adjust = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->w - ((shift >> 2) << 2);
#else
#line 70
    adjust = g_profileStatisticsScreen->item492->w - ((shift >> 2) << 2);
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->x = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item492, SlotSelectionWidget *)->x + adjust;
#else
#line 71
    g_profileStatisticsScreen->item492->x = g_profileStatisticsScreen->item492->x + adjust;
#endif
#line 72

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, Node_FindWidgetByResourceId(menuTree, slotRes(491)));
#else
#line 73
    g_profileStatisticsScreen->item491 = Node_FindWidgetByResourceId(menuTree, slotRes(491));
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->x = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->x + GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->w;
#else
#line 74
    g_profileStatisticsScreen->item491->x = g_profileStatisticsScreen->item491->x + g_profileStatisticsScreen->item491->w;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    shift = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->w;
#else
#line 75
    shift = g_profileStatisticsScreen->item491->w;
#endif
#line 76
    if (shift < 0) {
        shift += 3;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->round491 = shift >> 2;
#else
#line 79
    g_profileStatisticsScreen->round491 = shift >> 2;
#endif
#if __SIZEOF_POINTER__ > 4
    adjust = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->w - ((shift >> 2) << 2);
#else
#line 80
    adjust = g_profileStatisticsScreen->item491->w - ((shift >> 2) << 2);
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->x = GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item491, SlotSelectionWidget *)->x - adjust;
#else
#line 81
    g_profileStatisticsScreen->item491->x = g_profileStatisticsScreen->item491->x - adjust;
#endif
#line 82

    Node_FindWidgetByResourceId(menuTree, slotRes(488))->alpha = 110;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->lookup486 = GUEST_WORD(s32, SmpFlicker_CreateFlickerWidget((s32)slotRes(486), 255));
#else
#line 84
    g_profileStatisticsScreen->lookup486 = (s32)SmpFlicker_CreateFlickerWidget((s32)slotRes(486), 255);
#endif
#line 85

    item = Node_FindWidgetByResourceId(menuTree, slotRes(486));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item486, item);
#else
#line 87
    g_profileStatisticsScreen->item486 = item;
#endif
#line 88
    Widget_SetWidgetFlag08(item, 0);

    item = Node_FindWidgetByResourceId(menuTree, slotRes(563));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item563, item);
#else
#line 91
    g_profileStatisticsScreen->item563 = item;
#endif
#line 92
    Widget_SetWidgetFlag08(item, 0);

    Node_FindWidgetByResourceId(menuTree, slotRes(496))->alpha = 110;
    Node_FindWidgetByResourceId(menuTree, slotRes(497))->alpha = 120;

    item = Node_FindWidgetByResourceId(menuTree, slotRes(512));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item512, item);
#else
#line 98
    g_profileStatisticsScreen->item512 = item;
#endif
#line 99
    Widget_SetWidgetFlag08(item, 0);

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->style = 0;
#else
#line 101
    g_profileStatisticsScreen->style = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->reservedWord1 = 27;
#else
#line 102
    g_profileStatisticsScreen->reservedWord1 = 27;
#endif
    item = Node_FindWidgetByResourceId(menuTree, slotRes(511));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item511, item);
#else
#line 104
    g_profileStatisticsScreen->item511 = item;
#endif
#line 105
    Widget_SetWidgetFlag08(item, 0);

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item511, SlotSelectionWidget *)->alpha = 0;
#else
#line 107
    g_profileStatisticsScreen->item511->alpha = 0;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->reservedWord2 = 25;
#else
#line 108
    g_profileStatisticsScreen->reservedWord2 = 25;
#endif
    item = Node_FindWidgetByResourceId(menuTree, slotRes(510));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->item510, item);
#else
#line 110
    g_profileStatisticsScreen->item510 = item;
#endif
#line 111

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->player = 0;
#else
#line 112
    g_profileStatisticsScreen->player = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->activeSlot = -1;
#else
#line 113
    g_profileStatisticsScreen->activeSlot = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    Focus_AdvanceActiveSlot(&GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->activeSlot);
#else
#line 114
    Focus_AdvanceActiveSlot(&g_profileStatisticsScreen->activeSlot);
#endif
    Focus_RefreshProfileStatistics();
#if __SIZEOF_POINTER__ > 4
    Focus_ShowUnlockedEntries(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->style);
#else
#line 116
    Focus_ShowUnlockedEntries(g_profileStatisticsScreen->style);
#endif
    Node_FindWidgetByResourceId(menuTree, slotRes(493))->alpha = 110;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *)->focus = 0;
#else
#line 118
    g_profileStatisticsScreen->focus = 0;
#endif
    return 0;
}
#endif

/* 8041BEA8.CPP */
/* Steps the record screen's transition state machine: slides the two panels in or out, swaps the
   visible item groups as each phase's timer runs out, and while idle (state 3) pulses the cursor's
   style from the elapsed time and moves the cursor to the node now under focus. */

/* The hub spells g_profileStatisticsScreen as the padded menu block; this unit's view of it is the published
   FrontendPanelTransitionView struct, so each member use casts g_profileStatisticsScreen to that view. */

extern void Menu_ReturnToPreviousScreen(void);

extern void SmpFlicker_StartFlicker(struct FlickerStartView *object, s32 count);
extern NodeFrontendAnimateSlotSelectionMenu *SmpOverlay_GetSlotValue(void *handle, s32 index);

/* Focus_ShowUnlockedEntries is declared by span LABEL_Slot.h; no local extern needed. */

s32 Frontend_AnimateSlotSelectionMenu(s32 unused0, s32 unused1, s32 animationStep) {
    NodeFrontendAnimateSlotSelectionMenu *node;

#if __SIZEOF_POINTER__ > 4
    switch (((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state) {
#else
#line 141
    switch (((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state) {
#endif
    case 1:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->left, struct NodeFrontendAnimateSlotSelectionMenu *)->x += FRONTEND_PANEL_LEFT_STEP(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *));
#else
#line 143
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->left->x += FRONTEND_PANEL_LEFT_STEP(g_profileStatisticsScreen);
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->right, struct NodeFrontendAnimateSlotSelectionMenu *)->x -= FRONTEND_PANEL_RIGHT_STEP(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *));
#else
#line 144
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->right->x -= FRONTEND_PANEL_RIGHT_STEP(g_profileStatisticsScreen);
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
        if (--((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer <= 0) {
#else
#line 145
        if (--((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer <= 0) {
#endif
            SoundElement_PlayFlatSound(3705);
            /* NodeFrontendAnimateSlotSelectionMenu is the hub Item view's twin (style at 0x10, x/y at 0x14/0x16);
               E8D8 speaks Item, so the node slots cast to it here. */
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupA, SlotSelectionWidget *), 1);
#else
#line 149
            Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupA, 1);
#endif
#line 150
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_StartFlicker(GUEST_PTR(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->fade, struct FlickerStartView *), 4);
#else
#line 150
            SmpFlicker_StartFlicker(GUEST_PTR(((FrontendPanelTransitionView *) g_profileStatisticsScreen)->fade, void *), 4);
#endif
#line 151
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state = 4;
#else
#line 151
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer = 4;
#else
#line 152
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer = 4;
#endif
        }
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->left, struct NodeFrontendAnimateSlotSelectionMenu *)->x -= FRONTEND_PANEL_LEFT_STEP(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *));
#else
#line 156
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->left->x -= FRONTEND_PANEL_LEFT_STEP(g_profileStatisticsScreen);
#endif
#line 157
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->right, struct NodeFrontendAnimateSlotSelectionMenu *)->x += FRONTEND_PANEL_RIGHT_STEP(GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *));
#else
#line 157
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->right->x += FRONTEND_PANEL_RIGHT_STEP(g_profileStatisticsScreen);
#endif
#line 158
#if __SIZEOF_POINTER__ > 4
        if (--((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer <= 0) {
#else
#line 158
        if (--((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state = 3;
#else
#line 159
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state = 3;
#endif
            MarkMenuEventHandled();
            Menu_ReturnToPreviousScreen();
            return 0;
        }
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        if (SmpFlicker_IsFlickerIdle(GUEST_PTR(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->fade, struct FlickerActivityView *)) != 0) {
            SmpFlicker_RestoreFlickerValue(GUEST_PTR(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->fade, struct FlickerRestoreView *));
#else
#line 166
        if (SmpFlicker_IsFlickerIdle(GUEST_PTR(((FrontendPanelTransitionView *) g_profileStatisticsScreen)->fade, void *)) != 0) {
            SmpFlicker_RestoreFlickerValue(GUEST_PTR(((FrontendPanelTransitionView *) g_profileStatisticsScreen)->fade, void *));
#endif
#line 168
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state = 6;
#else
#line 168
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state = 6;
#endif
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer = 4;
#else
#line 169
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupB, SlotSelectionWidget *), 1);
#else
#line 170
            Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupB, 1);
#endif
#line 171
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupC, SlotSelectionWidget *), 1);
#else
#line 171
            Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupC, 1);
#endif
#line 172
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
        ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state = 2;
#else
#line 176
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer = 4;
#else
#line 177
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupB, SlotSelectionWidget *), 0);
#else
#line 178
        Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupB, 0);
#endif
#line 179
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupC, SlotSelectionWidget *), 0);
#else
#line 179
        Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupC, 0);
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupA, SlotSelectionWidget *), 0);
#else
#line 180
        Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupA, 0);
#endif
#line 181
        break;
    case 6:
#if __SIZEOF_POINTER__ > 4
        ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->styleValue += ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->styleStep;
#else
#line 183
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->styleValue += ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->styleStep;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupC, struct NodeFrontendAnimateSlotSelectionMenu *)->style += ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->alphaStep;
#else
#line 184
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupC->style += ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->alphaStep;
#endif
#line 185
#if __SIZEOF_POINTER__ > 4
        Focus_ShowUnlockedEntries(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->styleValue);
#else
#line 185
        Focus_ShowUnlockedEntries(((FrontendPanelTransitionView *) g_profileStatisticsScreen)->styleValue);
#endif
#if __SIZEOF_POINTER__ > 4
        if (--((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->timer <= 0) {
#else
#line 186
        if (--((FrontendPanelTransitionView *) g_profileStatisticsScreen)->timer <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->groupC, struct NodeFrontendAnimateSlotSelectionMenu *)->style = 100;
#else
#line 187
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->groupC->style = 100;
#endif
#line 188
            Focus_ShowUnlockedEntries(110);
#if __SIZEOF_POINTER__ > 4
            ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state = 3;
#else
#line 189
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state = 3;
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->cursor, SlotSelectionWidget *), 1);
#else
#line 190
            Widget_SetWidgetFlag08((SlotSelectionWidget *) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->cursor, 1);
#endif
#line 191
        }
        break;
    case 7:
        break;
    }

#if __SIZEOF_POINTER__ > 4
    if (((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->state == 3) {
#else
#line 197
    if (((FrontendPanelTransitionView *) g_profileStatisticsScreen)->state == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
        ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->clock += animationStep;
#else
#line 198
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->clock += animationStep;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->cursor, struct NodeFrontendAnimateSlotSelectionMenu *)->style = Math_Cosf((f32) ((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->clock * 0.0033333334f) * 30.0f + 220.0f;
#else
#line 199
        ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->cursor->style = Math_Cosf((f32) ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->clock * 0.0033333334f) * 30.0f + 220.0f;
#endif
#line 200
#if __SIZEOF_POINTER__ > 4
        node = SmpOverlay_GetSlotValue(GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->handle, void *), 0);
#else
#line 200
        node = SmpOverlay_GetSlotValue(((FrontendPanelTransitionView *) g_profileStatisticsScreen)->handle, 0);
#endif
#line 201
#if __SIZEOF_POINTER__ > 4
        if (node != GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->focus, NodeFrontendAnimateSlotSelectionMenu *)) {
#else
#line 201
        if (node != ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->focus) {
#endif
#line 202
            SoundElement_PlayFlatSound(3710);
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->focus)!= 0) {
#else
#line 203
            if (((FrontendPanelTransitionView *) g_profileStatisticsScreen)->focus != 0) {
#endif
#line 204
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->focus, struct NodeFrontendAnimateSlotSelectionMenu *)->style = 110;
#else
#line 204
                ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->focus->style = 110;
#endif
#line 205
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->focus, node);
#else
#line 206
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->focus = node;
#endif
#line 207
            node->style = 225;
            Focus_RefreshUnlockedFocusLabel();
            Focus_UpdateFocusCaption();
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->cursor, struct NodeFrontendAnimateSlotSelectionMenu *)->x = node->x - 2;
#else
#line 210
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->cursor->x = node->x - 2;
#endif
#line 211
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(((FrontendPanelTransitionView *) GUEST_GET(g_profileStatisticsScreen, SlotSelectionMenuBlock *))->cursor, struct NodeFrontendAnimateSlotSelectionMenu *)->y = node->y;
#else
#line 211
            ((FrontendPanelTransitionView *) g_profileStatisticsScreen)->cursor->y = node->y;
#endif
#line 212
        }
    }
    return 0;
}

#if !(defined(VERSION_EU) || defined(VERSION_US))
unsigned int k_SlotZeroWords[1] = {
    0x00000000,
};
#endif
#if defined(VERSION_EU) || defined(VERSION_US)
const unsigned int k_SlotZeroWords[1] = {
    0x00000000,
};
#endif

/* 80406A88_2.CPP */

/* 80408AC4_19.CPP */
