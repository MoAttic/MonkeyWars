#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.H"
#include "FRONTEND/RESULTS_UPDATERESULTSHEADING.H"
#include "FRONTEND/RESULTS_FILLPROFILEWEAPONROWS.H"
#include "FRONTEND/RESULTS_LOADTRIALCOMPLETIONFLAGS.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"

/* The resource ids of this screen are numbered per version: de two lower than us, eu-x four higher
   (the same 11 ids at 19 sites, checked word by word against each ROM). */
static inline s32 resultsRes(s32 id) {
#if defined(VERSION_DE)
    return id - 2;
#elif defined(VERSION_EU_X)
    return id + 4;
#else
    return id;
#endif
}

#if defined(VERSION_US) || defined(VERSION_US_REV1) || defined(VERSION_EU) || defined(VERSION_DE) || defined(VERSION_EU_X)
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/ANIMATION.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
extern unsigned char g_trialCatalogueStages[];
#define g_trialCatalogueStages STORAGE_VIEW(g_trialCatalogueStages, struct ResultsOptionEntry [])
void Defs_SetBitValue(u8 *bits, s32 bitIndex, s32 found);
void Results_SelectSuggestedTrial(void);
void Frontend_InitMenuImage(s32 *record, s32 first, s32 second, s32 third, s32 fourth);




/* The option block at g_gameOptions: its byte 5 is the screen mode, also read as g_gameControllerMode elsewhere. */
struct GameOptions {
    s32 word0;
    u8 byte4;
    u8 mode;
};
extern struct GameOptions g_gameOptions;
/* Whether Results_CreateResultsOptionsScreen opened the match display (Menu_InitializeOptionsScene): the one player
   modes 1, 3 and 4 do, the two player mode 2 does not. Closing the screen releases it in the same modes. */
s32 Results_OptionsSceneInUse(void) {
    return g_gameOptions.mode == 1 || g_gameOptions.mode == 3 || g_gameOptions.mode == 4;
}
/* Builds the results options screen into g_trialCatalogueScreen: slides its two side panels in over four frames,
   finds the first active player, clears the pending flags of the eight status records, and runs the
   per-mode setup selected by the option byte. Returns zero. */
s32 Results_CreateResultsOptionsScreen(MenuWidget *rootWidget) {
    ResultsOptionsScreen *screen;
    s32 i;
    s32 d;
    s32 mode;
    MenuWidget *wLeft;
    MenuWidget *wRight;
    MenuWidget *wHead;
    MenuWidget *wItem;
    screen = Cache_AllocateMemory(2688);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_trialCatalogueScreen, screen);
#else
#line 66
    g_trialCatalogueScreen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(screen->root, rootWidget);
#else
#line 67
    screen->root = rootWidget;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->nodes, SmpOverlay_CreateOverlayNode(rootWidget, 4));
#else
#line 68
    g_trialCatalogueScreen->nodes = SmpOverlay_CreateOverlayNode(rootWidget, 4);
#endif
#line 69
    SmpOverlay_ShowSlotById(rootWidget, 0, resultsRes(318));
    SmpOverlay_ShowSlotById(rootWidget, 1, resultsRes(318));
    SmpOverlay_ShowSlotById(rootWidget, 2, resultsRes(318));
    SmpOverlay_ShowSlotById(rootWidget, 3, resultsRes(318));
    for (i = 0; i < 36; i++) {
#if __SIZEOF_POINTER__ > 4
        Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, i, 0);
#else
#line 74
        Defs_SetBitValue(g_trialCatalogueScreen->owned, i, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->pending, i, 0);
#else
#line 75
        Defs_SetBitValue(g_trialCatalogueScreen->pending, i, 0);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->state = 1;
#else
#line 77
    g_trialCatalogueScreen->state = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->slideFrames = 4;
#else
#line 78
    g_trialCatalogueScreen->slideFrames = 4;
#endif
    wLeft = Node_FindWidgetByResourceId(rootWidget, resultsRes(325));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftPanel, wLeft);
#else
#line 80
    g_trialCatalogueScreen->leftPanel = wLeft;
#endif
#line 81
    wLeft->x -= wLeft->width;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftStep = GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftPanel, MenuWidget *)->width / 4;
#else
#line 82
    g_trialCatalogueScreen->leftStep = g_trialCatalogueScreen->leftPanel->width / 4;
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
    d = GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftPanel, MenuWidget *)->width - GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftStep * 4;
#else
#line 83
    d = g_trialCatalogueScreen->leftPanel->width - g_trialCatalogueScreen->leftStep * 4;
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->leftPanel, MenuWidget *)->x += d;
#else
#line 84
    g_trialCatalogueScreen->leftPanel->x += d;
#endif
#line 85
    wRight = Node_FindWidgetByResourceId(rootWidget, resultsRes(324));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightPanel, wRight);
#else
#line 86
    g_trialCatalogueScreen->rightPanel = wRight;
#endif
#line 87
    wRight->x += wRight->width;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightStep = GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightPanel, MenuWidget *)->width / 4;
#else
#line 88
    g_trialCatalogueScreen->rightStep = g_trialCatalogueScreen->rightPanel->width / 4;
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
    d = GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightPanel, MenuWidget *)->width - GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightStep * 4;
#else
#line 89
    d = g_trialCatalogueScreen->rightPanel->width - g_trialCatalogueScreen->rightStep * 4;
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->rightPanel, MenuWidget *)->x -= d;
#else
#line 90
    g_trialCatalogueScreen->rightPanel->x -= d;
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->resource, SmpFlicker_CreateFlickerWidget(resultsRes(321), 110));
#else
#line 91
    g_trialCatalogueScreen->resource = SmpFlicker_CreateFlickerWidget(resultsRes(321), 110);
#endif
#line 92
    wHead = Node_FindWidgetByResourceId(rootWidget, resultsRes(319));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->focusItem, wHead);
#else
#line 93
    g_trialCatalogueScreen->focusItem = wHead;
#endif
#line 94
    Widget_SetWidgetFlag08(wHead, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owner, (void *)Node_FindWidgetByResourceId(rootWidget, resultsRes(340)));
#else
#line 95
    g_trialCatalogueScreen->owner = (void *)Node_FindWidgetByResourceId(rootWidget, resultsRes(340));
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->item155, Node_FindWidgetByResourceId(rootWidget, resultsRes(341)));
#else
#line 96
    g_trialCatalogueScreen->item155 = Node_FindWidgetByResourceId(rootWidget, resultsRes(341));
#endif
#line 97
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player = 0;
#else
#line 97
    g_trialCatalogueScreen->player = 0;
#endif
    for (i = 0; i < 4; i++) {
        if (((struct Status *)g_playerSettings)[i].active == 1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player = i;
#else
#line 100
            g_trialCatalogueScreen->player = i;
#endif
            break;
        }
    }
    for (i = 0; i < 8; i++) {
        if (((struct Status *)g_playerSettings)[i].pendingClear == 1) {
            ((struct Status *)g_playerSettings)[i].active = 0;
            ((struct Status *)g_playerSettings)[i].pendingClear = 0;
        }
    }
    Results_LoadTrialCompletionFlags();
    Results_SelectSuggestedTrial();
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->window, Node_FindWidgetByResourceId(rootWidget, (u16)g_trialCatalogueStages[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection].id));
#else
#line 112
    g_trialCatalogueScreen->window = Node_FindWidgetByResourceId(rootWidget, (u16)g_trialCatalogueStages[g_trialCatalogueScreen->selection].id);
#endif
#line 113
    Results_RefreshTrialSelectionLabel();
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage((s32 *)GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *), 103, 0, 0, 0);
#else
#line 116
    Frontend_InitMenuImage((s32 *)g_trialCatalogueScreen, 103, 0, 0, 0);
#endif
    wItem = Node_FindWidgetByResourceId(rootWidget, resultsRes(337));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->item, wItem);
#else
#line 118
    g_trialCatalogueScreen->item = wItem;
#endif
#line 119
    wItem->alpha = 0xFF;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->modeFlag = 0;
#else
#line 120
    g_trialCatalogueScreen->modeFlag = 0;
#endif
    mode = g_gameOptions.mode;
    if (mode < 5) {
        if (mode >= 3) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->modeFlag = 1;
#else
#line 124
            g_trialCatalogueScreen->modeFlag = 1;
#endif
            Results_RefreshTrialCharacterPreview();
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinking = 0;
#else
#line 128
    g_trialCatalogueScreen->blinking = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->frames = 0;
#else
#line 129
    g_trialCatalogueScreen->frames = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->blinkDelay = -1;
#else
#line 130
    g_trialCatalogueScreen->blinkDelay = -1;
#endif
    switch (g_gameOptions.mode) {
    case 1:
    case 3:
    case 4:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->bannerShadow, Node_FindWidgetByResourceId(rootWidget, resultsRes(317)));
#else
#line 135
        g_trialCatalogueScreen->bannerShadow = Node_FindWidgetByResourceId(rootWidget, resultsRes(317));
#endif
#line 136
        Menu_InitializeOptionsScene();
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->banner, Node_FindWidgetByResourceId(rootWidget, resultsRes(327)));
#else
#line 137
        g_trialCatalogueScreen->banner = Node_FindWidgetByResourceId(rootWidget, resultsRes(327));
#endif
#line 138
        Node_FindWidgetByResourceId(rootWidget, resultsRes(328))->alpha = 110;
        break;
    case 2:
        break;
    }
    switch (g_gameOptions.mode) {
    case 1:
        Results_FillProfileWeaponRows();
        break;
    case 3:
        Results_FillSelectedPlayerWeaponRows();
        break;
    case 2:
        Results_FillTwoPlayerWeaponRows();
        break;
    }
    if (g_gameOptions.mode != 2) {
        Results_UpdateResultsHeading();
    }
    SoundElement_PlayFlatSound(3704);
    return 0;
}
#endif

/* Places the models of the first two active players on the screen g_trialCatalogueScreen: calls
   Tsmos_SetModeOneFlag(1) and Tsmos_DeactivateControllerState, clears the word at 0xA58, and for each player whose 150-byte
   status record in g_playerSettings_Achieve has byte 0x78 equal to one maps its kind byte at 0x80 to a 0x70-byte
   row of g_characterPortraitRecords through Key_FindKeyIndex_Key and shows object 0x38F plus the kind through
   Preview_InitModelPreview in the next 0x4A8-byte view from 0x20 of the screen, using layout 0 of the row
   (uniform scale, position, float and word) for the first model and layout 2 for the second.
   Returns zero. */











s32 Results_ShowResultsPlayerModels(void) {
    s32 shown;
    s32 layout;
    s32 view;
    s32 row;
    s32 i;
    CVector3 scale;
    struct Status *status;
    s32 offset;

    Tsmos_SetModeOneFlag(1);
    Tsmos_DeactivateControllerState();
    shown = 0;
    layout = 0;
    i = 0;
    offset = 0;
    view = 32;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->wordA58 = 0;
#else
#line 197
    g_trialCatalogueScreen->wordA58 = 0;
#endif
next:
    status = (struct Status *)((char *)g_playerSettings + offset);
    if (status->active == 1) {
        shown++;
        row = Key_FindKeyIndex(status->kind);
        scale.x = g_characterPortraitRecords[row].scale[layout];
        scale.y = g_characterPortraitRecords[row].scale[layout];
        scale.z = g_characterPortraitRecords[row].scale[layout];
#if __SIZEOF_POINTER__ > 4
        Preview_InitModelPreview((char *)GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *) + view, 9, status->kind + 911, 75, 24000, scale,
                      g_characterPortraitRecords[row].position[layout], g_characterPortraitRecords[row].distance[layout],
                      g_characterPortraitRecords[row].light[layout]);
#else
#line 206
        Preview_InitModelPreview((char *)g_trialCatalogueScreen + view, 9, status->kind + 911, 75, 24000, scale,
                      g_characterPortraitRecords[row].position[layout], g_characterPortraitRecords[row].distance[layout],
                      g_characterPortraitRecords[row].light[layout]);
#endif
        view += 1192;
        layout = 2;
        if (shown >= layout) {
            goto done;
        }
    }
    i++;
    offset += 150;
    if (i < 4) {
        goto next;
    }
done:
    return 0;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_RESULTS_RESULTS_CREATERESULTSOPTIONSSCREEN_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_RESULTS_RESULTS_CREATERESULTSOPTIONSSCREEN_C.H"
#endif
#endif
/* end of guest layout checks */
