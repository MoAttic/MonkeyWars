#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern void R_CaptureSurface(unsigned, unsigned);
extern void R_CaptureScissor(unsigned, unsigned, unsigned, unsigned);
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

extern void *g_setupScreen;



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

    if (event == 1 && (((struct VersusResultsScreen *)(g_setupScreen))->state == 3 || ((struct VersusResultsScreen *)(g_setupScreen))->state == 8 || ((struct VersusResultsScreen *)(g_setupScreen))->state == 9)) {
        /* MIXED: the ROM keeps both stores, so the first is an in-struct store of the same word (data typing open). */
        ((struct MenuRenderFill *)&g_menuModelFillEnabled)->mode = 0;
        g_menuModelFillEnabled = 1;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        R_CaptureSurface((unsigned)g_hudReferenceViewportWidth, (unsigned)g_hudReferenceViewportHeight);
        R_CaptureScissor((0) * 4, (0) * 4, (g_hudReferenceViewportWidth - 1) * 4, (g_hudReferenceViewportHeight - 1) * 4);
        g_menuModelFillColor[3] = 210.0f;
        if (GetMenuScreenOwner() == 20 && g_selectionMessageReply.ready == 0) {
            for (i = 0; i < 4; i++) {
#if defined(VERSION_DE)

#if defined(VERSION_DE)
Preview_DrawMenuModelItem
#else
Frontend_DrawResultModelPreviewDe
#endif
(((struct VersusResultsScreen *)(g_setupScreen))->panels[i]);
#else

#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Preview_DrawMenuModelItem
#else
Preview_DrawMenuModelItem_Setupresults
#endif
(((struct VersusResultsScreen *)(g_setupScreen))->panels[i]);
#endif
            }
        }
        if (((struct VersusResultsScreen *)(g_setupScreen))->winner == 0) {
#if defined(VERSION_DE)

#if defined(VERSION_DE)
Preview_DrawMenuModelItem
#else
Frontend_DrawResultModelPreviewDe
#endif
(((struct VersusResultsScreen *)(g_setupScreen))->tie);
#else

#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Preview_DrawMenuModelItem
#else
Preview_DrawMenuModelItem_Setupresults
#endif
(((struct VersusResultsScreen *)(g_setupScreen))->tie);
#endif
        }
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[3] = 255.0f;
    }
    if (event == 0 && GetMenuScreenOwner() != 25) {
        if (((struct VersusResultsScreen *)(g_setupScreen))->frames < 20) {
            if (++((struct VersusResultsScreen *)(g_setupScreen))->frames == 20 && ((struct VersusResultsScreen *)(g_setupScreen))->winner > 0) {
                Menu_SetOptionsSceneSelection(ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(((struct VersusResultsScreen *)(g_setupScreen))->winnerSlot), ((struct VersusResultsScreen *)(g_setupScreen))->winner) + 601);
                ((struct VersusResultsScreen *)(g_setupScreen))->blinkDelay = 0;
            }
        }
        if (((struct VersusResultsScreen *)(g_setupScreen))->blinkDelay != -1) {
            if (++((struct VersusResultsScreen *)(g_setupScreen))->blinkDelay >= 6) {
                ((struct VersusResultsScreen *)(g_setupScreen))->blinking = 1;
                ((struct VersusResultsScreen *)(g_setupScreen))->blinkDelay = -1;
            }
        }
        if (((struct VersusResultsScreen *)(g_setupScreen))->blinking == 1) {
            alpha = ((struct ResourceSmpFlickerCreateFlickerWidget *)(((struct VersusResultsScreen *)(g_setupScreen))->banner))->value;
#line 114
            alpha -= 30;
            if (alpha <= 0) {
                ((struct VersusResultsScreen *)(g_setupScreen))->blinking = 0;
                Widget_SetWidgetFlag08(((struct ResourceSmpFlickerCreateFlickerWidget *)(((struct VersusResultsScreen *)(g_setupScreen))->bannerShadow)), 0);
#line 118
                Widget_SetWidgetFlag08(((struct ResourceSmpFlickerCreateFlickerWidget *)(((struct VersusResultsScreen *)(g_setupScreen))->banner)), 0);
#line 119
                alpha = 0xFF;
            }
            ((struct ResourceSmpFlickerCreateFlickerWidget *)(((struct VersusResultsScreen *)(g_setupScreen))->banner))->value = alpha;
#line 122
            ((struct ResourceSmpFlickerCreateFlickerWidget *)(((struct VersusResultsScreen *)(g_setupScreen))->bannerShadow))->value = alpha;
#line 123
        }
    }
    return 0;
}
