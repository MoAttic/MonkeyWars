#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/CONTROL.H"
#include "TYPES.H"
#include "FRONTEND/SCENARIO_RESULT_ROWS.H"
#include "SCENARIOSETUPSCREEN/SCENARIOSETUPSCREEN.H"

/* Draw callback of the versus results screen g_setupScreen: on draw event 1 in states 3, 8 or 9 it
   sets the fill g_menuModelFillEnabled to blended white, restores the full-screen clip, and at alpha 210 draws
   the four player panels (on screen 0x14 with no pending pause) and the tie panel at 0x308 unless a
   winner is set, then resets the fill. On update event 0 (unless GetMenuScreenOwner reports 0x19) it
   plays the winner's voice on the twentieth frame, raises the banner blink six frames later, and
   fades the two banner sprites out by 30 per frame before hiding them. Returns zero. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_setupScreen;
#else
#line 25
extern GUEST_PTR_FIELD(void *) g_setupScreen;
#define g_setupScreen STORAGE_VIEW(g_setupScreen, struct VersusResultsScreen *)
#endif



#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
extern void Preview_DrawMenuModelItem(char *);
#else
#endif

#if defined(VERSION_DE)
extern void Preview_DrawMenuModelItem(char *);
#else
#endif


extern void Widget_SetWidgetFlag08(struct ResourceSmpFlickerCreateFlickerWidget *, s32);

s32 Frontend_DrawSetupResultPanels(void *unused0, void *unused1, s32 event) {
    s32 i;
    s32 alpha;

#if __SIZEOF_POINTER__ > 4
    if (event == 1 && (GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->state == 3 || GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->state == 8 || GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->state == 9)) {
#else
#line 46
    if (event == 1 && (g_setupScreen->state == 3 || g_setupScreen->state == 8 || g_setupScreen->state == 9)) {
#endif
        /* MIXED: the ROM keeps both stores, so the first is an in-struct store of the same word (data typing open). */
        ((struct MenuRenderFill *)&g_menuModelFillEnabled)->mode = 0;
        g_menuModelFillEnabled = 1;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
#if __SIZEOF_POINTER__ > 4
        gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, g_hudReferenceViewportWidth - 1, g_hudReferenceViewportHeight - 1);
#else
#line 54
        gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, g_hudReferenceViewportWidth - 1, g_hudReferenceViewportHeight - 1);
#endif
        g_menuModelFillColor[3] = 210.0f;
        if (GetMenuScreenOwner() == 20 && g_selectionMessageReply.ready == 0) {
            for (i = 0; i < 4; i++) {
#if defined(VERSION_DE)

#if defined(VERSION_DE)
Preview_DrawMenuModelItem
#else
Frontend_DrawResultModelPreviewDe
#endif
#if __SIZEOF_POINTER__ > 4
(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->panels[i]);
#else
#line 65
(g_setupScreen->panels[i]);
#endif
#else

#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Preview_DrawMenuModelItem
#else
Preview_DrawMenuModelItem_Setupresults
#endif
#if __SIZEOF_POINTER__ > 4
(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->panels[i]);
#else
#line 73
(g_setupScreen->panels[i]);
#endif
#endif
            }
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->winner == 0) {
#else
#line 77
        if (g_setupScreen->winner == 0) {
#endif
#if defined(VERSION_DE)

#if defined(VERSION_DE)
Preview_DrawMenuModelItem
#else
Frontend_DrawResultModelPreviewDe
#endif
#if __SIZEOF_POINTER__ > 4
(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->tie);
#else
#line 85
(g_setupScreen->tie);
#endif
#else

#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Preview_DrawMenuModelItem
#else
Preview_DrawMenuModelItem_Setupresults
#endif
#if __SIZEOF_POINTER__ > 4
(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->tie);
#else
#line 93
(g_setupScreen->tie);
#endif
#endif
        }
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[3] = 255.0f;
    }
    if (event == 0 && GetMenuScreenOwner() != 25) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->frames < 20) {
#else
#line 100
        if (g_setupScreen->frames < 20) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (++GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->frames == 20 && GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->winner > 0) {
#else
#line 101
            if (++g_setupScreen->frames == 20 && g_setupScreen->winner > 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                Menu_SetOptionsSceneSelection(ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->winnerSlot), GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->winner) + 601);
#else
#line 102
                Menu_SetOptionsSceneSelection(ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(g_setupScreen->winnerSlot), g_setupScreen->winner) + 601);
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinkDelay = 0;
#else
#line 103
                g_setupScreen->blinkDelay = 0;
#endif
            }
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinkDelay != -1) {
#else
#line 106
        if (g_setupScreen->blinkDelay != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (++GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinkDelay >= 6) {
#else
#line 107
            if (++g_setupScreen->blinkDelay >= 6) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinking = 1;
#else
#line 108
                g_setupScreen->blinking = 1;
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinkDelay = -1;
#else
#line 109
                g_setupScreen->blinkDelay = -1;
#endif
            }
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinking == 1) {
#else
#line 112
        if (g_setupScreen->blinking == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
            alpha = GUEST_GET(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->banner, struct ResourceSmpFlickerCreateFlickerWidget *)->value;
#else
#line 113
            alpha = g_setupScreen->banner->value;
#endif
#line 114
            alpha -= 30;
            if (alpha <= 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->blinking = 0;
#else
#line 116
                g_setupScreen->blinking = 0;
#endif
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->bannerShadow, struct ResourceSmpFlickerCreateFlickerWidget *), 0);
#else
#line 117
                Widget_SetWidgetFlag08(g_setupScreen->bannerShadow, 0);
#endif
#line 118
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->banner, struct ResourceSmpFlickerCreateFlickerWidget *), 0);
#else
#line 118
                Widget_SetWidgetFlag08(g_setupScreen->banner, 0);
#endif
#line 119
                alpha = 0xFF;
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->banner, struct ResourceSmpFlickerCreateFlickerWidget *)->value = alpha;
#else
#line 121
            g_setupScreen->banner->value = alpha;
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_setupScreen, struct VersusResultsScreen *)->bannerShadow, struct ResourceSmpFlickerCreateFlickerWidget *)->value = alpha;
#else
#line 122
            g_setupScreen->bannerShadow->value = alpha;
#endif
#line 123
        }
    }
    return 0;
}
