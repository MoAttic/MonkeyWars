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

    ((g_profileStatisticsScreen) = ((SlotSelectionMenuBlock *) Cache_AllocateMemory(sizeof(SlotSelectionMenuBlock))));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->root) = (menuTree));
#line 51
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->list = ((void *)(SmpOverlay_CreateOverlayNode(((MenuOverlayOwnerView *)(((uintptr_t)(menuTree)))), 4)));
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(menuTree)))), 0, slotRes(513));
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(menuTree)))), 1, slotRes(513));
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(menuTree)))), 2, slotRes(513));
    SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(((uintptr_t)(menuTree)))), 3, slotRes(513));
#line 56
    /* SmpOverlay_CreateOverlayNode_Slot is published to this unit as handing back a word while SmpOverlay_SetObjectValue is
     * published as taking the pool object that word names; the cast puts that object view back on
     * the pool stored at +0x004 and carries it through unchanged. */
    SmpOverlay_SetObjectValue(((struct Object6C *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->list)), 1);
#line 60

    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->menuPhase = 1;
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->reservedWord = 4;
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492) = (Node_FindWidgetByResourceId(menuTree, slotRes(492))));
#line 64
    ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->x = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->x - ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->w;
#line 65
    shift = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->w;
#line 66
    if (shift < 0) {
        shift += 3;
    }
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->round492 = shift >> 2;
    adjust = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->w - ((shift >> 2) << 2);
#line 71
    ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->x = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item492))->x + adjust;
#line 72

    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491) = (Node_FindWidgetByResourceId(menuTree, slotRes(491))));
#line 74
    ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->x = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->x + ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->w;
#line 75
    shift = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->w;
#line 76
    if (shift < 0) {
        shift += 3;
    }
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->round491 = shift >> 2;
    adjust = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->w - ((shift >> 2) << 2);
#line 81
    ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->x = ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item491))->x - adjust;
#line 82

    Node_FindWidgetByResourceId(menuTree, slotRes(488))->alpha = 110;
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->lookup486 = ((void *)(SmpFlicker_CreateFlickerWidget((s32)slotRes(486), 255)));
#line 85

    item = Node_FindWidgetByResourceId(menuTree, slotRes(486));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item486) = (item));
#line 88
    Widget_SetWidgetFlag08(item, 0);

    item = Node_FindWidgetByResourceId(menuTree, slotRes(563));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item563) = (item));
#line 92
    Widget_SetWidgetFlag08(item, 0);

    Node_FindWidgetByResourceId(menuTree, slotRes(496))->alpha = 110;
    Node_FindWidgetByResourceId(menuTree, slotRes(497))->alpha = 120;

    item = Node_FindWidgetByResourceId(menuTree, slotRes(512));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item512) = (item));
#line 99
    Widget_SetWidgetFlag08(item, 0);

    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->style = 0;
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->reservedWord1 = 27;
    item = Node_FindWidgetByResourceId(menuTree, slotRes(511));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item511) = (item));
#line 105
    Widget_SetWidgetFlag08(item, 0);

    ((SlotSelectionWidget *)(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item511))->alpha = 0;
#line 108
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->reservedWord2 = 25;
    item = Node_FindWidgetByResourceId(menuTree, slotRes(510));
    ((((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->item510) = (item));
#line 111

    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->player = 0;
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->activeSlot = -1;
    Focus_AdvanceActiveSlot(&((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->activeSlot);
    Focus_RefreshProfileStatistics();
    Focus_ShowUnlockedEntries(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->style);
    Node_FindWidgetByResourceId(menuTree, slotRes(493))->alpha = 110;
    ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen))->focus = 0;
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

    switch (((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state) {
    case 1:
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->left))->x += FRONTEND_PANEL_LEFT_STEP(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)));
#line 144
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->right))->x -= FRONTEND_PANEL_RIGHT_STEP(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)));
#line 145
        if (--((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer <= 0) {
            SoundElement_PlayFlatSound(3705);
            /* NodeFrontendAnimateSlotSelectionMenu is the hub Item view's twin (style at 0x10, x/y at 0x14/0x16);
               E8D8 speaks Item, so the node slots cast to it here. */
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupA)), 1);
#line 150
            SmpFlicker_StartFlicker(((struct FlickerStartView *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->fade)), 4);
#line 151
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state = 4;
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer = 4;
        }
        break;
    case 2:
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->left))->x -= FRONTEND_PANEL_LEFT_STEP(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)));
#line 157
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->right))->x += FRONTEND_PANEL_RIGHT_STEP(((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)));
#line 158
        if (--((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer <= 0) {
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state = 3;
            MarkMenuEventHandled();
            Menu_ReturnToPreviousScreen();
            return 0;
        }
        break;
    case 4:
        if (SmpFlicker_IsFlickerIdle(((struct FlickerActivityView *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->fade))) != 0) {
            SmpFlicker_RestoreFlickerValue(((struct FlickerRestoreView *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->fade)));
#line 168
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state = 6;
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer = 4;
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupB)), 1);
#line 171
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupC)), 1);
#line 172
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
        ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state = 2;
        ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer = 4;
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupB)), 0);
#line 179
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupC)), 0);
#line 180
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupA)), 0);
#line 181
        break;
    case 6:
        ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->styleValue += ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->styleStep;
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupC))->style += ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->alphaStep;
#line 185
        Focus_ShowUnlockedEntries(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->styleValue);
        if (--((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->timer <= 0) {
            ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->groupC))->style = 100;
#line 188
            Focus_ShowUnlockedEntries(110);
            ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state = 3;
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->cursor)), 1);
#line 191
        }
        break;
    case 7:
        break;
    }

    if (((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->state == 3) {
        ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->clock += animationStep;
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->cursor))->style = R_Cosf((f32) ((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->clock * 0.0033333334f) * 30.0f + 220.0f;
#line 200
        node = SmpOverlay_GetSlotValue(((void *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->handle)), 0);
#line 201
        if (node != ((NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->focus))) {
#line 202
            SoundElement_PlayFlatSound(3710);
            if (((uintptr_t)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->focus))!= 0) {
#line 204
                ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->focus))->style = 110;
#line 205
            }
            ((((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->focus) = (node));
#line 207
            node->style = 225;
            Focus_RefreshUnlockedFocusLabel();
            Focus_UpdateFocusCaption();
            ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->cursor))->x = node->x - 2;
#line 211
            ((struct NodeFrontendAnimateSlotSelectionMenu *)(((FrontendPanelTransitionView *) ((SlotSelectionMenuBlock *)(g_profileStatisticsScreen)))->cursor))->y = node->y;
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
