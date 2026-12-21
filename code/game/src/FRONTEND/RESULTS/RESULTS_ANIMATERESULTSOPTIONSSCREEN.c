#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MEASUREDRECAT0V1.H"
#include "COMMON/MEASURED.H"
#include "COMMON/MEASUREDRECAT14V4.H"
#include "COMMON/MEASUREDRECAT14V2.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ARGB_COLOR.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SCREEN.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/GROUP.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/MTX.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/COLORENTRY.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/OBJRECAT18V1.H"
#include "COMMON/ALPARAM_S.H"
#include "COMMON/ALDELAY28.H"
#include "COMMON/OSPIHANDLE_S.H"
#include "COMMON/OSTASK_T.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/CTX.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/LABEL.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/OBJB.H"
#include "TYPES.H"
#include "FRONTEND/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.H"
#include "FRONTEND/RESULTS_FILLPROFILEWEAPONROWS.H"
#include "FRONTEND/RESULTS_LOADTRIALCOMPLETIONFLAGS.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

extern void *g_trialCatalogueScreen;

extern struct Shared_MenuReply g_selectionMessageReply;
#define g_selectionMessageReply STORAGE_VIEW(g_selectionMessageReply, s32 [])

extern void SmXlate_SwitchScreen(s32);


extern void SmpFlicker_StartFlicker(void *, s32);

extern void Tsmos_ActivateControllerState(void);

extern s32 SmpFlicker_IsFlickerIdle(void *);

extern void SmpFlicker_RestoreFlickerValue(void *);

s32 Results_AnimateResultsOptionsScreen(void *unused0, void *unused1, s32 delta) {
    s32 clock;

    if (g_selectionMessageReply[1] == 1) {
        g_selectionMessageReply[1] = 0;
        if (g_selectionMessageReply[0] != -1) {
            ((MenuWidget *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->banner))->alpha = 90;
#line 85
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(g_selectionMessageReply[0]);
            return 0;
        }
        ((MenuWidget *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->banner))->alpha = 0xFF;
#line 90
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 9;
    }
    switch (((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state) {
    case 1:
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->left))->x += (u16)((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->leftSpeed;
#line 95
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->right))->x -= (u16)((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->rightSpeed;
#line 96
        if (--((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer > 0) {
            break;
        }
        SoundElement_PlayFlatSound(3705);
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->button)), 1);
#line 101
        SmpFlicker_StartFlicker(((void *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->prompt)), 4);
#line 102
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 4;
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer = 4;
        break;
    case 2:
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->left))->x -= (u16)((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->leftSpeed;
#line 107
        ((struct NodeFrontendAnimateSlotSelectionMenu *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->right))->x += (u16)((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->rightSpeed;
#line 108
        if (--((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer > 0) {
            break;
        }
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 3;
        MarkMenuEventHandled();
        if (g_gameSettings.controllerMode == 4) {
            SmXlate_SwitchScreen(3);
        } else {
            SmXlate_SwitchScreen(7);
        }
        return 0;
    case 3:
        if (((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->requested == 0) {
            Tsmos_ActivateControllerState();
            ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->requested = 1;
        }
        break;
    case 4:
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer = RW_CLAMP(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer - 1, 0, ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer);
        if (((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer <= 0 && SmpFlicker_IsFlickerIdle(((void *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->prompt))) != 0) {
#line 128
            SmpFlicker_RestoreFlickerValue(((void *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->prompt)));
#line 129
            ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 3;
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->button)), 0);
#line 135
        switch (g_gameSettings.controllerMode) {
        case 1:
        case 3:
        case 4:
            Results_ShowTrialPreviewBanner();
        }
        Results_HideTrialCatalogueWidgets();
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 2;
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->timer = 4;
        break;
    case 8:
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 3;
        Results_HideTrialCatalogueWidgets();
        Random_SetMenuChoiceResult(11);
        return 0;
    case 9:
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state = 3;
        Results_LoadTrialCompletionFlags();
        break;
    }
    if (((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->state == 3) {
        clock = ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->clock + delta;
        ((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->clock = clock;
        if (g_selectionMessageReply[0] == -1) {
            /* A gentle lift over the classic pulse that keeps the selected node above the resting map. */
            ((struct MenuMarker *)(((struct ScreenFrontendAnimateResultsOptionsScreen *)(g_trialCatalogueScreen))->pulse))->alpha = (u32)(R_Cosf(clock * 0.005f) * 65.0f + 185.0f);
        }
    }
    return 0;
}
