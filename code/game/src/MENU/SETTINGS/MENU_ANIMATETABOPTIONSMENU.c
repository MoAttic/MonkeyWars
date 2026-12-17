#include "include_asm.h"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#if RAGE_NATIVE_SETTINGS
#include "COMMON/REQUESTRECAT10.H"
#include "PORT/NATIVE_OPTIONS.H"
extern int n64c_enhanced_menus(void);
#else
#line 7
#endif

/* Resource ids of this screen are numbered per version: de -10, eu-x 4 relative to us. */
static inline s32 tabRes(s32 id) {
#if defined(VERSION_DE)
    return id - 10;
#elif defined(VERSION_EU_X)
    return id + 4;
#else
    return id;
#endif
}

s32 Menu_AnimateTabOptionsMenu(void) {
    s32 cinemaState;
    s32 transitionState;
    s32 openingFrames;
    s32 closingFrames;
    s32 lastPage;
    s32 pages;
    s32 remainingPages;
    MenuWidget *openingLeftTab;
    MenuWidget *openingRightTab;
    MenuWidget *closingLeftTab;
    MenuWidget *closingRightTab;
    Shared_OptionsScreen *timer;
    Shared_OptionsScreen *finish;
    s32 *ready;

#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *) == 0) {
#else
#line 37
    if (g_optionsShortcutScreen == 0) {
#endif
        return 0;
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 35
#endif
    if (g_selectionMessageStage <= 0) {
#if __SIZEOF_POINTER__ > 4
        if ((Frontend_GetMenuImageState(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)) != 1) && ((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->state) == 0)) {
#else
#line 37
        if ((Frontend_GetMenuImageState(g_optionsShortcutScreen) != 1) && ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->state) == 0)) {
#endif
#if __SIZEOF_POINTER__ > 4
            (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->state) = 1;
#else
#line 38
            (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->state) = 1;
#endif
            Tsmos_ActivateControllerState();
            return 0;
        }
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
        cinemaState = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *) ? GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C : 0;
#else
#line 43
        cinemaState = g_cinemaSequenceState ? g_cinemaSequenceState->state3C : 0;
#endif
#else
#line 42
#if __SIZEOF_POINTER__ > 4
        cinemaState = GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C;
#else
#line 42
        cinemaState = g_cinemaSequenceState->state3C;
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 42
#endif
        if ((cinemaState == 1) && (Cinema_IsSequenceInWindow() == cinemaState)) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 0);
#else
#line 44
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 0);
#endif
#line 45
#if RAGE_NATIVE_SETTINGS
            if (!n64c_enhanced_menus()) {
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->footer, SlotSelectionWidget *)), 0);
#else
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->footer), 0);
#endif
            }
#else
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->footer, SlotSelectionWidget *)), 0);
#else
#line 45
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->footer), 0);
#endif
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rumbleIcon, SlotSelectionWidget *)), 0);
#else
#line 46
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rumbleIcon), 0);
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = 0;
#else
#line 47
            g_cinemaSequenceState->state3C = 0;
#endif
        }
#if RAGE_NATIVE_SETTINGS
        if (NativeOptions_TabSubmenuTransitionActive()) {
            s32 target;
#if __SIZEOF_POINTER__ > 4
            closingLeftTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftTab), MenuWidget *);
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftStep));
            closingRightTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightTab), MenuWidget *);
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightStep));
#else
            closingLeftTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab);
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep));
            closingRightTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab);
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep));
#endif
            if (NativeOptions_StepTabSubmenuTransition(&target)) {
                NativeOptions_TabOptionsFrame(target);
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(target);
            }
            return 0;
        }
#endif
        ready = &g_selectionMessageReply.ready;
#if RAGE_NATIVE_SETTINGS
        /* Range events also reach this page while another screen covers it. */
        if (*ready == 1 && Menu_GetPreviousScreenOwner(-1) == GAME_PAGE_TAB_OPTIONS &&
            GetMenuScreenOwner() == GAME_PAGE_TAB_OPTIONS) {
            s32 hasTabs;
#if __SIZEOF_POINTER__ > 4
            if (g_selectionMessageReply.value != -1 &&
                (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->page) != 3) {
                goto block_11;
            }
            hasTabs = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftTab), MenuWidget *) != 0 &&
                      GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightTab), MenuWidget *) != 0;
#else
            if (g_selectionMessageReply.value != -1 &&
                (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page) != 3) {
                goto block_11;
            }
            hasTabs = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab) != 0 &&
                      (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab) != 0;
#endif
#else
#line 50
        if (*ready == 1) {
#endif
#if !RAGE_NATIVE_SETTINGS
#line 50
#endif
            *ready = 0;
            if (g_selectionMessageReply.value != -1) {
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pakIcon, SlotSelectionWidget *)), 0);
#else
#line 53
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon), 0);
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->header, SlotSelectionWidget *)), 0);
#else
#line 54
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->header), 0);
#endif
#line 55
#if RAGE_NATIVE_SETTINGS
                /* The pause rows and the TAB prompt stay hidden while an Options page covers this screen. */
                NativeOptions_NoteTabSubmenuFocus(Menu_GetFocusedElementId());
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 0);
#else
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 0);
#endif
                if (NativeOptions_BeginTabSubmenuTransition(g_selectionMessageReply.value, hasTabs)) {
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *) != 0) {
                        Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *)), 0);
                    }
#else
                    if ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker) != 0) {
                        Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker), 0);
                    }
#endif
                    SoundElement_PlayFlatSound(3704);
                    return 0;
                }
                NativeOptions_TabOptionsFrame(g_selectionMessageReply.value);
#endif
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(g_selectionMessageReply.value);
                return 0;
            }
#if RAGE_NATIVE_SETTINGS
            if (NativeOptions_TakeTabSubmenuReturn(hasTabs)) {
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pakIcon, SlotSelectionWidget *)), 0);
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->header, SlotSelectionWidget *)), 1);
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 0);
                if (GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *) != 0) {
                    Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *)), 0);
                }
                finish = (Shared_OptionsScreen *)GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *);
#else
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon), 0);
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->header), 1);
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 0);
                if ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker) != 0) {
                    Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker), 0);
                }
                finish = (Shared_OptionsScreen *)g_optionsShortcutScreen;
#endif
                NativeOptions_TabOptionsFrame(-1);
                Menu_SetFocusedElement(NativeOptions_TabSubmenuReturnFocus(tabRes(893)));
                finish->page = 1;
                finish->pages = 4;
                goto block_11;
            }
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pakIcon, SlotSelectionWidget *)), 1);
#else
#line 59
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon), 1);
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->header, SlotSelectionWidget *)), 1);
#else
#line 60
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->header), 1);
#endif
#line 61
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 0);
#else
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 0);
#endif
            NativeOptions_TabOptionsFrame(-1);
            Menu_SetFocusedElement(NativeOptions_TabSubmenuReturnFocus(tabRes(893)));
#else
            Menu_SetFocusedElement(tabRes(893));
#endif
            goto block_11;
        }
block_11:
#if __SIZEOF_POINTER__ > 4
        transitionState = (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->page);
#else
#line 65
        transitionState = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page);
#endif
        switch (transitionState) {
        case 1:
#if __SIZEOF_POINTER__ > 4
            openingLeftTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftTab), MenuWidget *);
#else
#line 68
            openingLeftTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab);
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
            openingLeftTab->x = (u16) (openingLeftTab->x + (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftStep));
#else
#line 69
            openingLeftTab->x = (u16) (openingLeftTab->x + (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep));
#endif
#if __SIZEOF_POINTER__ > 4
            openingRightTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightTab), MenuWidget *);
#else
#line 70
            openingRightTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab);
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
            openingRightTab->x = (u16) (openingRightTab->x - (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightStep));
#else
#line 71
            openingRightTab->x = (u16) (openingRightTab->x - (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep));
#endif
#if __SIZEOF_POINTER__ > 4
            openingFrames = (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pages) - 1;
#else
#line 72
            openingFrames = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages) - 1;
#endif
#if __SIZEOF_POINTER__ > 4
            (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pages) = openingFrames;
#else
#line 73
            (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages) = openingFrames;
#endif
            if (openingFrames <= 0) {
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *)), 1);
#else
#line 75
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker), 1);
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pakIcon, SlotSelectionWidget *)), 1);
#else
#line 76
                Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon), 1);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
                SmpFlicker_StartFlicker((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->title, void *)), 4);
#else
#line 77
                SmpFlicker_StartFlicker((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->title), 4);
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
                finish = (Shared_OptionsScreen *)GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *);
#else
#line 78
                finish = (Shared_OptionsScreen *)g_optionsShortcutScreen;
#endif
                finish->page = 4;
                finish->pages = 4;
            }
        case 3:
        default:
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            closingLeftTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftTab), MenuWidget *);
#else
#line 86
            closingLeftTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftTab);
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->leftStep));
#else
#line 87
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->leftStep));
#endif
#if __SIZEOF_POINTER__ > 4
            closingRightTab = GUEST_GET((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightTab), MenuWidget *);
#else
#line 88
            closingRightTab = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightTab);
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rightStep));
#else
#line 89
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rightStep));
#endif
#if __SIZEOF_POINTER__ > 4
            closingFrames = (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pages) - 1;
#else
#line 90
            closingFrames = (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages) - 1;
#endif
#if __SIZEOF_POINTER__ > 4
            (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pages) = closingFrames;
#else
#line 91
            (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages) = closingFrames;
#endif
            if (closingFrames <= 0) {
                g_playerViewRenderContext.pause = 0;
#if __SIZEOF_POINTER__ > 4
                (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->page) = 3;
#else
#line 94
                (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page) = 3;
#endif
                Pools_ResetActorPools(&g_playerViewRenderContext.object, 0);
                Player_InitializePlayerPool(&g_playerViewRenderContext, 0, 0);
                Scene_LoadLevelResources(&g_world, 0, 0);
                if (Cache_GetResourceActivityState() == 0) {
                    Cache_SetResourceActivityState(1U);
                }
                g_playerViewRenderContext.stage = 8;
                MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
                SmXlate_SwitchScreen((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->selection));
#else
#line 103
                SmXlate_SwitchScreen((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->selection));
#endif
                return 0;
            }
            break;
        case 4:
#if __SIZEOF_POINTER__ > 4
            timer = (Shared_OptionsScreen *)GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *);
#else
#line 108
            timer = (Shared_OptionsScreen *)g_optionsShortcutScreen;
#endif
            pages = timer->pages;
            lastPage = pages - 1;
            if (lastPage >= 0) {
                remainingPages = pages - (pages >= lastPage);
            } else {
                remainingPages = 0;
            }
            timer->pages = remainingPages;
#if __SIZEOF_POINTER__ > 4
            if (((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pages) <= 0) && (SmpFlicker_IsFlickerIdle((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->title, struct FlickerActivityView *))) != 0)) {
#else
#line 117
            if (((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pages) <= 0) && (SmpFlicker_IsFlickerIdle((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->title)) != 0)) {
#endif
#line 118
#if __SIZEOF_POINTER__ > 4
                SmpFlicker_RestoreFlickerValue((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->title, struct FlickerRestoreView *)));
#else
#line 118
                SmpFlicker_RestoreFlickerValue((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->title));
#endif
#line 119
#if __SIZEOF_POINTER__ > 4
                (((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->page) = 3;
#else
#line 119
                (((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page) = 3;
#endif
            }
            break;
        case 5:
            SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->marker, SlotSelectionWidget *)), 0);
#else
#line 124
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->marker), 0);
#endif
#line 125
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->pakIcon, SlotSelectionWidget *)), 0);
#else
#line 125
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->pakIcon), 0);
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->footer, SlotSelectionWidget *)), 1);
#else
#line 126
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->footer), 1);
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->rumbleIcon, SlotSelectionWidget *)), 1);
#else
#line 127
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->rumbleIcon), 1);
#endif
#line 128
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 0);
#else
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 0);
#endif
#else
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((GUEST_GET(((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->prompt, SlotSelectionWidget *)), 1);
#else
#line 128
            Widget_SetWidgetFlag08((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->prompt), 1);
#endif
#endif
#line 129
#if __SIZEOF_POINTER__ > 4
            finish = (Shared_OptionsScreen *)GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *);
#else
#line 129
            finish = (Shared_OptionsScreen *)g_optionsShortcutScreen;
#endif
            finish->page = 2;
            finish->pages = 4;
            break;
        }
#if __SIZEOF_POINTER__ > 4
        if ((((Shared_OptionsScreen *)(GUEST_GET(g_optionsShortcutScreen, Shared_OptionsScreen *)))->page) != 3) {
#else
#line 134
        if ((((Shared_OptionsScreen *)(g_optionsShortcutScreen))->page) != 3) {
#endif
            return 0;
        }
    }
    return 0;
}
