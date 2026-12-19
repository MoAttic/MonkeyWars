#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SCREEN.H"
#include "FRONTEND/MENUTRANSITIONSIGNAL.H"
#include "COMMON/CONTROL.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SELF.H"
#include "stddef.h"
#include "COMMON/LEVEL_GOAL.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/RESULTS_SETUP_TEXT.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "FRONTEND/RESULTS_SCREEN_TEXT.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "DATA/SCENARIO_SETUP/SCENARIOSETUPSCREEN.H"
#include "FRONTEND/PREVIEW_MODEL_IMAGE.H"
#include "SCENARIOSETUPSCREEN/SCENARIOSETUPSCREEN.H"
#include "PORT/NATIVE_OPTIONS.H"

void ScenarioSetup_SetCupCategory(s32);

/* 80423280_11.CPP */
#if !defined(VERSION_DE)
/* Advances the menu transition state and updates its visual effects. */

/* The values ScenarioSetup_UpdateSetupTransition loads by address:
 * 0x800E1AF4 = 0.0033333334 (float, k_setupPulsePhaseScale in this cartridge's tables)
 * 0x800E1AF8 = 100.0 (float, k_setupPulseAlphaAmplitude in this cartridge's tables)
 * 0x800E1AFC = 150.0 (float, unnamed in this cartridge's tables)
 * 0x800E1B00 = 2147483600.0 (float, k_setupPulseFloatToIntLimit in this cartridge's tables)
 * 0x800E1B04 = 0.0033333334 (float, k_setupPulsePhaseScale_de in this cartridge's tables)
 * 0x800E1B08 = 100.0 (float, k_setupPulseAlphaAmplitude_de in this cartridge's tables)
 * 0x800E1B0C = 150.0 (float, unnamed in this cartridge's tables)
 * 0x800E1B10 = 2147483600.0 (float, k_setupPulseFloatToIntLimit_de in this cartridge's tables)
 */

void Tsmos_ActivateControllerState(void);



void SmpFlicker_StartFlicker(void *, int);

void SmXlate_SwitchScreen(s32);



/* Resource ids of this screen are numbered per version (relative to us): eu-x 4. */
static inline s32 setupRes(s32 id) {
#if defined(VERSION_EU_X)
    return id + 4;
#else
    return id;
#endif
}

s32 ScenarioSetup_UpdateSetupTransition(void *root, s32 unusedEventId, s32 phaseStep) {
    ListScreenScreen *countdown;
    f32 pulseAlpha;
    s32 updatedPulsePhase;
    s32 catalogueAlpha;
    s32 transitionStateOrAlpha;
    s32 exitCountdown;
    s32 entryCountdown;
    s32 previousCountdown;
    s32 enabled;
    s32 clampedCountdown;
    ListScreenItem *closeLeft;
    ListScreenItem *closeRight;
    ListScreenItem *openLeft;
    ListScreenItem *openRight;
    void *flagWidget;
    ListScreenItem *pulseWidget;
    void *visibilityWidget;

    if (g_selectionMessageReply.ready == 1) {
        g_selectionMessageReply.ready = 0;
        if (g_selectionMessageReply.value != -1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30C, MenuWidget *)->alpha = 90;
#else
#line 91
            g_setupScreen->widget30C->alpha = 90;
#endif
#line 92
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(g_selectionMessageReply.value);
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30C, MenuWidget *)->alpha = 0xFF;
#else
#line 96
        g_setupScreen->widget30C->alpha = 0xFF;
#endif
#line 97
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 9;
#else
#line 97
        g_setupScreen->screenState = 9;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 98
        if (g_setupScreen->selection == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, SlotSelectionWidget *), 1);
#else
#line 99
            Widget_SetWidgetFlag08(g_setupScreen->widget30B, 1);
#endif
#line 100
#if __SIZEOF_POINTER__ > 4
            flagWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, void *);
#else
#line 100
            flagWidget = g_setupScreen->widget35D;
#endif
#line 101
        } else {
#if __SIZEOF_POINTER__ > 4
            flagWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30D, void *);
#else
#line 102
            flagWidget = g_setupScreen->widget30D;
#endif
#line 103
        }
        Widget_SetWidgetFlag08(flagWidget, 1);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->label, SlotSelectionWidget *), 1);
#else
#line 105
        Widget_SetWidgetFlag08(g_setupScreen->label, 1);
#endif
#line 106
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget310, SlotSelectionWidget *), 1);
#else
#line 106
        Widget_SetWidgetFlag08(g_setupScreen->widget310, 1);
#endif
#line 107
        goto block_7;
    }
block_7:
#if __SIZEOF_POINTER__ > 4
    transitionStateOrAlpha = GUEST_GET(g_setupScreen, SetupScreen *)->screenState;
#else
#line 110
    transitionStateOrAlpha = g_setupScreen->screenState;
#endif
    switch (transitionStateOrAlpha) {
    case 1:
#if __SIZEOF_POINTER__ > 4
        openLeft = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->left, ListScreenItem *);
#else
#line 113
        openLeft = g_setupScreen->left;
#endif
#line 114
#if __SIZEOF_POINTER__ > 4
        openLeft->x = (u16) (openLeft->x + (u16)GUEST_GET(g_setupScreen, SetupScreen *)->leftCount);
#else
#line 114
        openLeft->x = (u16) (openLeft->x + (u16)g_setupScreen->leftCount);
#endif
#if __SIZEOF_POINTER__ > 4
        openRight = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->right, ListScreenItem *);
#else
#line 115
        openRight = g_setupScreen->right;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
        openRight->x = (u16) (openRight->x - (u16)GUEST_GET(g_setupScreen, SetupScreen *)->rightCount);
#else
#line 116
        openRight->x = (u16) (openRight->x - (u16)g_setupScreen->rightCount);
#endif
#if __SIZEOF_POINTER__ > 4
        exitCountdown = GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown - 1;
#else
#line 117
        exitCountdown = g_setupScreen->stateCountdown - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = exitCountdown;
#else
#line 118
        g_setupScreen->stateCountdown = exitCountdown;
#endif
        if (exitCountdown <= 0) {
            SoundElement_PlayFlatSound(3705);
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget301, SlotSelectionWidget *), 1);
#else
#line 121
            Widget_SetWidgetFlag08(g_setupScreen->widget301, 1);
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_StartFlicker(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4, void *), 4);
#else
#line 122
            SmpFlicker_StartFlicker(g_setupScreen->text3E4, 4);
#endif
#line 123
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 4;
#else
#line 123
            g_setupScreen->screenState = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 124
            g_setupScreen->stateCountdown = 4;
#endif
        }
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        closeLeft = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->left, ListScreenItem *);
#else
#line 128
        closeLeft = g_setupScreen->left;
#endif
#line 129
#if __SIZEOF_POINTER__ > 4
        closeLeft->x = (u16) (closeLeft->x - (u16)GUEST_GET(g_setupScreen, SetupScreen *)->leftCount);
#else
#line 129
        closeLeft->x = (u16) (closeLeft->x - (u16)g_setupScreen->leftCount);
#endif
#if __SIZEOF_POINTER__ > 4
        closeRight = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->right, ListScreenItem *);
#else
#line 130
        closeRight = g_setupScreen->right;
#endif
#line 131
#if __SIZEOF_POINTER__ > 4
        closeRight->x = (u16) (closeRight->x + (u16)GUEST_GET(g_setupScreen, SetupScreen *)->rightCount);
#else
#line 131
        closeRight->x = (u16) (closeRight->x + (u16)g_setupScreen->rightCount);
#endif
#if __SIZEOF_POINTER__ > 4
        entryCountdown = GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown - 1;
#else
#line 132
        entryCountdown = g_setupScreen->stateCountdown - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = entryCountdown;
#else
#line 133
        g_setupScreen->stateCountdown = entryCountdown;
#endif
        if (entryCountdown <= 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3;
#else
#line 135
            g_setupScreen->screenState = 3;
#endif
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(8);
            return 0;
        }
        break;
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->controllerActivated == 0) {
#else
#line 142
        if (g_setupScreen->controllerActivated == 0) {
#endif
            Tsmos_ActivateControllerState();
            enabled = 0;
#if __SIZEOF_POINTER__ > 4
            visibilityWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget300, void *);
#else
#line 145
            visibilityWidget = g_setupScreen->widget300;
#endif
#line 146
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->controllerActivated = 1;
#else
#line 146
            g_setupScreen->controllerActivated = 1;
#endif
            Widget_SetWidgetFlag08(visibilityWidget, enabled);
        }
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        countdown = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 151
        countdown = g_setupScreen;
#endif
        previousCountdown = countdown->countdown;
        clampedCountdown = previousCountdown - 1 < 0 ? 0 : previousCountdown - 1 > previousCountdown ? previousCountdown : previousCountdown - 1;
        countdown->countdown = clampedCountdown;

#if __SIZEOF_POINTER__ > 4
        if ((((ListScreenScreen *) GUEST_GET(g_setupScreen, SetupScreen *))->countdown <= 0) && (SmpFlicker_IsFlickerIdle(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4, struct FlickerActivityView *)) != 0)) {
#else
#line 156
        if ((((ListScreenScreen *) g_setupScreen)->countdown <= 0) && (SmpFlicker_IsFlickerIdle(g_setupScreen->text3E4) != 0)) {
#endif
#line 157
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_RestoreFlickerValue(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4, struct FlickerRestoreView *));
#else
#line 157
            SmpFlicker_RestoreFlickerValue(g_setupScreen->text3E4);
#endif
#line 158
            ScenarioSetup_SetCatalogueAlpha(10);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 9;
#else
#line 159
            g_setupScreen->screenState = 9;
#endif
        }
        break;
    case 5:
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget300, SlotSelectionWidget *), 1);
#else
#line 163
        Widget_SetWidgetFlag08(g_setupScreen->widget300, 1);
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget301, SlotSelectionWidget *), 0);
#else
#line 164
        Widget_SetWidgetFlag08(g_setupScreen->widget301, 0);
#endif
#line 165
        ScenarioSetup_ResetSelectionIndicators();
        ScenarioSetup_SetCatalogueAlpha(0);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 2;
#else
#line 167
        g_setupScreen->screenState = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 168
        g_setupScreen->stateCountdown = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, SlotSelectionWidget *), 0);
#else
#line 169
        Widget_SetWidgetFlag08(g_setupScreen->widget35D, 0);
#endif
#line 170
        SoundElement_PlayFlatSound(3704);
        break;
    case 8:
        transitionStateOrAlpha = ((ListScreenItem *)Node_FindWidgetByResourceId(root, setupRes(790)))->alpha;
        catalogueAlpha = transitionStateOrAlpha >> 1;
        ScenarioSetup_SetCatalogueAlpha(catalogueAlpha);
        if (catalogueAlpha < 10) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3;
#else
#line 177
            g_setupScreen->screenState = 3;
#endif
            Random_SetMenuChoiceResult(11);
            return 0;
        }
        break;
    case 9:
        catalogueAlpha = ((ListScreenItem *)Node_FindWidgetByResourceId(root, setupRes(790)))->alpha;
        catalogueAlpha = (catalogueAlpha + 1) * 2;
        if (catalogueAlpha >= 66) {
            catalogueAlpha = 65;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3;
#else
#line 187
            g_setupScreen->screenState = 3;
#endif
        }
        ScenarioSetup_SetCatalogueAlpha(catalogueAlpha);
        enabled = 1;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 191
        if (g_setupScreen->selection == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            visibilityWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, void *);
#else
#line 192
            visibilityWidget = g_setupScreen->widget35D;
#endif
#line 193
            Widget_SetWidgetFlag08(visibilityWidget, enabled);
        }
        break;
    default:
        break;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->screenState == 3) {
#else
#line 199
    if (g_setupScreen->screenState == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
            updatedPulsePhase = GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase + phaseStep;
#else
#line 200
            updatedPulsePhase = g_setupScreen->pulsePhase + phaseStep;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase = updatedPulsePhase;
#else
#line 201
            g_setupScreen->pulsePhase = updatedPulsePhase;
#endif
            if (g_selectionMessageReply.value == -1) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 203
                if (g_setupScreen->selection == 0) {
#endif
                    pulseAlpha = (Math_Cosf((f32) updatedPulsePhase * 0.0033333334f) * 100.0f) + 150.0f;
#if __SIZEOF_POINTER__ > 4
                    pulseWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, ListScreenItem *);
#else
#line 205
                    pulseWidget = g_setupScreen->widget35D;
#endif
#line 206
                    pulseWidget->alpha = (u8) (u32) pulseAlpha;
                } else {
                    pulseAlpha = (Math_Cosf((f32) updatedPulsePhase * 0.0033333334f) * 100.0f) + 150.0f;
#if __SIZEOF_POINTER__ > 4
                    pulseWidget = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->item, ListScreenItem *);
#else
#line 209
                    pulseWidget = g_setupScreen->item;
#endif
#line 210
                    pulseWidget->alpha = (u8) (u32) pulseAlpha;
                }
            }
        }
        return 0;
}
#endif

#if defined(VERSION_US)
char s_ScenariosetupscreenRAXINTText[12] =
    "\000\000\000\000\023RAX_INT";
#endif

#if defined(VERSION_EU)
unsigned int k_ScenariosetupscreenEncodedWordsBlock1[3] = {
    0x00BA00C9, 0x00BB00C2, 0x00BC00BF,
};
#endif

/* 80408AC4_2.CPP */
#if defined(VERSION_DE)
s32 ScenarioSetup_UpdateSetupTransitionDe(void *root, s32 unused, s32 delta) {
    MenuWidget *item;
    f32 alpha;
    s32 fade;
    s32 count, previous, level;
    SetupScreen *countdown;
    if (g_selectionMessageReply.ready == 1) {
        g_selectionMessageReply.ready = 0;
        if (g_selectionMessageReply.value != -1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->widget30C->alpha = 90;
#else
#line 240
            g_setupScreen->widget30C->alpha = 90;
#endif
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(g_selectionMessageReply.value);
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->widget30C->alpha = 0xFF;
#else
#line 245
        g_setupScreen->widget30C->alpha = 0xFF;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 9;
#else
#line 246
        g_setupScreen->screenState = 9;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 247
        if (g_setupScreen->selection == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, 1);
#else
#line 248
            Widget_SetWidgetFlag08(g_setupScreen->widget30B, 1);
#endif
#if __SIZEOF_POINTER__ > 4
            item = GUEST_GET(g_setupScreen, SetupScreen *)->widget35D;
#else
#line 249
            item = g_setupScreen->widget35D;
#endif
#if __SIZEOF_POINTER__ > 4
        } else item = GUEST_GET(g_setupScreen, SetupScreen *)->widget30D;
#else
#line 250
        } else item = g_setupScreen->widget30D;
#endif
        Widget_SetWidgetFlag08(item, 1);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->label, 1);
#else
#line 252
        Widget_SetWidgetFlag08(g_setupScreen->label, 1);
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget310, 1);
#else
#line 253
        Widget_SetWidgetFlag08(g_setupScreen->widget310, 1);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_setupScreen, SetupScreen *)->screenState) {
#else
#line 255
    switch (g_setupScreen->screenState) {
#endif
    case 1:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->left->x += (u16)GUEST_GET(g_setupScreen, SetupScreen *)->leftCount;
#else
#line 257
        g_setupScreen->left->x += (u16)g_setupScreen->leftCount;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->right->x -= (u16)GUEST_GET(g_setupScreen, SetupScreen *)->rightCount;
#else
#line 258
        g_setupScreen->right->x -= (u16)g_setupScreen->rightCount;
#endif
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown <= 0) {
#else
#line 259
        if (--g_setupScreen->stateCountdown <= 0) {
#endif
            SoundElement_PlayFlatSound(3705);
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget301, 1);
#else
#line 261
            Widget_SetWidgetFlag08(g_setupScreen->widget301, 1);
#endif
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_StartFlicker(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4, 4);
#else
#line 262
            SmpFlicker_StartFlicker(g_setupScreen->text3E4, 4);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 4;
#else
#line 263
            g_setupScreen->screenState = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 264
            g_setupScreen->stateCountdown = 4;
#endif
        }
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->left->x -= (u16)GUEST_GET(g_setupScreen, SetupScreen *)->leftCount;
#else
#line 268
        g_setupScreen->left->x -= (u16)g_setupScreen->leftCount;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->right->x += (u16)GUEST_GET(g_setupScreen, SetupScreen *)->rightCount;
#else
#line 269
        g_setupScreen->right->x += (u16)g_setupScreen->rightCount;
#endif
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown <= 0) {
#else
#line 270
        if (--g_setupScreen->stateCountdown <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3;
#else
#line 271
            g_setupScreen->screenState = 3;
#endif
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(8);
            return 0;
        }
        break;
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->controllerActivated == 0) {
#else
#line 278
        if (g_setupScreen->controllerActivated == 0) {
#endif
            Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->controllerActivated = 1;
#else
#line 280
            g_setupScreen->controllerActivated = 1;
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget300, 0);
#else
#line 281
            Widget_SetWidgetFlag08(g_setupScreen->widget300, 0);
#endif
        }
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        countdown = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 285
        countdown = g_setupScreen;
#endif
        previous = countdown->stateCountdown;
        count = previous - 1 < 0 ? 0 : previous - 1 > previous ? previous : previous - 1;
        countdown->stateCountdown = count;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown <= 0 && SmpFlicker_IsFlickerIdle(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4)) {
#else
#line 289
        if (g_setupScreen->stateCountdown <= 0 && SmpFlicker_IsFlickerIdle(g_setupScreen->text3E4)) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_RestoreFlickerValue(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4);
#else
#line 290
            SmpFlicker_RestoreFlickerValue(g_setupScreen->text3E4);
#endif
            ScenarioSetup_SetCatalogueAlpha(10);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 9;
#else
#line 292
            g_setupScreen->screenState = 9;
#endif
        }
        break;
    case 5:
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget300, 1);
#else
#line 296
        Widget_SetWidgetFlag08(g_setupScreen->widget300, 1);
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget301, 0);
#else
#line 297
        Widget_SetWidgetFlag08(g_setupScreen->widget301, 0);
#endif
        ScenarioSetup_ResetSelectionIndicators();
        ScenarioSetup_SetCatalogueAlpha(0);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 2;
#else
#line 300
        g_setupScreen->screenState = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 301
        g_setupScreen->stateCountdown = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, 0);
#else
#line 302
        Widget_SetWidgetFlag08(g_setupScreen->widget35D, 0);
#endif
        SoundElement_PlayFlatSound(3704);
        break;
    case 6: case 7: break;
    case 8:
        level = Node_FindWidgetByResourceId(root, 786)->alpha;
        fade = level >> 1;
        ScenarioSetup_SetCatalogueAlpha(fade);
        if (fade < 10) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3;
#else
#line 311
            g_setupScreen->screenState = 3;
#endif
            Random_SetMenuChoiceResult(11);
            return 0;
        }
        break;
    case 9:
        fade = Node_FindWidgetByResourceId(root, 786)->alpha;
        fade = (fade + 1) * 2;
#if __SIZEOF_POINTER__ > 4
        if (fade > 65) { fade = 65; GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 3; }
#else
#line 319
        if (fade > 65) { fade = 65; g_setupScreen->screenState = 3; }
#endif
        ScenarioSetup_SetCatalogueAlpha(fade);
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) Widget_SetWidgetFlag08(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, 1);
#else
#line 321
        if (g_setupScreen->selection == 0) Widget_SetWidgetFlag08(g_setupScreen->widget35D, 1);
#endif
        break;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->screenState == 3) {
#else
#line 324
    if (g_setupScreen->screenState == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase += delta;
#else
#line 325
        g_setupScreen->pulsePhase += delta;
#endif
        if (g_selectionMessageReply.value == -1) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 327
            if (g_setupScreen->selection == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                alpha = Math_Cosf((f32)GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase * 0.0033333334f) * 100.0f + 150.0f;
#else
#line 328
                alpha = Math_Cosf((f32)g_setupScreen->pulsePhase * 0.0033333334f) * 100.0f + 150.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                item = GUEST_GET(g_setupScreen, SetupScreen *)->widget35D;
#else
#line 329
                item = g_setupScreen->widget35D;
#endif
                item->alpha = (u32)alpha;
            } else {
#if __SIZEOF_POINTER__ > 4
                alpha = Math_Cosf((f32)GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase * 0.0033333334f) * 100.0f + 150.0f;
#else
#line 332
                alpha = Math_Cosf((f32)g_setupScreen->pulsePhase * 0.0033333334f) * 100.0f + 150.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                item = GUEST_GET(g_setupScreen, SetupScreen *)->item;
#else
#line 333
                item = g_setupScreen->item;
#endif
                item->alpha = (u32)alpha;
            }
        }
    }
    return 0;
}
#endif

#if defined(VERSION_DE)
unsigned int k_ScenariosetupscreenEncodedWords[3] = {
    0x25642525, 0x00000000, 0x3E99999A,
};
#endif

/* 80423280_50.CPP */
typedef struct ArenaCatalogueEntry {
    s32 key;
    s32 other;
    s32 reserved;
    s32 value;
} ArenaCatalogueEntry;
extern ArenaCatalogueEntry g_scenarioCatalogueWidgetPairs[];

/* Sets the alpha of every catalogue icon on the screen g_setupScreen: for categories 0 to 3 (tables
   g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls, g_cupCategoryOneArenaControls and g_cupCategoryZeroArenaControls) it walks the count ScenarioSetup_GetCategoryEntryCount gives for the
   category's list ScenarioSetup_CategoryToList and, for the first of the forty 16-byte icon records g_scenarioCatalogueWidgetPairs
   whose key matches the entry, sets the alpha of the item its key names (and of the item its second
   word names unless that is -1) and shows them through Widget_SetWidgetFlag08_EquipActivateequipmentpanel while the alpha is at least
   12. */

/* Refreshes the selection on the screen g_setupScreen: for category 0 to 3 at 0x434 it takes the item
   the selection at 0x438 names in the 4-byte table g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls, g_cupCategoryOneArenaControls or
   g_cupCategoryZeroArenaControls from the window into 0x43C, copies the selection's name into the text at 0x3F4 (the
   default label for selection 0, otherwise the resource name Scene_CopyLevelName reads from
   g_world_AchieveUpdateresultsscreen for the entry ScenarioSetup_ResolveArenaFromSelection finds in the category's list ScenarioSetup_CategoryToList), points the
   label at 0x3EC to that text and calls Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut. */

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);

extern char *XPlus_UppercaseString(char *);

extern char *XPlus_CopyString(char *, char *);

/* Resets the selection screen: maps the menu mode at 0x434 to a category (0 to 2, 1 to 3, 2 to 1,
   otherwise 0), builds the category list through ScenarioSetup_ResolveArenaFromSelection, hides the forty controls of the
   table g_scenarioCatalogueWidgetPairs (and each entry's optional second control), refreshes the list, hides five fixed
   widgets and restores the selection, starting from the first entry when nothing was selected. */

extern s32 ScenarioSetup_StartRandomCupStage(void);

static inline int map_category(int mode) {
    int category;

    switch (mode) {
        case 3:
            category = 0;
            break;
        case 2:
            category = 1;
            break;
        case 1:
            category = 3;
            break;
        case 0:
            category = 2;
            break;
        default:
            return 0;
    }
    return category;
}

void ScenarioSetup_SetCatalogueAlpha(s32 alpha) {
    MenuWidget *item;
    s32 *table;
    s32 visible;
    s32 category;
    s32 count;
    s32 list;
    s32 found;
    s32 i;
    s32 j;

    visible = alpha >= 12;
    for (category = 0; category < 4; category++) {
        switch (category) {
        case 3:
            table = g_cupCategoryZeroArenaControls;
            list = 3;
            break;
        case 2:
            table = g_cupCategoryOneArenaControls;
            list = 2;
            break;
        case 0:
            table = g_cupCategoryTwoArenaControls;
            list = 0;
            break;
        case 1:
            table = g_cupCategoryThreeArenaControls;
            list = 1;
            break;
        default:
            return;
        }
        do {
            count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(list));
            for (i = 0; i < count; i++) {
                found = 0;
                j = 0;
            scan:
                if (table[i] == g_scenarioCatalogueWidgetPairs[j].key) {
#if __SIZEOF_POINTER__ > 4
                    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void *), (u16)g_scenarioCatalogueWidgetPairs[j].key);
#else
#line 450
                    item = Node_FindWidgetByResourceId(g_setupScreen->window, (u16)g_scenarioCatalogueWidgetPairs[j].key);
#endif
#line 451
                    Widget_SetWidgetFlag08(item, visible);
                    item->alpha = alpha;
                    if (g_scenarioCatalogueWidgetPairs[j].other != -1) {
#if __SIZEOF_POINTER__ > 4
                        item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void *), (u16)g_scenarioCatalogueWidgetPairs[j].other);
#else
#line 454
                        item = Node_FindWidgetByResourceId(g_setupScreen->window, (u16)g_scenarioCatalogueWidgetPairs[j].other);
#endif
#line 455
                        Widget_SetWidgetFlag08(item, visible);
                        item->alpha = alpha;
                    }
                    found = 1;
                }
                j++;
                if (j < 40 && found == 0) {
                    goto scan;
                }
            }
        } while (0);
    }
}

void ScenarioSetup_RefreshSelectedArenaLabel(void) {
    s32 *table;
    char buffer[64];
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_setupScreen, SetupScreen *)->category) {
#else
#line 472
    switch (g_setupScreen->category) {
#endif
    case 3:
        table = g_cupCategoryZeroArenaControls;
        break;
    case 2:
        table = g_cupCategoryOneArenaControls;
        break;
    case 1:
        table = g_cupCategoryThreeArenaControls;
        break;
    case 0:
        table = g_cupCategoryTwoArenaControls;
        break;
    default:
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->item, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void *), (u16)table[GUEST_GET(g_setupScreen, SetupScreen *)->selection]));
#else
#line 488
    g_setupScreen->item = Node_FindWidgetByResourceId(g_setupScreen->window, (u16)table[g_setupScreen->selection]);
#endif
#line 489
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 489
    if (g_setupScreen->selection == 0) {
#endif
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_setupScreen, SetupScreen *)->text, GUEST_GET(g_matchOptionLabelSlots[0], char *));
#else
#line 491
        XPlus_CopyString(g_setupScreen->text, g_matchOptionLabelSlots[0]);
#endif
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_setupScreen, SetupScreen *)->text, GUEST_GET(g_scenarioSetupLocalizedTitles[g_languageIndex], char *));
#else
#line 493
        XPlus_CopyString(g_setupScreen->text, g_scenarioSetupLocalizedTitles[g_languageIndex]);
#endif
#endif
    } else {
        Scene_CopyLevelName(&g_world,
#if __SIZEOF_POINTER__ > 4
                      ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(GUEST_GET(g_setupScreen, SetupScreen *)->category), GUEST_GET(g_setupScreen, SetupScreen *)->selection),
#else
#line 497
                      ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(g_setupScreen->category), g_setupScreen->selection),
#endif
                      buffer, 63);
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_setupScreen, SetupScreen *)->text, XPlus_UppercaseString(buffer));
#else
#line 499
        XPlus_CopyString(g_setupScreen->text, XPlus_UppercaseString(buffer));
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->label, struct Label *)->text, GUEST_GET(g_setupScreen, SetupScreen *)->text);
#else
#line 501
    g_setupScreen->label->text = g_setupScreen->text;
#endif
#line 502
    Cinema_ReleaseSequenceContext();
}

void ScenarioSetup_StartSelectedScenario(void) {
    int category;
    int list;
    int i;

#if __SIZEOF_POINTER__ > 4
    category = map_category(GUEST_GET(g_setupScreen, SetupScreen *)->category);
#else
#line 510
    category = map_category(g_setupScreen->category);
#endif
#if __SIZEOF_POINTER__ > 4
    list = ScenarioSetup_ResolveArenaFromSelection(category, GUEST_GET(g_setupScreen, SetupScreen *)->selection);
#else
#line 511
    list = ScenarioSetup_ResolveArenaFromSelection(category, g_setupScreen->selection);
#endif
    for (i = 0; i < 40; i++) {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void *), (u16)g_scenarioCatalogueWidgetPairs[i].key), 0);
#else
#line 513
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_setupScreen->window, (u16)g_scenarioCatalogueWidgetPairs[i].key), 0);
#endif
#line 514
        if (g_scenarioCatalogueWidgetPairs[i].other != -1) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void *), (unsigned short)g_scenarioCatalogueWidgetPairs[i].other), 0);
#else
#line 515
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_setupScreen->window, (unsigned short)g_scenarioCatalogueWidgetPairs[i].other), 0);
#endif
#line 516
        }
    }
    Random_SetSelectedStage(category, list);
    Random_SetMenuChoiceResult(21);
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)GUEST_GET(g_setupScreen, SetupScreen *))->widgetC, SlotSelectionWidget *), 0);
#else
#line 520
    Widget_SetWidgetFlag08(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)g_setupScreen)->widgetC, 0);
#endif
#line 521
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)GUEST_GET(g_setupScreen, SetupScreen *))->widgetE, SlotSelectionWidget *), 0);
#else
#line 521
    Widget_SetWidgetFlag08(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)g_setupScreen)->widgetE, 0);
#endif
#line 522
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)GUEST_GET(g_setupScreen, SetupScreen *))->widgetD, SlotSelectionWidget *), 0);
#else
#line 522
    Widget_SetWidgetFlag08(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)g_setupScreen)->widgetD, 0);
#endif
#line 523
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->label, SlotSelectionWidget *), 0);
#else
#line 523
    Widget_SetWidgetFlag08(g_setupScreen->label, 0);
#endif
#line 524
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)GUEST_GET(g_setupScreen, SetupScreen *))->widgetB, SlotSelectionWidget *), 0);
#else
#line 524
    Widget_SetWidgetFlag08(((struct ScreenScenarioSetupRefreshSelectedArenaLabel *)g_setupScreen)->widgetB, 0);
#endif
#line 525
    ScenarioSetup_ClearFlagBits();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 526
    if (g_setupScreen->selection == 0) {
#endif
        ScenarioSetup_SetCupCategory(category);
        ScenarioSetup_SetCupStageCount(0);
        ScenarioSetup_StartRandomCupStage();
    } else {
        ScenarioSetup_SetCupCategory(-1);
#if __SIZEOF_POINTER__ > 4
        ScenarioSetup_SetCupStageCount(GUEST_GET(g_setupScreen, SetupScreen *)->selection);
#else
#line 532
        ScenarioSetup_SetCupStageCount(g_setupScreen->selection);
#endif
    }
}

/* 80423280_51.CPP */
/* Starts the next stage of the current cup g_scenarioCupProgress unless ScenarioSetup_IsCupComplete reports the cup over:
   draws random stage numbers below the cup's size (5, 7, 17 or 11 stages) until one not yet marked
   in the played set at g_scenarioCupPlayedBits turns up (giving up after 15000 draws), marks it, counts the stage in
   g_scenarioCupStageCount, maps it through the cup's stage table to an arena id, finds that id among the 40
   arena entries at g_scenarioCatalogueWidgetPairs and starts the cup with the entry's value through Random_SetSelectedStage.
   Returns 1 when a stage was started, else 0. */


extern s32 Defs_TestBit(void *bitArray, s32 index);

extern void Defs_SetBitValue(void *, s32, s32);

static inline s32 cup_stages(s32 cup) {
    switch (cup) {
    case 0:
        return 5;
    case 1:
        return 7;
    case 3:
        return 11;
    case 2:
        return 17;
    }
    return 0;
}

static inline s32 stage_arena(s32 cup, s32 stage) {
    s32 *table;
    s32 id;
    s32 value;
    s32 found;
    s32 i;

    value = 0;
    if (stage == 0) {
        stage = 1;
    }
    switch (cup) {
    case 0:
        table = g_cupCategoryZeroArenaControls;
        break;
    case 1:
        table = g_cupCategoryOneArenaControls;
        break;
    case 3:
        table = g_cupCategoryThreeArenaControls;
        break;
    case 2:
        table = g_cupCategoryTwoArenaControls;
        break;
    default:
        return 0;
    }
    id = table[stage];
    found = 0;
    i = 0;
    do {
        if (id == g_scenarioCatalogueWidgetPairs[i].key) {
            found = 1;
            value = g_scenarioCatalogueWidgetPairs[i].value;
        }
        i++;
    } while (i < 40 && !found);
    return value;
}

s32 ScenarioSetup_StartRandomCupStage(void) {
    s32 started;
    s32 found;
    s32 stage;
    s32 draws;
    s32 size;

    started = 0;
    if (ScenarioSetup_IsCupComplete() == 0) {
        started = 1;
        stage = 0;
        draws = 0;
        found = 0;
        size = cup_stages(g_scenarioCupProgress.index) - 1;
        while (!found) {
            stage = Graphu64_NextRandom() % size + 1;
            if (Defs_TestBit(g_scenarioCupProgress.played, stage) == 0) {
                found = 1;
                Defs_SetBitValue(g_scenarioCupProgress.played, stage, found);
            }
            draws++;
            if (draws >= 15001) {
                found = 1;
            }
        }
        g_scenarioCupProgress.stages++;
        Random_SetSelectedStage(g_scenarioCupProgress.index, stage_arena(g_scenarioCupProgress.index, stage));
    }
    return started;
}

/* Returns whether g_scenarioCupProgress holds anything other than -1; ScenarioSetup_SetCupCategory stores it. */

s32 ScenarioSetup_IsCupSelected(void) {
    return g_scenarioCupProgress.index != -1;
}

s32 ScenarioSetup_IsCupComplete(void) {
    s32 complete = 1;
    if (g_scenarioCupProgress.index >= 0) {
        complete = cup_stages(g_scenarioCupProgress.index);
        complete = (g_scenarioCupProgress.stages + 1) == complete;
    }
    return complete;
}

/* 80423280_52.CPP */

/* Stores its argument in g_scenarioCupStageCount. */


/* Refreshes the name label of screen g_setupScreen: with no entry at 0x438 it uses the default text
   g_matchOptionLabelSlots; otherwise it formats the entry's name from ScenarioSetup_ResolveArenaFromSelection on the list ScenarioSetup_CategoryToList
   returns for 0x434 into a 0x40-byte buffer through g_world_AchieveUpdateresultsscreen and takes the text XPlus_UppercaseString
   makes of it. Either text is copied into the screen's label at 0x3F4 through XPlus_CopyString_ResultsFillprofileweaponrows, and the
   widget at 0x3EC is pointed at that label. */


extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);

/* Calls ScenarioSetup_HideArenaCatalogueWidgets and then ScenarioSetup_SetCatalogueAlpha with 0. */

/* Hides each primary and optional secondary selection widget. */

 /* extern */

 /* extern */

/* Returns one; ScenarioSetup_OpenResultsScreen calls it. */
s32 ScenarioSetup_ReturnResultsGateTrue(void) {
    return 1;
}

/* Stores its argument in g_scenarioCupProgress. */

void ScenarioSetup_SetCupCategory(s32 value) {
    g_scenarioCupProgress.index = value;
}

void ScenarioSetup_SetCupStageCount(s32 value) {
    g_scenarioCupProgress.stages = value;
}

void ScenarioSetup_LoadSetupArenaLabel(void) {
    char buffer[64];

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->selection == 0) {
#else
#line 689
    if (g_setupScreen->selection == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_setupScreen, SetupScreen *)->text,
#else
#line 690
        XPlus_CopyString(g_setupScreen->text,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
GUEST_GET(g_matchOptionLabelSlots[g_gameSettings.language], char *)
#else
#line 692
g_matchOptionLabelSlots[g_gameSettings.language]
#endif
#else
#if __SIZEOF_POINTER__ > 4
GUEST_GET(g_matchOptionLabelSlots[0], char *)
#else
#line 694
g_matchOptionLabelSlots[0]
#endif
#endif
);
    } else {
#if __SIZEOF_POINTER__ > 4
        Scene_CopyLevelName(&g_world, ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(GUEST_GET(g_setupScreen, SetupScreen *)->category), GUEST_GET(g_setupScreen, SetupScreen *)->selection),
                      buffer, 63);
#else
#line 698
        Scene_CopyLevelName(&g_world, ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(g_setupScreen->category), g_setupScreen->selection),
                      buffer, 63);
#endif
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_setupScreen, SetupScreen *)->text, XPlus_UppercaseString(buffer));
#else
#line 700
        XPlus_CopyString(g_setupScreen->text, XPlus_UppercaseString(buffer));
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->label, struct Label *)->text, GUEST_GET(g_setupScreen, SetupScreen *)->text);
#else
#line 702
    g_setupScreen->label->text = g_setupScreen->text;
#endif
#line 703
}

void ScenarioSetup_HideSetupCatalogue(void) {
    ScenarioSetup_HideArenaCatalogueWidgets();
    ScenarioSetup_SetCatalogueAlpha(0);
}

/* The catalogue stores word-valued widget identifiers; only the low 16 bits name a widget. */
void ScenarioSetup_HideArenaCatalogueWidgets(void) {
    s32 index;
    index = 0;
    do {
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08((void *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void*), (u16)g_scenarioCatalogueWidgetPairs[index].key), 0);
#else
#line 715
        Widget_SetWidgetFlag08((void *)Node_FindWidgetByResourceId((void*)g_setupScreen->window, (u16)g_scenarioCatalogueWidgetPairs[index].key), 0);
#endif
#line 716
        if (g_scenarioCatalogueWidgetPairs[index].other != -1) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08((void *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->window, void*), (u16)g_scenarioCatalogueWidgetPairs[index].other), 0);
#else
#line 717
            Widget_SetWidgetFlag08((void *)Node_FindWidgetByResourceId((void*)g_setupScreen->window, (u16)g_scenarioCatalogueWidgetPairs[index].other), 0);
#endif
#line 718
        }
        index += 1;
    } while (index < 40);
}

/* Maps a selection index to its code: 0 gives 5, 1 gives 7, 2 gives 17, 3 gives 11 and anything else
   0. */
int ScenarioSetup_GetCategoryEntryCount(int index) {
    int r;

    switch (index) {
    case 0:
        return 5;
    case 1:
        return 7;
    case 3:
        return 11;
    case 2:
        return 17;
    default:
        r = 0;
        break;
    }
    return r;
}

/* ScenarioSetup_ResolveArenaFromSelection_Scenariosetupscreen.CPP */
extern s32 g_scenarioArenaSelectionTable[];
s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection) {
    s32 result = 0;
    s32 *table;
    s32 key;
    s32 found;
    s32 i;
    if (arenaSelection == 0) {
        arenaSelection = 1;
    }
    switch (gameMode) {
    case 0:
        table = g_cupCategoryZeroArenaControls;
        break;
    case 1:
        table = g_cupCategoryOneArenaControls;
        break;
    case 3:
        table = g_cupCategoryThreeArenaControls;
        break;
    case 2:
        table = g_cupCategoryTwoArenaControls;
        break;
    default:
        return 0;
    }
    key = table[arenaSelection];
    found = 0;
    i = 0;
    do {
        if (key == g_scenarioCatalogueWidgetPairs[i].key) {
            found = 1;
            result = g_scenarioArenaSelectionTable[i * 4];
        }
        i++;
    } while ((i < 40) && (found == 0));
    return result;
}

s32 ScenarioSetup_CategoryToList(s32 category) {
    s32 list;
    switch (category) {
    default:
        list = 0;
        break;
    case 2:
        list = 1;
        break;
    case 1:
        list = 3;
        break;
    case 0:
        list = 2;
        break;
    }
    return list;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 ScenarioSetup_ReturnSetupEventZero(void) {
    return 0;
}

void ScenarioSetup_ResetSelectionIndicators(void) {
    extern long long n64c_boot_missing(const char *symbol);
#if __SIZEOF_POINTER__ > 4
    if (!GUEST_GET(g_setupScreen, SetupScreen *)) {
#else
    if (!g_setupScreen) {
#endif
        n64c_boot_missing("selection indicators require scenario setup");
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget308, MenuWidget *)->alpha = 0xFF;
#else
#line 810
    g_setupScreen->widget308->alpha = 0xFF;
#endif
#line 811
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget2FE, MenuWidget *)->alpha = 0xFF;
#else
#line 811
    g_setupScreen->widget2FE->alpha = 0xFF;
#endif
#line 812
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget2FE, SlotSelectionWidget *), 1);
#else
#line 812
    Widget_SetWidgetFlag08(g_setupScreen->widget2FE, 1);
#endif
#line 813
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget308, SlotSelectionWidget *), 1);
#else
#line 813
    Widget_SetWidgetFlag08(g_setupScreen->widget308, 1);
#endif
#line 814
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->reservedWord3 = 0;
#else
#line 814
    g_setupScreen->reservedWord3 = 0;
#endif
}

/* Screen 25 confirms the match over setup and takes no options shortcut. The cartridge only dims the OPTIONS cue under it
 * (alpha 90). The Enhanced edition hides the cue, so the prompt offers no input it does not take. */
void ScenarioSetup_HideOptionsCue(void) {
    extern long long n64c_boot_missing(const char *symbol);
#if __SIZEOF_POINTER__ > 4
    SetupScreen *screen = GUEST_GET(g_setupScreen, SetupScreen *);
    SlotSelectionWidget *cue = screen ? GUEST_GET(screen->widget30C, SlotSelectionWidget *) : 0;
#else
    SlotSelectionWidget *cue = g_setupScreen ? (SlotSelectionWidget *)g_setupScreen->widget30C : 0;
#endif
    if (!cue) {
        n64c_boot_missing("the options cue requires scenario setup");
        return;
    }
    Widget_SetWidgetFlag08(cue, 0);
}

extern void Defs_SetBitValue(void *, s32, s32);

/* Clears the first 0x28 bits of the bit set g_scenarioCupPlayedBits (bit i set to 0 through Defs_SetBitValue). */
void ScenarioSetup_ClearFlagBits(void) {
    s32 i;

    for (i = 0; i < 40; i++) {
        Defs_SetBitValue(g_scenarioCupProgress.played, i, 0);
    }
}

/* Closes the setup screen g_setupScreen: releases it through Cache_FreeMemory, runs Tsmos_ActivateControllerState and
   Menu_ReleaseOptionsScene, then clears the pointer. Returns zero. */
s32 ScenarioSetup_CloseSetupScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_setupScreen, SetupScreen *));
#else
#line 831
    Cache_FreeMemory(g_setupScreen);
#endif
    Tsmos_ActivateControllerState();
    Menu_ReleaseOptionsScene();
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_setupScreen, 0);
#else
#line 834
    g_setupScreen = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 ScenarioSetup_ReturnSetupEventZeroAlt(void) {
    return 0;
}

/** Begin setup confirmation when the pending state and input event permit it. */
s32 ScenarioSetup_BeginSetupConfirmation(s32 a0, s32 a1, s32 a2, s32 a3)
{
#if __SIZEOF_POINTER__ > 4
    s32 v = GUEST_GET(g_setupScreen, SetupScreen *)->screenState;
#else
#line 847
    s32 v = g_setupScreen->screenState;
#endif

    if (v != 3) {
        return 0;
    }
    if (g_selectionMessageReply.value != -1) {
        return 0;
    }
    if ((u32)a2 >> 16 != v) {
        return 0;
    }
    if (a3 != 0) {
        return 0;
    }

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 8;
#else
#line 863
    g_setupScreen->screenState = 8;
#endif
    ScenarioSetup_SetCatalogueAlpha(65);

#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, SlotSelectionWidget *), 0);
#else
#line 866
    Widget_SetWidgetFlag08(g_setupScreen->widget30B, 0);
#endif
#line 867
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30D, SlotSelectionWidget *), 0);
#else
#line 867
    Widget_SetWidgetFlag08(g_setupScreen->widget30D, 0);
#endif
#line 868
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, SlotSelectionWidget *), 0);
#else
#line 868
    Widget_SetWidgetFlag08(g_setupScreen->widget35D, 0);
#endif
#line 869
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->label, SlotSelectionWidget *), 0);
#else
#line 869
    Widget_SetWidgetFlag08(g_setupScreen->label, 0);
#endif
#line 870
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget310, SlotSelectionWidget *), 0);
#else
#line 870
    Widget_SetWidgetFlag08(g_setupScreen->widget310, 0);
#endif
#line 871

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30C, MenuWidget *)->alpha = 90;
#else
#line 872
    g_setupScreen->widget30C->alpha = 90;
#endif
#line 873
    SoundElement_PlayFlatSound(3708);

    return 0;
}

extern void Model_SetPreviewModel(void *, s32);
#if __SIZEOF_POINTER__ > 4
#define SCR4D4 GUEST_GET(g_setupScreen, struct ScreenScenarioSetupSelectPreviousCatalogueItem *)
#else
#line 879
#define SCR4D4 ((struct ScreenScenarioSetupSelectPreviousCatalogueItem *)g_setupScreen)
#endif
s32 ScenarioSetup_SelectPreviousCatalogueItem(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 changed;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    changed = 0;
    if (SCR4D4->category != 0) {
        if (SCR4D4->selection > 0) {
            changed = 1;
            SCR4D4->selection = SCR4D4->selection - 1;
        }
    } else if (SCR4D4->selection >= 11) {
        s32 next = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(0));
        if (SCR4D4->selection + 1 < next) {
            changed = 1;
            SCR4D4->selection = SCR4D4->selection + 1;
        }
    } else if (SCR4D4->selection > 0) {
        SCR4D4->selection = SCR4D4->selection - 1;
        changed = 1;
    }
    if (changed != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    ScenarioSetup_ResetSelectionIndicators();
    SCR4D4->word45C = 0;
    SCR4D4->word464 = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(SCR4D4->item, struct MenuMarker *)->alpha = 65;
#else
#line 910
    SCR4D4->item->alpha = 65;
#endif
#line 911
    ScenarioSetup_RefreshSelectedArenaLabel();
    if (SCR4D4->selection != 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(SCR4D4->left, SlotSelectionWidget *), 1);
#else
#line 915
    Widget_SetWidgetFlag08(SCR4D4->left, 1);
#endif
#line 916
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(SCR4D4->marker, SlotSelectionWidget *), 1);
#else
#line 916
    Widget_SetWidgetFlag08(SCR4D4->marker, 1);
#endif
#line 917
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(SCR4D4->marker, struct MenuMarker *)->x = SCR4D4->category * 34 + 124;
#else
#line 917
    SCR4D4->marker->x = SCR4D4->category * 34 + 124;
#endif
#line 918
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(SCR4D4->right, SlotSelectionWidget *), 0);
#else
#line 918
    Widget_SetWidgetFlag08(SCR4D4->right, 0);
#endif
#line 919
    Model_SetPreviewModel(SCR4D4->view, SCR4D4->category + 3750);
    return 0;
}
#undef SCR4D4

/** Select the next setup item, reversing the displayed order on the second page. */
s32 ScenarioSetup_SelectNextSetupItem(void *unused0, void *unused1, void *unused2, s32 event) {
    SetupScreen *screen;
    s32 changed;
    s32 count;
    s32 next;
    s32 limit;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    changed = 0;
#if __SIZEOF_POINTER__ > 4
    count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(GUEST_GET(g_setupScreen, SetupScreen *)->category));
#else
#line 937
    count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(g_setupScreen->category));
#endif
#if __SIZEOF_POINTER__ > 4
    screen = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 938
    screen = g_setupScreen;
#endif
    if (screen->category != 0) {
        next = screen->selection + 1;
        if (next < count) {
            changed = 1;
            screen->selection = next;
        }
    } else {
        if (screen->selection >= 11) {
            next = screen->selection - 1;
            limit = 10;
        } else {
            limit = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(0));
#if __SIZEOF_POINTER__ > 4
            screen = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 951
            screen = g_setupScreen;
#endif
            next = screen->selection + 1;
            if (next == limit) {
                goto moved;
            }
            limit = 11;
        }
        if (next != limit) {
            changed = 1;
            screen->selection = next;
        }
    }
moved:
    if (changed != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    ScenarioSetup_ResetSelectionIndicators();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase = 0;
#else
#line 969
    g_setupScreen->pulsePhase = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->reservedWord1 = 0;
#else
#line 970
    g_setupScreen->reservedWord1 = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->item, struct MenuMarker *)->alpha = 65;
#else
#line 971
    g_setupScreen->item->alpha = 65;
#endif
#line 972
    ScenarioSetup_RefreshSelectedArenaLabel();
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, SlotSelectionWidget *), 0);
#else
#line 973
    Widget_SetWidgetFlag08(g_setupScreen->widget30B, 0);
#endif
#line 974
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30D, SlotSelectionWidget *), 1);
#else
#line 974
    Widget_SetWidgetFlag08(g_setupScreen->widget30D, 1);
#endif
#line 975
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, SlotSelectionWidget *), 0);
#else
#line 975
    Widget_SetWidgetFlag08(g_setupScreen->widget35D, 0);
#endif
#line 976
    return 0;
}

#if __SIZEOF_POINTER__ > 4
#define SCR78C GUEST_GET(g_setupScreen, struct ScreenScenarioSetupSelectPreviousCatalogueCategory *)
#else
#line 979
#define SCR78C ((struct ScreenScenarioSetupSelectPreviousCatalogueCategory *)g_setupScreen)
#endif
s32 ScenarioSetup_SelectPreviousCatalogueCategory(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 changed;
    s32 count;
    s32 mirror;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    changed = 0;
    if (SCR78C->category != 0) {
        changed = 1;
        SCR78C->category = SCR78C->category - 1;
    } else if ((u32)(SCR78C->selection - 5) < 6) {
        mirror = 21 - SCR78C->selection;
        if (mirror < ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(0))) {
            changed = 1;
            SCR78C->selection = mirror;
        }
    }
    if (changed != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    ScenarioSetup_ResetSelectionIndicators();
    SCR78C->word45C = 0;
    SCR78C->word464 = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(SCR78C->item, struct MenuMarker *)->alpha = 65;
#else
#line 1007
    SCR78C->item->alpha = 65;
#endif
#line 1008
    count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(SCR78C->category));
    if (SCR78C->selection >= count) {
        SCR78C->selection = count - 1;
    }
    ScenarioSetup_RefreshSelectedArenaLabel();
    if (SCR78C->selection == 0) {
        Model_SetPreviewModel(SCR78C->view, SCR78C->category + 3750);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(SCR78C->marker, SlotSelectionWidget *), 1);
#else
#line 1015
        Widget_SetWidgetFlag08(SCR78C->marker, 1);
#endif
#line 1016
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(SCR78C->marker, struct MenuMarker *)->x = SCR78C->category * 34 + 124;
#else
#line 1016
        SCR78C->marker->x = SCR78C->category * 34 + 124;
#endif
#line 1017
    }
    return 0;
}
#undef SCR78C

#if __SIZEOF_POINTER__ > 4
#define SCR904 GUEST_GET(g_setupScreen, struct ScreenScenarioSetupSelectPreviousCatalogueCategory *)
#else
#line 1031
#define SCR904 ((struct ScreenScenarioSetupSelectPreviousCatalogueCategory *)g_setupScreen)
#endif
s32 ScenarioSetup_SelectNextCatalogueCategory(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 changed;
    s32 count;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    changed = 0;
    if (SCR904->category != 3) {
        changed = SCR904->category == 0;
        if (changed) {
            changed = 1;
            if (SCR904->selection >= 11) {
                SCR904->selection = 21 - SCR904->selection;
            } else {
                SCR904->category = changed;
            }
        } else {
            changed = 1;
            SCR904->category = SCR904->category + changed;
        }
    }
    if (changed != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    ScenarioSetup_ResetSelectionIndicators();
    SCR904->word45C = 0;
    SCR904->word464 = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(SCR904->item, struct MenuMarker *)->alpha = 65;
#else
#line 1053
    SCR904->item->alpha = 65;
#endif
#line 1054
    count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(SCR904->category));
    if (SCR904->selection >= count) {
        SCR904->selection = count - 1;
    }
    ScenarioSetup_RefreshSelectedArenaLabel();
    if (SCR904->selection == 0) {
        Model_SetPreviewModel(SCR904->view, SCR904->category + 3750);
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(SCR904->marker, SlotSelectionWidget *), 1);
#else
#line 1061
        Widget_SetWidgetFlag08(SCR904->marker, 1);
#endif
#line 1062
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(SCR904->marker, struct MenuMarker *)->x = SCR904->category * 34 + 124;
#else
#line 1062
        SCR904->marker->x = SCR904->category * 34 + 124;
#endif
#line 1063
    }
    return 0;
}
#undef SCR904

s32 ScenarioSetup_EndSetupInput(void) {
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->screenState == 3) {
#else
#line 1070
    if (g_setupScreen->screenState == 3) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 5;
#else
#line 1071
        g_setupScreen->screenState = 5;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 1072
        g_setupScreen->stateCountdown = 4;
#endif
        return 0;
    }
    return 0;
}

/* Calls ScenarioSetup_StartSelectedScenario while the setup screen g_setupScreen is in mode 3, and returns zero. */
s32 ScenarioSetup_RefreshSetupScreen(void) {
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_setupScreen, SetupScreen *)->screenState == 3) {
#else
#line 1080
    if (g_setupScreen->screenState == 3) {
#endif
        ScenarioSetup_StartSelectedScenario();
        return 0;
    }
    return 0;
}

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_scenarioCatalogueEventIds, an actor kind at g_scenarioCatalogueEventActorKinds and a handler at g_scenarioCatalogueEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*ScenarioCatalogueEventHandler)(void *, s32, s32, s32, s32);

extern ScenarioCatalogueEventHandler g_scenarioCatalogueEventHandlers;
s32 ScenarioSetup_DispatchCatalogueEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_scenarioCatalogueEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 1097
    if (row->handler != 0) {
#endif
#line 1098
        do {
            if (row->event == eventId) {
                actor = widget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 1103
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 1104
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 1107
        } while (row->handler != 0);
#endif
#line 1108
    }
    return 0;
}

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchResultBadgeScreen;
#else
#line 1501
extern MatchScoreScreenView *g_matchResultBadgeScreen;
#endif
extern s8 g_profileSlotIndices[], g_profileSlotEnabledFlags[];
extern void Frontend_InitMenuImage(s32 *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(s32 *);
extern void Frontend_AccumulatePlayerStatistics(void);
extern void Match_UpdateMatchCounters(int, s32);
extern void Achieve_MarkLevelPlayed(s32);

extern void Widget_SetWidgetFlag100(void *, s32);
extern s32 Widget_ListHasFlag100(void *);
extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);
extern char *XPlus_CopyString(char *, char *);

s32 ScenarioSetup_OpenResultsScreen(void *root) {
    char buffer[64];
    MenuWidget *item;
    MatchScoreScreenView *screen;
    Shared_Game *game;
    Shared_Game *slot;
    Shared_PlayerSettingsRecord *config;
    s32 i, offset;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_matchResultBadgeScreen, (void *)Cache_AllocateMemory(816));
#else
#line 1523
    g_matchResultBadgeScreen = (void *)Cache_AllocateMemory(816);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, root);
#else
#line 1135
    g_matchResultBadgeScreen->window = root;
#endif
#line 1136
    Widget_SetWidgetFlag08(root, 0);
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->transition, 103, 0, 0, 0);
#else
#line 1137
    Frontend_InitMenuImage(g_matchResultBadgeScreen->transition, 103, 0, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->transition);
#else
#line 1138
    Frontend_StartMenuImageTransition(g_matchResultBadgeScreen->transition);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->active = 1;
#else
#line 1139
    g_matchResultBadgeScreen->active = 1;
#endif
    Node_FindWidgetByResourceId(root, 564 + RESULTS_MENU_SHIFT)->alpha = 110;
    Node_FindWidgetByResourceId(root, 569 + RESULTS_MENU_SHIFT)->alpha = 20;
    Node_FindWidgetByResourceId(root, 566 + RESULTS_MENU_SHIFT)->alpha = 20;
    Frontend_AccumulatePlayerStatistics();
#if __SIZEOF_POINTER__ > 4
    screen = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *);
#else
#line 1144
    screen = g_matchResultBadgeScreen;
#endif
    for (i = 0; i < 8; i++) {
        screen->icons[i][0] = -1;
        screen->icons[i][1] = -1;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->selection = -1;
#else
#line 1149
    g_matchResultBadgeScreen->selection = -1;
#endif
    ScenarioSetup_SortResultsPlayers();
    game = &g_gameSettings;
    switch (game->controllerMode) {
    case 0:
#if __SIZEOF_POINTER__ > 4
        Match_UpdateMatchCounters(GUEST_WORD(int, GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->data, void *)), g_selectedLevelId);
#else
#line 1154
        Match_UpdateMatchCounters(GUEST_WORD(int, g_matchResultBadgeScreen->data), g_selectedLevelId);
#endif
        Frontend_AwardResultAchievements();
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->mode = 0;
#else
#line 1156
        g_matchResultBadgeScreen->mode = 0;
#endif
        break;
    case 2:
        if (game->humanWon == 1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->mode = 0;
#else
#line 1160
            g_matchResultBadgeScreen->mode = 0;
#endif
            Frontend_AwardResultMilestones();
            config = game->playerSettings;
            for (i = 0; i < 4; i++) {
                if (config[i].enabled == 1 && config[i].locked == 0) Achieve_MarkLevelPlayed(i);
            }
#if __SIZEOF_POINTER__ > 4
        } else GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->mode = 1;
#else
#line 1166
        } else g_matchResultBadgeScreen->mode = 1;
#endif
        break;
    }
    slot = &g_gameSettings;
    switch (slot->controllerMode) {
    case 0:
        ScenarioSetup_FillResultRows();
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        screen = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *);
#else
#line 1175
        screen = g_matchResultBadgeScreen;
#endif
        if (screen->mode == 1) {
            screen->first = 0;
            screen->count = 0;
            ScenarioSetup_HideResultCatalogueWidgets();
            item = Node_FindWidgetByResourceId(root, 614 + RESULTS_MENU_SHIFT);
            Widget_SetWidgetFlag08(item, 1);
            item->alpha = 115;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, resultsUnavailable(slot));
#else
#line 1183
            item->text = resultsUnavailable(slot);
#endif
#line 1184
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(root, RESULTS_RIGHT_ITEM), 0);
        } else if (screen->selection != -1) {
            screen->first = 0;
            screen->count = 0;
            ScenarioSetup_HideResultCatalogueWidgets();
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(root, RESULTS_RIGHT_ITEM), 0);
            ScenarioSetup_InitResultModelPreview();
        } else {
            ScenarioSetup_FillResultRows();
        }
        break;
    }
    SmpButton_WrapButtonWidget(567 + RESULTS_MENU_SHIFT);
    SmpButton_WrapButtonWidget(568 + RESULTS_MENU_SHIFT);
    SmpButton_WrapButtonWidget(572 + RESULTS_MENU_SHIFT);
    if (Menu_IsQuickmatchMatch()) {
        /* Quickmatch alone: Next Match and Quit, centered with even spacing. Every other mode keeps all three rows. */
        NativeOptions_LayoutQuickmatchResults(root, 567 + RESULTS_MENU_SHIFT, 568 + RESULTS_MENU_SHIFT, 572 + RESULTS_MENU_SHIFT);
        /* The Next row counts NEXT GAME down from 15 and starts the next match at 0 (Frontend_UpdateMatchResultsTransition). */
        NativeQuickMatch_StartNextGameCountdown();
    }
    Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, 568 + RESULTS_MENU_SHIFT), 1);
    i = 0;
    offset = 0;
    do {
        i++;
        if (g_profileSlotIndices[offset] >= 0 && g_profileSlotEnabledFlags[offset] == 0) {
            Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, 568 + RESULTS_MENU_SHIFT), 0);
            break;
        }
        offset += 400;
    } while (i < 4);
    if (Widget_ListHasFlag100(Node_FindWidgetByResourceId(root, 568 + RESULTS_MENU_SHIFT)) == 0 && ScenarioSetup_IsCupSelected() == 1 && ScenarioSetup_ReturnResultsGateTrue() == 0) {
        Widget_SetWidgetFlag100(Node_FindWidgetByResourceId(root, 568 + RESULTS_MENU_SHIFT), 1);
    }
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), RESULTS_HEADING1);
#else
#line 1213
    item = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, RESULTS_HEADING1);
#endif
#line 1214
#if __SIZEOF_POINTER__ > 4
    if (g_currentResultMode.kind == 0) GUEST_SET(item->text, resultsFirstHeading());
#else
#line 1214
    if (g_currentResultMode.kind == 0) item->text = resultsFirstHeading();
#endif
#line 1215
#if __SIZEOF_POINTER__ > 4
    else GUEST_SET(item->text, resultsSecondHeading());
#else
#line 1215
    else item->text = resultsSecondHeading();
#endif
#line 1216
#if __SIZEOF_POINTER__ > 4
    item = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), RESULTS_HEADING2);
#else
#line 1216
    item = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, RESULTS_HEADING2);
#endif
#line 1217
    switch (g_currentResultMode.kind) {
#if __SIZEOF_POINTER__ > 4
    case 3: GUEST_SET(item->text, resultsFirstHeading()); break;
#else
#line 1218
    case 3: item->text = resultsFirstHeading(); break;
#endif
#line 1219
#if __SIZEOF_POINTER__ > 4
    case 0: GUEST_SET(item->text, resultsFourthHeading()); break;
#else
#line 1219
    case 0: item->text = resultsFourthHeading(); break;
#endif
#line 1220
    case 1:
#if __SIZEOF_POINTER__ > 4
    default: GUEST_SET(item->text, resultsThirdHeading()); break;
#else
#line 1221
    default: item->text = resultsThirdHeading(); break;
#endif
#line 1222
    }
    item = Node_FindWidgetByResourceId(root, 565 + RESULTS_MENU_SHIFT);
    Scene_CopyLevelName(&g_world, g_selectedLevelId, buffer, 63);
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->name, XPlus_UppercaseString(buffer));
#else
#line 1225
    XPlus_CopyString(g_matchResultBadgeScreen->name, XPlus_UppercaseString(buffer));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(item->text, GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->name);
#else
#line 1226
    item->text = g_matchResultBadgeScreen->name;
#endif
#line 1227
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->buttonAddress = GUEST_WORD(s32, Node_FindWidgetByResourceId(root, 573 + RESULTS_MENU_SHIFT));
#else
#line 1227
    g_matchResultBadgeScreen->buttonAddress = (s32)Node_FindWidgetByResourceId(root, 573 + RESULTS_MENU_SHIFT);
#endif
#line 1228
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->dirty = 1;
#else
#line 1228
    g_matchResultBadgeScreen->dirty = 1;
#endif
    g_frontendScreenStatus.status[7] = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->phase = 0;
#else
#line 1230
    g_matchResultBadgeScreen->phase = 0;
#endif
    Tsmos_DeactivateControllerState();
    return 0;
}

extern s32 Key_FindKeyIndex(s32);
extern char *XPlus_CopyString(char *,char *);
extern char *Match_UpdateRankText(s32);
extern int XStdio_FormatBuffer(void *, const char *, ...);
extern void Frontend_ShowResultRankBadge(s32,s32,u16);
/* Fill the four visible player rows of the match results screen. */
void ScenarioSetup_FillResultRows(void) {
    s32 row, player, attempts, percent;
    SlotSelectionPlayerConfig *record;
    MenuWidget *widget, *pending;
    char *name;

    ScenarioSetup_HideResultCatalogueWidgets();
    for (row = 0; row < 4; row++) {
#if __SIZEOF_POINTER__ > 4
        if (row >= GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count) return;
#else
#line 1249
        if (row >= g_matchResultBadgeScreen->count) return;
#endif
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->first + row];
#else
#line 1250
        player = g_matchResultBadgeScreen->players[g_matchResultBadgeScreen->first + row];
#endif
        record = &g_playerSettings[player];

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[0]);
#else
#line 1253
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[0]);
#endif
#line 1254
        Widget_SetWidgetFlag08(widget, 1);
        widget->alpha = 150;
        pending = widget;
        pending->value = g_characterPortraitRecords[Key_FindKeyIndex(record->kind)].portrait;

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[2]);
#else
#line 1259
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[2]);
#endif
#line 1260
        Widget_SetWidgetFlag08(widget, 1);
        widget->alpha = 25;

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[4]);
#else
#line 1263
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[4]);
#endif
#line 1264
        widget->alpha = 175;
        Widget_SetWidgetFlag08(widget, 1);
        if (record->out == 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(widget->text, g_localPlayerProfiles[player].name);
#else
#line 1267
            widget->text = g_localPlayerProfiles[player].name;
#endif
#line 1268
        } else {
            name = record->name;
            XPlus_CopyString(name, XPlus_UppercaseString(name));
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(widget->text, name);
#else
#line 1271
            widget->text = name;
#endif
#line 1272
        }

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[6]);
#else
#line 1274
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[6]);
#endif
#line 1275
        widget->alpha = 115;
        Widget_SetWidgetFlag08(widget, 1);
#if __SIZEOF_POINTER__ > 4
        if (record->out == 0) GUEST_SET(widget->text, Match_UpdateRankText(player));
#else
#line 1277
        if (record->out == 0) widget->text = Match_UpdateRankText(player);
#endif
#line 1278
#if __SIZEOF_POINTER__ > 4
        else GUEST_SET(widget->text, resultsRankText(record->rank));
#else
#line 1278
        else widget->text = resultsRankText(record->rank);
#endif
#line 1279

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[8]);
#else
#line 1280
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[8]);
#endif
#line 1281
        widget->alpha = 175;
        Widget_SetWidgetFlag08(widget, 1);
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->killText[row], resultsNumberFormat(), record->kills);
#else
#line 1283
        XStdio_FormatBuffer(g_matchResultBadgeScreen->killText[row], resultsNumberFormat(), record->kills);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->killText[row]);
#else
#line 1284
        widget->text = g_matchResultBadgeScreen->killText[row];
#endif
#line 1285

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[10]);
#else
#line 1286
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[10]);
#endif
#line 1287
        widget->alpha = 175;
        Widget_SetWidgetFlag08(widget, 1);
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->scoreText[row], resultsNumberFormat(), record->score + record->total);
#else
#line 1289
        XStdio_FormatBuffer(g_matchResultBadgeScreen->scoreText[row], resultsNumberFormat(), record->score + record->total);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->scoreText[row]);
#else
#line 1290
        *&widget->text = g_matchResultBadgeScreen->scoreText[row];
#endif
#line 1291

        if (g_currentResultMode.kind == 0) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[12]), 0);
#else
#line 1293
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[12]), 0);
#endif
#line 1294
            Frontend_ShowResultRankBadge(player, row, RESULTS_RANK_GROUP);
        } else {
#if __SIZEOF_POINTER__ > 4
            widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[12]);
#else
#line 1296
            widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[12]);
#endif
#line 1297
            widget->alpha = 175;
            Widget_SetWidgetFlag08(widget, 1);
            attempts = g_playerCountedShots[player];
            percent = 0;
            if (attempts > 0) percent = g_playerHitCounts[player] * 100 / attempts;
#if __SIZEOF_POINTER__ > 4
            XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->ratioText[row], resultsPercentFormat(), percent);
#else
#line 1302
            XStdio_FormatBuffer(g_matchResultBadgeScreen->ratioText[row], resultsPercentFormat(), percent);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(widget->text, GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->ratioText[row]);
#else
#line 1303
            widget->text = g_matchResultBadgeScreen->ratioText[row];
#endif
#line 1304
        }

        if (g_currentResultMode.kind == 3) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[14]), 0);
#else
#line 1307
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[14]), 0);
#endif
#line 1308
            Frontend_ShowResultRankBadge(player, row, RESULTS_SECONDARY_GROUP);
        } else {
#if __SIZEOF_POINTER__ > 4
            widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[14]);
#else
#line 1310
            widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[14]);
#endif
#line 1311
            widget->alpha = 175;
            Widget_SetWidgetFlag08(widget, 1);
            pending = widget;
            switch (g_currentResultMode.kind) {
            case 0:
#if __SIZEOF_POINTER__ > 4
                XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->valueText[row], resultsNumberFormat(), record->other);
#else
#line 1316
                XStdio_FormatBuffer(g_matchResultBadgeScreen->valueText[row], resultsNumberFormat(), record->other);
#endif
                break;
            case 1:
#if __SIZEOF_POINTER__ > 4
                XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->valueText[row], resultsNumberFormat(), record->selected);
#else
#line 1319
                XStdio_FormatBuffer(g_matchResultBadgeScreen->valueText[row], resultsNumberFormat(), record->selected);
#endif
                break;
            default:
#if __SIZEOF_POINTER__ > 4
                XStdio_FormatBuffer(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->valueText[row], resultsNumberFormat(), 0);
#else
#line 1322
                XStdio_FormatBuffer(g_matchResultBadgeScreen->valueText[row], resultsNumberFormat(), 0);
#endif
                break;
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(pending->text, GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->valueText[row]);
#else
#line 1325
            pending->text = g_matchResultBadgeScreen->valueText[row];
#endif
#line 1326
        }

#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[16]);
#else
#line 1328
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[16]);
#endif
#line 1329
        Widget_SetWidgetFlag08(widget, 0);
        widget->alpha = 150;
#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[18]);
#else
#line 1331
        widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[18]);
#endif
#line 1332
        Widget_SetWidgetFlag08(widget, 0);
        widget->alpha = 150;
        if (record->out == 0) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->icons[player][0] != -1) {
#else
#line 1335
            if (g_matchResultBadgeScreen->icons[player][0] != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
                widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[16]);
#else
#line 1336
                widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[16]);
#endif
#line 1337
                Widget_SetWidgetFlag08(widget, 1);
#if __SIZEOF_POINTER__ > 4
                widget->value = g_resultAchievementBadgeImages[GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->icons[player][0]];
#else
#line 1338
                widget->value = g_resultAchievementBadgeImages[g_matchResultBadgeScreen->icons[player][0]];
#endif
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->icons[player][1] != -1) {
#else
#line 1340
            if (g_matchResultBadgeScreen->icons[player][1] != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
                widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[row].ids[18]);
#else
#line 1341
                widget = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[row].ids[18]);
#endif
#line 1342
                Widget_SetWidgetFlag08(widget, 1);
#if __SIZEOF_POINTER__ > 4
                widget->value = g_resultAchievementBadgeImages[GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->icons[player][1]];
#else
#line 1343
                widget->value = g_resultAchievementBadgeImages[g_matchResultBadgeScreen->icons[player][1]];
#endif
            }
        }
        pending = 0;
    }
}

/* The game settings record. */
static inline Shared_Game *resultsGame(void) { return &g_gameSettings; }

static inline LevelGoal *levelGoal(void) { return &g_currentResultMode; }
static inline CGameStatus *gameStatus(void) { return &resultsGame()->counters; }
static inline s32 resultsTeamTotal(s32 group) {
    if (levelGoal()->kind == 0) return gameStatus()->counts[group];
    return gameStatus()->scores[group];
}
static inline Shared_PlayerSettingsRecord *playerSettings(void) { return resultsGame()->playerSettings; }

/* Swap two sort entries through the caller's temp. */
#define RESULTS_SWAP(x, y) do { temp = x; x = y; y = temp; } while (0)
/* Swap the joined players at slots n and n + 1. */
#if __SIZEOF_POINTER__ > 4
#define RESULTS_SWAP_PLAYERS(n) do { RESULTS_SWAP(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[n], GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[(n) + 1]); } while (0)
#else
#line 1369
#define RESULTS_SWAP_PLAYERS(n) do { RESULTS_SWAP(g_matchResultBadgeScreen->players[n], g_matchResultBadgeScreen->players[(n) + 1]); } while (0)
#endif
/* Order the joined players for the results screen: in team games (goal kinds 0 and 3) teams by
 * total, players by their team's total, then players within each team by the mode's score; otherwise
 * players by the mode's score. Ties fall back to the kill score. */
void ScenarioSetup_SortResultsPlayers(void) {
    s32 groups[5];
    s32 i, j, k, mode, temp, leftTotal, rightTotal, group, a, b, leftKills, rightKills, leftScore, rightScore, nextTotal;

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->first = 0;
#else
#line 1372
    g_matchResultBadgeScreen->first = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count = 0;
#else
#line 1373
    g_matchResultBadgeScreen->count = 0;
#endif
    /* leftKills doubles as the empty-slot marker while the slots are cleared. */
    for (i = 0, leftKills = -1; i < 8; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[i] = leftKills;
#else
#line 1376
        g_matchResultBadgeScreen->players[i] = leftKills;
#endif
        if (playerSettings()[i].enabled == 1) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count] = i;
#else
#line 1378
            g_matchResultBadgeScreen->players[g_matchResultBadgeScreen->count] = i;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count++;
#else
#line 1379
            g_matchResultBadgeScreen->count++;
#endif
        }
    }
    mode = Frontend_GetMatchEndReason();
    if (mode == 0) {
        switch (g_currentResultMode.kind) {
        case 2: mode = 1; break;
        case 1: mode = 2; break;
        case 0: mode = 3; break;
        default: mode = 1; break;
        }
    }
    if (g_currentResultMode.kind == 3 || g_currentResultMode.kind == 0) {
        for (i = 4; i >= 0; i--) groups[i] = i;
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 4; j++) {
                a = groups[j];
                leftTotal = resultsTeamTotal(a);
                b = groups[j + 1];
                rightTotal = resultsTeamTotal(b);
                if (leftTotal < rightTotal) {
                    RESULTS_SWAP(groups[j], groups[j + 1]);
                }
            }
        }
#if __SIZEOF_POINTER__ > 4
        for (j = 0; j < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count; j++) {
#else
#line 1404
        for (j = 0; j < g_matchResultBadgeScreen->count; j++) {
#endif
#if __SIZEOF_POINTER__ > 4
            for (k = 0; k < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count - 1; k++) {
#else
#line 1405
            for (k = 0; k < g_matchResultBadgeScreen->count - 1; k++) {
#endif
#if __SIZEOF_POINTER__ > 4
                a = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[k];
#else
#line 1406
                a = g_matchResultBadgeScreen->players[k];
#endif
                leftTotal = resultsGame()->playerSettings[a].rank;
                if (leftTotal >= 5) leftTotal = -1;
                else leftTotal = resultsTeamTotal(leftTotal);
#if __SIZEOF_POINTER__ > 4
                b = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[k + 1];
#else
#line 1410
                b = g_matchResultBadgeScreen->players[k + 1];
#endif
                rightTotal = resultsGame()->playerSettings[b].rank;
                if (rightTotal >= 5) nextTotal = -1;
                else nextTotal = resultsTeamTotal(rightTotal);
                if (leftTotal < nextTotal) {
                    RESULTS_SWAP_PLAYERS(k);
                }
            }
        }
        for (i = 0; i < 5; i++) {
            group = groups[i];
#if __SIZEOF_POINTER__ > 4
            for (j = 0; j < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count; j++) {
#else
#line 1421
            for (j = 0; j < g_matchResultBadgeScreen->count; j++) {
#endif
#if __SIZEOF_POINTER__ > 4
                for (k = 0; k < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count - 1; k++) {
#else
#line 1422
                for (k = 0; k < g_matchResultBadgeScreen->count - 1; k++) {
#endif
#if __SIZEOF_POINTER__ > 4
                    a = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[k];
#else
#line 1423
                    a = g_matchResultBadgeScreen->players[k];
#endif
#if __SIZEOF_POINTER__ > 4
                    b = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[k + 1];
#else
#line 1424
                    b = g_matchResultBadgeScreen->players[k + 1];
#endif
                    leftKills = resultsGame()->playerSettings[a].score;
                    rightKills = resultsGame()->playerSettings[b].score;
                    if (resultsGame()->playerSettings[a].rank == group && resultsGame()->playerSettings[b].rank == group) {
                        switch (mode) {
                        case 1: leftScore = leftKills; rightScore = rightKills; break;
                        case 3: leftScore = resultsGame()->playerSettings[a].resultAlternate; rightScore = resultsGame()->playerSettings[b].resultAlternate; break;
                        default: leftScore = leftKills; rightScore = rightKills; break;
                        }
                        if (leftScore < rightScore || (leftScore == rightScore && leftKills < rightKills)) {
                            RESULTS_SWAP_PLAYERS(k);
                        }
                    }
                }
            }
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        for (i = 0; i < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count; i++) {
#else
#line 1441
        for (i = 0; i < g_matchResultBadgeScreen->count; i++) {
#endif
#if __SIZEOF_POINTER__ > 4
            for (j = 0; j < GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->count - 1; j++) {
#else
#line 1442
            for (j = 0; j < g_matchResultBadgeScreen->count - 1; j++) {
#endif
#if __SIZEOF_POINTER__ > 4
                a = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[j];
#else
#line 1443
                a = g_matchResultBadgeScreen->players[j];
#endif
#if __SIZEOF_POINTER__ > 4
                b = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->players[j + 1];
#else
#line 1444
                b = g_matchResultBadgeScreen->players[j + 1];
#endif
                leftKills = resultsGame()->playerSettings[a].score;
                rightKills = resultsGame()->playerSettings[b].score;
                switch (mode) {
                case 3: leftScore = resultsGame()->playerSettings[a].resultAlternate; rightScore = resultsGame()->playerSettings[b].resultAlternate; break;
                case 2: leftScore = resultsGame()->playerSettings[a].resultScore; rightScore = resultsGame()->playerSettings[b].resultScore; break;
                case 1:
                default: leftScore = leftKills; rightScore = rightKills; break;
                }
                if (leftScore < rightScore || (leftScore == rightScore && leftKills < rightKills)) {
                    RESULTS_SWAP_PLAYERS(j);
                }
            }
        }
    }
}
/* 80423280_55.CPP */

/** Load four banks of ten resources, then activate the two resources used by the set. */
void ScenarioSetup_HideResultCatalogueWidgets(void)
{
    s32 bank;
    s32 offset;
    void *resource;

    bank = 0;
    offset = 0;
    do {
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[0]);
#else
#line 1472
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[0]);
#endif
#line 1473
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[2]);
#else
#line 1474
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[2]);
#endif
#line 1475
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[4]);
#else
#line 1476
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[4]);
#endif
#line 1477
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[6]);
#else
#line 1478
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[6]);
#endif
#line 1479
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[8]);
#else
#line 1480
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[8]);
#endif
#line 1481
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[10]);
#else
#line 1482
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[10]);
#endif
#line 1483
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[12]);
#else
#line 1484
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[12]);
#endif
#line 1485
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[14]);
#else
#line 1486
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[14]);
#endif
#line 1487
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[16]);
#else
#line 1488
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[16]);
#endif
#line 1489
        Widget_SetWidgetFlag08(resource, 0);
#if __SIZEOF_POINTER__ > 4
        resource = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreenView *)->window, void *), g_scenarioResultRowWidgetIds[bank].ids[18]);
#else
#line 1490
        resource = Node_FindWidgetByResourceId(g_matchResultBadgeScreen->window, g_scenarioResultRowWidgetIds[bank].ids[18]);
#endif
#line 1491
        Widget_SetWidgetFlag08(resource, 0);
        offset += 40;
        bank++;
    } while (bank < 4);

#if defined(VERSION_DE)
    Frontend_HideResultBadgeGroup(612);
    Frontend_HideResultBadgeGroup(617);
#elif defined(VERSION_EU_X)
    Frontend_HideResultBadgeGroup(621);
    Frontend_HideResultBadgeGroup(626);
#else
    Frontend_HideResultBadgeGroup(617);
    Frontend_HideResultBadgeGroup(622);
#endif
}

/* Shows the model preview of the screen g_matchResultBadgeScreen when its model id at 0x32C is set: shows the
   version-specific preview item of the screen window with alpha 0xAF and the preview image, then sets up the
   view at 0x20 of the screen through Frontend_InitModelPreviewTransform with mode 0, a uniform g_scenarioPreviewScale scale and the
   offset (0, g_scenarioPreviewOffsetY, g_resultBadgeDrawParameters), through Frontend_SetPreviewRotation with a zero vector, through
   Frontend_SetPreviewRotationSpeed with (0, g_scenarioPreviewPositionY, 0), and loads the model through Model_SetPreviewModel. */
#if __SIZEOF_POINTER__ > 4
typedef struct PreviewScreen {
    char pad0[0x20];
    char view[0xE0 - 0x20];
    N64cGuestPtr window;
    char padE4[0x32C - 0xE4];
    s32 model;
} PreviewScreen;
#else
#line 1513
typedef struct PreviewScreen {
    char pad0[0x20];
    char view[0xE0 - 0x20];
    void *window;
    char padE4[0x32C - 0xE4];
    s32 model;
} PreviewScreen;
#endif
#if __SIZEOF_POINTER__ > 4
#define PREVIEW_SCREEN GUEST_GET(g_matchResultBadgeScreen, PreviewScreen *)
#else
#line 1528
#define PREVIEW_SCREEN ((PreviewScreen *)g_matchResultBadgeScreen)
#endif
extern f32 g_scenarioPreviewScale;
extern f32 g_scenarioPreviewPositionY, g_scenarioPreviewOffsetY, g_resultBadgeDrawParameters;
void ScenarioSetup_InitResultModelPreview(void) {
    struct MenuWidget *item;
    CVector3 scale;
    CVector3 offset;
    CVector3 angle;
    CVector3 position;
    if (PREVIEW_SCREEN->model != -1) {
#if defined(VERSION_DE)
        item = Node_FindWidgetByResourceId(PREVIEW_SCREEN->window, 611);
#elif defined(VERSION_EU_X)
        item = Node_FindWidgetByResourceId(PREVIEW_SCREEN->window, 620);
#else
#if __SIZEOF_POINTER__ > 4
        item = Node_FindWidgetByResourceId(GUEST_GET(PREVIEW_SCREEN->window, void *), 616);
#else
#line 1543
        item = Node_FindWidgetByResourceId(PREVIEW_SCREEN->window, 616);
#endif
#endif
        Widget_SetWidgetFlag08(item, 1);
        item->alpha = 175;
        item->image = previewModelImage();
        scale.x = g_scenarioPreviewScale;
        scale.y = g_scenarioPreviewScale;
        scale.z = g_scenarioPreviewScale;
        angle.x = 0;
        angle.y = 0;
        angle.z = 0;
        position.x = 0;
        position.y = g_scenarioPreviewPositionY;
        position.z = 0;
        offset.x = 0;
        offset.y = g_scenarioPreviewOffsetY;
        offset.z = g_resultBadgeDrawParameters;
        ((void (*)(void *, s32, CVector3, CVector3))Frontend_InitModelPreviewTransform)(PREVIEW_SCREEN->view, 0, scale, offset);
        ((void (*)(void *, CVector3))Frontend_SetPreviewRotation)(PREVIEW_SCREEN->view, angle);
        ((void (*)(void *, CVector3))Frontend_SetPreviewRotationSpeed)(PREVIEW_SCREEN->view, position);
        Model_SetPreviewModel(PREVIEW_SCREEN->view, PREVIEW_SCREEN->model);
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_SCENARIOSETUPSCREEN_SCENARIOSETUPSCREEN_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_SCENARIOSETUPSCREEN_SCENARIOSETUPSCREEN_C.H"
#endif
#endif
/* end of guest layout checks */
