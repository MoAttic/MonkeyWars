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

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_trialCatalogueScreen;
#else
#line 63
extern GUEST_PTR_FIELD(void *) g_trialCatalogueScreen;
#define g_trialCatalogueScreen STORAGE_VIEW(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)
#endif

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
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->banner, MenuWidget *)->alpha = 90;
#else
#line 84
            g_trialCatalogueScreen->banner->alpha = 90;
#endif
#line 85
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(g_selectionMessageReply[0]);
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->banner, MenuWidget *)->alpha = 0xFF;
#else
#line 89
        g_trialCatalogueScreen->banner->alpha = 0xFF;
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 9;
#else
#line 90
        g_trialCatalogueScreen->state = 9;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state) {
#else
#line 92
    switch (g_trialCatalogueScreen->state) {
#endif
    case 1:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->left, struct NodeFrontendAnimateSlotSelectionMenu *)->x += (u16)GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->leftSpeed;
#else
#line 94
        g_trialCatalogueScreen->left->x += (u16)g_trialCatalogueScreen->leftSpeed;
#endif
#line 95
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->right, struct NodeFrontendAnimateSlotSelectionMenu *)->x -= (u16)GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->rightSpeed;
#else
#line 95
        g_trialCatalogueScreen->right->x -= (u16)g_trialCatalogueScreen->rightSpeed;
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer > 0) {
#else
#line 96
        if (--g_trialCatalogueScreen->timer > 0) {
#endif
            break;
        }
        SoundElement_PlayFlatSound(3705);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->button, SlotSelectionWidget *), 1);
#else
#line 100
        Widget_SetWidgetFlag08(g_trialCatalogueScreen->button, 1);
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
        SmpFlicker_StartFlicker(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->prompt, void *), 4);
#else
#line 101
        SmpFlicker_StartFlicker(g_trialCatalogueScreen->prompt, 4);
#endif
#line 102
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 4;
#else
#line 102
        g_trialCatalogueScreen->state = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer = 4;
#else
#line 103
        g_trialCatalogueScreen->timer = 4;
#endif
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->left, struct NodeFrontendAnimateSlotSelectionMenu *)->x -= (u16)GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->leftSpeed;
#else
#line 106
        g_trialCatalogueScreen->left->x -= (u16)g_trialCatalogueScreen->leftSpeed;
#endif
#line 107
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->right, struct NodeFrontendAnimateSlotSelectionMenu *)->x += (u16)GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->rightSpeed;
#else
#line 107
        g_trialCatalogueScreen->right->x += (u16)g_trialCatalogueScreen->rightSpeed;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer > 0) {
#else
#line 108
        if (--g_trialCatalogueScreen->timer > 0) {
#endif
            break;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 3;
#else
#line 111
        g_trialCatalogueScreen->state = 3;
#endif
        MarkMenuEventHandled();
        if (g_gameSettings.controllerMode == 4) {
            SmXlate_SwitchScreen(3);
        } else {
            SmXlate_SwitchScreen(7);
        }
        return 0;
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->requested == 0) {
#else
#line 120
        if (g_trialCatalogueScreen->requested == 0) {
#endif
            Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->requested = 1;
#else
#line 122
            g_trialCatalogueScreen->requested = 1;
#endif
        }
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer = RW_CLAMP(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer - 1, 0, GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer);
#else
#line 126
        g_trialCatalogueScreen->timer = RW_CLAMP(g_trialCatalogueScreen->timer - 1, 0, g_trialCatalogueScreen->timer);
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer <= 0 && SmpFlicker_IsFlickerIdle(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->prompt, void *)) != 0) {
#else
#line 127
        if (g_trialCatalogueScreen->timer <= 0 && SmpFlicker_IsFlickerIdle(g_trialCatalogueScreen->prompt) != 0) {
#endif
#line 128
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_RestoreFlickerValue(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->prompt, void *));
#else
#line 128
            SmpFlicker_RestoreFlickerValue(g_trialCatalogueScreen->prompt);
#endif
#line 129
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 3;
#else
#line 129
            g_trialCatalogueScreen->state = 3;
#endif
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->button, SlotSelectionWidget *), 0);
#else
#line 134
        Widget_SetWidgetFlag08(g_trialCatalogueScreen->button, 0);
#endif
#line 135
        switch (g_gameSettings.controllerMode) {
        case 1:
        case 3:
        case 4:
            Results_ShowTrialPreviewBanner();
        }
        Results_HideTrialCatalogueWidgets();
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 2;
#else
#line 142
        g_trialCatalogueScreen->state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->timer = 4;
#else
#line 143
        g_trialCatalogueScreen->timer = 4;
#endif
        break;
    case 8:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 3;
#else
#line 146
        g_trialCatalogueScreen->state = 3;
#endif
        Results_HideTrialCatalogueWidgets();
        Random_SetMenuChoiceResult(11);
        return 0;
    case 9:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state = 3;
#else
#line 151
        g_trialCatalogueScreen->state = 3;
#endif
        Results_LoadTrialCompletionFlags();
        break;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->state == 3) {
#else
#line 155
    if (g_trialCatalogueScreen->state == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
        clock = GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->clock + delta;
#else
#line 156
        clock = g_trialCatalogueScreen->clock + delta;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->clock = clock;
#else
#line 157
        g_trialCatalogueScreen->clock = clock;
#endif
        if (g_selectionMessageReply[0] == -1) {
#if RAGE_NATIVE_SETTINGS
            /* A gentle lift over the classic pulse that keeps the selected node above the resting map. */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->pulse, struct MenuMarker *)->alpha = (u32)(Math_Cosf(clock * 0.005f) * 65.0f + 185.0f);
#else
#line 161
            GUEST_GET(g_trialCatalogueScreen->pulse, struct MenuMarker *)->alpha = (u32)(Math_Cosf(clock * 0.005f) * 65.0f + 185.0f);
#endif
#else
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendAnimateResultsOptionsScreen *)->pulse, struct MenuMarker *)->alpha = (u32)(Math_Cosf(clock * 0.005f) * 100.0f + 150.0f);
#else
#line 163
            g_trialCatalogueScreen->pulse->alpha = (u32)(Math_Cosf(clock * 0.005f) * 100.0f + 150.0f);
#endif
#line 164
#endif
        }
    }
    return 0;
}
