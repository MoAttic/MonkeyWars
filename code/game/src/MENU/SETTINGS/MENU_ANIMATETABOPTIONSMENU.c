#include "include_asm.h"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "COMMON/REQUESTRECAT10.H"
#include "PORT/UI_OPTIONS.H"
extern int mwui_enhanced_menus(void);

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

extern void Menu_DrawPauseBayModel(void);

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

    if (((Shared_OptionsScreen *)(g_optionsShortcutScreen)) == 0) {
        return 0;
    }
    /* The page's frame callback draws only while its image shows: the live bay model is drawn every frame the page is up. */
    Menu_DrawPauseBayModel();
    if (g_selectionMessageStage <= 0) {
        if ((Frontend_GetMenuImageState(((Shared_OptionsScreen *)(g_optionsShortcutScreen))) != 1) && ((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->state) == 0)) {
            (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->state) = 1;
            Tsmos_ActivateControllerState();
            return 0;
        }
        cinemaState = ((Shared_MenuContext *)(g_cinemaSequenceState)) ? ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C : 0;
        if ((cinemaState == 1) && (Cinema_IsSequenceInWindow() == cinemaState)) {
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->prompt))), 0);
#line 45
            if (!mwui_enhanced_menus()) {
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->footer))), 0);
            }
#line 46
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rumbleIcon))), 0);
#line 47
            ((Shared_MenuContext *)(g_cinemaSequenceState))->state3C = 0;
        }
        if (UI_Options_TabSubmenuTransitionActive()) {
            s32 target;
            closingLeftTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftTab)));
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftStep));
            closingRightTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightTab)));
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightStep));
            if (UI_Options_StepTabSubmenuTransition(&target)) {
                UI_Options_TabOptionsFrame(target);
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(target);
            }
            return 0;
        }
        ready = &g_selectionMessageReply.ready;
        /* Range events also reach this page while another screen covers it. */
        if (*ready == 1 && Menu_GetPreviousScreenOwner(-1) == GAME_PAGE_TAB_OPTIONS &&
            GetMenuScreenOwner() == GAME_PAGE_TAB_OPTIONS) {
            s32 hasTabs;
            if (g_selectionMessageReply.value != -1 &&
                (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->page) != 3) {
                goto block_11;
            }
            hasTabs = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftTab))) != 0 &&
                      ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightTab))) != 0;
            *ready = 0;
            if (g_selectionMessageReply.value != -1) {
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pakIcon))), 0);
#line 54
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->header))), 0);
#line 55
                /* The pause rows and the TAB prompt stay hidden while an Options page covers this screen. */
                UI_Options_NoteTabSubmenuFocus(Menu_GetFocusedElementId());
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->prompt))), 0);
                if (UI_Options_BeginTabSubmenuTransition(g_selectionMessageReply.value, hasTabs)) {
                    if (((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker)) != 0) {
                        Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker))), 0);
                    }
                    SoundElement_PlayFlatSound(3704);
                    return 0;
                }
                UI_Options_TabOptionsFrame(g_selectionMessageReply.value);
                MarkMenuEventHandled();
                SmXlate_SwitchScreen(g_selectionMessageReply.value);
                return 0;
            }
            if (UI_Options_TakeTabSubmenuReturn(hasTabs)) {
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pakIcon))), 0);
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->header))), 1);
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->prompt))), 0);
                if (((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker)) != 0) {
                    Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker))), 0);
                }
                finish = (Shared_OptionsScreen *)((Shared_OptionsScreen *)(g_optionsShortcutScreen));
                UI_Options_TabOptionsFrame(-1);
                Menu_SetFocusedElement(UI_Options_TabSubmenuReturnFocus(tabRes(893)));
                finish->page = 1;
                finish->pages = 4;
                goto block_11;
            }
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pakIcon))), 1);
#line 60
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->header))), 1);
#line 61
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->prompt))), 0);
            UI_Options_TabOptionsFrame(-1);
            Menu_SetFocusedElement(UI_Options_TabSubmenuReturnFocus(tabRes(893)));
            goto block_11;
        }
block_11:
        transitionState = (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->page);
        switch (transitionState) {
        case 1:
            openingLeftTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftTab)));
#line 69
            openingLeftTab->x = (u16) (openingLeftTab->x + (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftStep));
            openingRightTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightTab)));
#line 71
            openingRightTab->x = (u16) (openingRightTab->x - (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightStep));
            openingFrames = (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pages) - 1;
            (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pages) = openingFrames;
            if (openingFrames <= 0) {
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker))), 1);
#line 76
                Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pakIcon))), 1);
#line 77
                SmpFlicker_StartFlicker((((void *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->title))), 4);
#line 78
                finish = (Shared_OptionsScreen *)((Shared_OptionsScreen *)(g_optionsShortcutScreen));
                finish->page = 4;
                finish->pages = 4;
            }
        case 3:
        default:
            break;
        case 2:
            closingLeftTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftTab)));
#line 87
            closingLeftTab->x = (u16) (closingLeftTab->x - (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->leftStep));
            closingRightTab = ((MenuWidget *)((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightTab)));
#line 89
            closingRightTab->x = (u16) (closingRightTab->x + (u16)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rightStep));
            closingFrames = (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pages) - 1;
            (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pages) = closingFrames;
            if (closingFrames <= 0) {
                g_playerViewRenderContext.pause = 0;
                (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->page) = 3;
                Pools_ResetActorPools(&g_playerViewRenderContext.object, 0);
                Player_InitializePlayerPool(&g_playerViewRenderContext, 0, 0);
                Scene_LoadLevelResources(&g_world, 0, 0);
                if (Cache_GetResourceActivityState() == 0) {
                    Cache_SetResourceActivityState(1U);
                }
                g_playerViewRenderContext.stage = 8;
                MarkMenuEventHandled();
                SmXlate_SwitchScreen((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->selection));
                return 0;
            }
            break;
        case 4:
            timer = (Shared_OptionsScreen *)((Shared_OptionsScreen *)(g_optionsShortcutScreen));
            pages = timer->pages;
            lastPage = pages - 1;
            if (lastPage >= 0) {
                remainingPages = pages - (pages >= lastPage);
            } else {
                remainingPages = 0;
            }
            timer->pages = remainingPages;
            if (((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pages) <= 0) && (SmpFlicker_IsFlickerIdle((((struct FlickerActivityView *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->title)))) != 0)) {
#line 118
                SmpFlicker_RestoreFlickerValue((((struct FlickerRestoreView *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->title))));
#line 119
                (((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->page) = 3;
            }
            break;
        case 5:
            SoundElement_PlayFlatSound(3704);
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->marker))), 0);
#line 125
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->pakIcon))), 0);
#line 126
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->footer))), 1);
#line 127
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->rumbleIcon))), 1);
#line 128
            Widget_SetWidgetFlag08((((SlotSelectionWidget *)(((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->prompt))), 0);
#line 129
            finish = (Shared_OptionsScreen *)((Shared_OptionsScreen *)(g_optionsShortcutScreen));
            finish->page = 2;
            finish->pages = 4;
            break;
        }
        if ((((Shared_OptionsScreen *)(((Shared_OptionsScreen *)(g_optionsShortcutScreen))))->page) != 3) {
            return 0;
        }
    }
    return 0;
}
