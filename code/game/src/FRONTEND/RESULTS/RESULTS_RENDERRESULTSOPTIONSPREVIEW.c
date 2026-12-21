#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void R_CaptureSurface(unsigned, unsigned);
extern void R_CaptureScissor(unsigned, unsigned, unsigned, unsigned);
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.H"
#include "FRONTEND/RESULTS_LOADTRIALCOMPLETIONFLAGS.H"
#include "FRONTEND/RESULTS.H"
#include "ui/preview_ready.h"
extern void *g_trialCatalogueScreen;

/* Draw callback of the results screen g_trialCatalogueScreen: on draw event 1 in states 3, 8 or 9 it resets
   the fill colour g_menuModelFillEnabled to opaque white, and for each of the one or two viewports clips the
   display list to its rectangle in g_menuPlayerScissorRects (0, then 2 for the lower view), draws the player's panel through Preview_DrawModelPreview and restores the
   full-screen clip. Outside two-player mode (and unless GetMenuScreenOwner reports 0x19) it plays sound
   0x259 past the base at 0xA44 on the twentieth frame, raises the banner blink after six more
   frames, and fades the two banner sprites out by 30 per frame before hiding them. Returns zero. */












extern unsigned int g_menuPlayerScissorRects[16];
#define g_menuPlayerScissorRects STORAGE_VIEW(g_menuPlayerScissorRects, struct MenuPlayerScissorRect [])

extern s32 g_hudReferenceViewportWidth;



extern void Preview_DrawModelPreview(char *);

extern s32 Menu_IsDispatchingTopScreen(void);

extern void Widget_SetWidgetFlag08(struct WidgetFlagsView *, s32);

/* Loads the stage list of the results screen g_trialCatalogueScreen: clears its two 36-bit sets at 0xA74 and
   0xA79, copies into the first the 36 cleared-stage bits that the player record g_localPlayerProfiles[index at
   0xA5C] keeps for the current mode g_gameControllerMode (at 0x7E, 0x83, 0x88 or 0x8D for modes 1 to 4), and
   refreshes the list through Results_RefreshTrialCatalogueWidgets. */







extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct ResultsPreviewProfile [])

extern void Defs_SetBitValue(u8 *, s32, s32);

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern int mwui_enable_all_unlocks(void);

s32 Results_RenderResultsOptionsPreview(void *unused0, void *unused1, s32 event) {
    s32 views;
    s32 i;
    s32 alpha;
    s32 k;

    /* The bust and the arena bay are alive in every state the page has its panels in, not only the settled ones. */
    if (event == 1 && Menu_IsDispatchingTopScreen() && trial_preview_drawn(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->state)) {
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        views = 1;
        if (g_gameSettings.controllerMode == 2) {
            views = 2;
        }
        R_CaptureSurface((unsigned)SCREEN_WD, (unsigned)SCREEN_HT);
        for (i = 0, k = 0; i < views; i++, k = 2) {
            R_CaptureScissor((g_menuPlayerScissorRects[k].left) * 4, (g_menuPlayerScissorRects[k].top) * 4, (g_menuPlayerScissorRects[k].right) * 4, (g_menuPlayerScissorRects[k].bottom) * 4);
            Preview_DrawModelPreview(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->panels[i]);
            R_CaptureScissor((0) * 4, (0) * 4, (SCREEN_WD - 1) * 4, (SCREEN_HT - 1) * 4);
        }
        if (g_gameSettings.controllerMode != 2 && GetMenuScreenOwner() != 25) {
            if (((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames < 20) {
                /* The arena preview is asked for on the page's first drawn frame, not after twenty of them: the cartridge
                 * waited so its slide in and sound could finish first, which left the arena bay black for a third of a
                 * second after the page showed. The banner and its sound keep the twentieth frame. */
                if (trial_preview_arena_due(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->state, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames)) {
                    Menu_SetOptionsSceneSelection(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection + 601);
                }
                if (++((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames == 20) {
                    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinkDelay = 0;
                }
            }
            if (((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinkDelay != -1) {
                if (++((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinkDelay >= 6) {
                    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinking = 1;
                    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinkDelay = -1;
                }
            }
            if (((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinking == 1) {
                alpha = ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->banner))->alpha;
#line 102
                alpha -= 30;
                if (alpha <= 0) {
                    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->blinking = 0;
                    Widget_SetWidgetFlag08(((struct WidgetFlagsView *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->bannerShadow)), 0);
#line 106
                    Widget_SetWidgetFlag08(((struct WidgetFlagsView *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->banner)), 0);
#line 107
                    alpha = 0xFF;
                }
                ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->banner))->alpha = alpha;
#line 110
                ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->bannerShadow))->alpha = alpha;
#line 111
            }
        }
    }
    return 0;
}

void Results_LoadTrialCompletionFlags(void) {
    s32 i;

    i = 0;
    do {
        Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, 0);
        Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->pending, i, 0);
        i++;
    } while (i < 36);
    switch (g_gameSettings.controllerMode) {
    case 1:
        i = 0;
        do {
            Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, Defs_TestBit(g_localPlayerProfiles[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].single, i));
            i++;
        } while (i < 36);
        break;
    case 2:
        i = 0;
        do {
            Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, Defs_TestBit(g_localPlayerProfiles[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].versus, i));
            i++;
        } while (i < 36);
        break;
    case 3:
        i = 0;
        do {
            Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, Defs_TestBit(g_localPlayerProfiles[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].three, i));
            i++;
        } while (i < 36);
        break;
    case 4:
        i = 0;
        do {
            Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, Defs_TestBit(g_localPlayerProfiles[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].four, i));
            i++;
        } while (i < 36);
        break;
    }
    if (mwui_enable_all_unlocks()) {
        for (i = 0; i < 36; i++) {
            Defs_SetBitValue(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, i, 1);
        }
    }
    Results_RefreshTrialCatalogueWidgets();
}

#include "COMMON/RESULTSOPTIONSSCREEN.H"
extern struct ResultsOptionEntry g_trialCatalogueStages[];

/* Backtracking search over the 36 unlock nodes of g_trialCatalogueStages: while any node is still set in the
   remaining bit set, appends to the -1-terminated path the first remaining node linked to the
   path's last node, clears its bit and recurses, undoing the step when the recursion fails. Every
   exit returns one, so the first linked choice at each depth is always kept. */
s32 Results_FindUnlockPath(u8 *remaining, s32 *path) {
    s32 anyLeft;
    s32 node;
    s32 last;
    s32 linked;

    anyLeft = 0;
    node = 0;
    do {
        if (Defs_TestBit(remaining, node) == 1) {
            anyLeft = 1;
        }
        node++;
    } while (node < 36 && anyLeft == 0);
    if (anyLeft != 0) {
        last = 0;
        while (path[last] != -1) {
            last++;
        }
        last--;
        node = 0;
        while (node < 36) {
            if (Defs_TestBit(remaining, node) == 0) {
                node++;
            } else {
                linked = Results_IsUnlockLinked(g_trialCatalogueStages[path[last]].id, g_trialCatalogueStages[node].id);
                if (linked == 1) {
                    last++;
                    path[last] = node;
                    path[last + 1] = -1;
                    Defs_SetBitValue(remaining, node, 0);
                    if (Results_FindUnlockPath(remaining, path) == linked) {
                        return 1;
                    }
                    Defs_SetBitValue(remaining, node, 1);
                    path[last] = -1;
                    last--;
                }
                node++;
            }
        }
    }
    return 1;
}
