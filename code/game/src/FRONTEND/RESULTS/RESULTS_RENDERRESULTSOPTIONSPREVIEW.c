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
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.H"
#include "FRONTEND/RESULTS_LOADTRIALCOMPLETIONFLAGS.H"
#include "FRONTEND/RESULTS.H"
#include "ui/n64c_preview_ready.h"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_trialCatalogueScreen;
#else
#line 18
extern GUEST_PTR_FIELD(void *) g_trialCatalogueScreen;
#define g_trialCatalogueScreen STORAGE_VIEW(g_trialCatalogueScreen, ResultsOptionsScreen *)
#endif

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
extern int n64c_enable_all_unlocks(void);

s32 Results_RenderResultsOptionsPreview(void *unused0, void *unused1, s32 event) {
    s32 views;
    s32 i;
    s32 alpha;
    s32 k;

#if __SIZEOF_POINTER__ > 4
    /* The bust and the arena bay are alive in every state the page has its panels in, not only the settled ones. */
    if (event == 1 && Menu_IsDispatchingTopScreen() && n64c_trial_preview_drawn(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->state)) {
#else
#line 71
    if (event == 1 && Menu_IsDispatchingTopScreen() && n64c_trial_preview_drawn(g_trialCatalogueScreen->state)) {
#endif
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        views = 1;
        if (g_gameSettings.controllerMode == 2) {
            views = 2;
        }
        for (i = 0, k = 0; i < views; i++, k = 2) {
#if __SIZEOF_POINTER__ > 4
            gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, g_menuPlayerScissorRects[k].left, g_menuPlayerScissorRects[k].top, g_menuPlayerScissorRects[k].right, g_menuPlayerScissorRects[k].bottom);
#else
#line 82
            gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, g_menuPlayerScissorRects[k].left, g_menuPlayerScissorRects[k].top, g_menuPlayerScissorRects[k].right, g_menuPlayerScissorRects[k].bottom);
#endif
#if __SIZEOF_POINTER__ > 4
            Preview_DrawModelPreview(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->panels[i]);
#else
#line 83
            Preview_DrawModelPreview(g_trialCatalogueScreen->panels[i]);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#else
#line 84
            gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#endif
        }
        if (g_gameSettings.controllerMode != 2 && GetMenuScreenOwner() != 25) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->frames < 20) {
#else
#line 87
            if (g_trialCatalogueScreen->frames < 20) {
#endif
                /* The arena preview is asked for on the page's first drawn frame, not after twenty of them: the cartridge
                 * waited so its slide in and sound could finish first, which left the arena bay black for a third of a
                 * second after the page showed. The banner and its sound keep the twentieth frame. */
#if __SIZEOF_POINTER__ > 4
                if (n64c_trial_preview_arena_due(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->state, GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->frames)) {
                    Menu_SetOptionsSceneSelection(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection + 601);
                }
#else
                if (n64c_trial_preview_arena_due(g_trialCatalogueScreen->state, g_trialCatalogueScreen->frames)) {
                    Menu_SetOptionsSceneSelection(g_trialCatalogueScreen->selection + 601);
                }
#endif
#if __SIZEOF_POINTER__ > 4
                if (++GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->frames == 20) {
#else
#line 88
                if (++g_trialCatalogueScreen->frames == 20) {
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinkDelay = 0;
#else
#line 91
                    g_trialCatalogueScreen->blinkDelay = 0;
#endif
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinkDelay != -1) {
#else
#line 94
            if (g_trialCatalogueScreen->blinkDelay != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
                if (++GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinkDelay >= 6) {
#else
#line 95
                if (++g_trialCatalogueScreen->blinkDelay >= 6) {
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinking = 1;
#else
#line 96
                    g_trialCatalogueScreen->blinking = 1;
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinkDelay = -1;
#else
#line 97
                    g_trialCatalogueScreen->blinkDelay = -1;
#endif
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinking == 1) {
#else
#line 100
            if (g_trialCatalogueScreen->blinking == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                alpha = GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->banner, MenuWidget *)->alpha;
#else
#line 101
                alpha = g_trialCatalogueScreen->banner->alpha;
#endif
#line 102
                alpha -= 30;
                if (alpha <= 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinking = 0;
#else
#line 104
                    g_trialCatalogueScreen->blinking = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->bannerShadow, struct WidgetFlagsView *), 0);
#else
#line 105
                    Widget_SetWidgetFlag08(g_trialCatalogueScreen->bannerShadow, 0);
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
                    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->banner, struct WidgetFlagsView *), 0);
#else
#line 106
                    Widget_SetWidgetFlag08(g_trialCatalogueScreen->banner, 0);
#endif
#line 107
                    alpha = 0xFF;
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->banner, MenuWidget *)->alpha = alpha;
#else
#line 109
                g_trialCatalogueScreen->banner->alpha = alpha;
#endif
#line 110
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->bannerShadow, MenuWidget *)->alpha = alpha;
#else
#line 110
                g_trialCatalogueScreen->bannerShadow->alpha = alpha;
#endif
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
#if __SIZEOF_POINTER__ > 4
        Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, 0);
#else
#line 122
        Defs_SetBitValue(g_trialCatalogueScreen->owned, i, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->pending, i, 0);
#else
#line 123
        Defs_SetBitValue(g_trialCatalogueScreen->pending, i, 0);
#endif
        i++;
    } while (i < 36);
    switch (g_gameSettings.controllerMode) {
    case 1:
        i = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].single, i));
#else
#line 130
            Defs_SetBitValue(g_trialCatalogueScreen->owned, i, Defs_TestBit(g_localPlayerProfiles[g_trialCatalogueScreen->player].single, i));
#endif
            i++;
        } while (i < 36);
        break;
    case 2:
        i = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].versus, i));
#else
#line 137
            Defs_SetBitValue(g_trialCatalogueScreen->owned, i, Defs_TestBit(g_localPlayerProfiles[g_trialCatalogueScreen->player].versus, i));
#endif
            i++;
        } while (i < 36);
        break;
    case 3:
        i = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].three, i));
#else
#line 144
            Defs_SetBitValue(g_trialCatalogueScreen->owned, i, Defs_TestBit(g_localPlayerProfiles[g_trialCatalogueScreen->player].three, i));
#endif
            i++;
        } while (i < 36);
        break;
    case 4:
        i = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, Defs_TestBit(g_localPlayerProfiles[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].four, i));
#else
#line 151
            Defs_SetBitValue(g_trialCatalogueScreen->owned, i, Defs_TestBit(g_localPlayerProfiles[g_trialCatalogueScreen->player].four, i));
#endif
            i++;
        } while (i < 36);
        break;
    }
    if (n64c_enable_all_unlocks()) {
        for (i = 0; i < 36; i++) {
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, 1);
#else
            Defs_SetBitValue(g_trialCatalogueScreen->owned, i, 1);
#endif
        }
    }
    Results_RefreshTrialCatalogueWidgets();
}

extern unsigned char g_trialCatalogueStages[];
#define g_trialCatalogueStages STORAGE_VIEW(g_trialCatalogueStages, struct ProfileWeaponRowEntry [])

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
                linked = Results_IsUnlockLinked(g_trialCatalogueStages[path[last]].value, g_trialCatalogueStages[node].value);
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
