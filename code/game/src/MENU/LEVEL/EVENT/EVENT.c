#include "include_asm.h"


/* Maps an id from 1 to 33 to the address of its data block, returning 0 for any other id. */
#include "TYPES.H"
#include "MENU/EVENT.H"
#include "PORT/UI_OPTIONS.H"



void *Level_GetScreenEventTable(s32 id) {
    switch (id) {
    case 1:
        return Frontend_DispatchPauseMenuEvent;
    case 31:
        return Frontend_DispatchConfirmationEvent;
    case 32:
        return Frontend_DispatchResidentActorEvent;
    case 7:
        return Selection_DispatchCharacterSelectionEvent;
    case 8:
        return Frontend_DispatchEquipmentEvent;
    case 10:
        return CTrialCatalogue_DispatchCatalogueEvent;
    case 15:
        return CTrialCatalogue_DispatchOptionsEvent;
    case 3:
        return Frontend_DispatchPlayModeEvent;
    case 4:
        return Frontend_DispatchOptionsPageEvent;
    case 6:
        return Menu_DispatchSoundOptionsEvent;
    case 5:
        return Player_DispatchPlayerSettingsEvent;
    case 11:
        return Frontend_DispatchCompactOptionsEvent;
    case 12:
        return Player_DispatchAlternatePlayerSettingsEvent;
    case 13:
        return Menu_DispatchSoundSliderEvent;
    case 16:
        return Menu_DispatchSelectionMenuEvent;
    case 17:
        return Frontend_DispatchResultsEvent;
    case 18:
        return Achieve_DispatchResultsActorEvent;
    case 9:
        return Menu_DispatchScrollingChoiceEvent;
    case 30:
        return Menu_DispatchTitleButtonEvent;
    case 20:
        return ScenarioSetup_DispatchCatalogueEvent;
    case 21:
        return Frontend_DispatchMatchOptionsEvent;
    case 23:
        return Join_DispatchJoinOptionsEvent;
    case 14:
        return Frontend_DispatchMatchMenuEvent;
    case 19:
        return Frontend_DispatchPakProfileEvent;
    case 22:
        return Frontend_DispatchTabOptionsEvent;
    case 24:
        return Frontend_DispatchProfileResetEvent;
    case 25:
        return Menu_DispatchOptionsTransitionEvent;
    case 27:
        return Menu_DispatchSixChoiceEvent;
    case 26:
        return Frontend_DispatchPlayerCountEvent;
    case 29:
        return SmpOverlay_DispatchPakDialogEvent;
    case 28:
        return Menu_DispatchExtraOptionsEvent;
    case 33:
        return Frontend_DispatchNodePairMenuEvent;
    default:
        return UI_Options_PageDispatcher(id); /* 0 for an id that is no page of the port's either */
    }
}
#if VERSION_US
unsigned int g_screenEventTablePadding_us[1] = { 0x6B540000 };
#endif
#if VERSION_EU_X
unsigned int g_screenEventTablePadding_eu_x[1] = { 0x00431025 };
#endif
#if VERSION_EU
unsigned int g_screenEventTablePadding_eu[1] = { 0x3C03800F };
#endif
#if VERSION_DE
unsigned int g_screenEventTablePadding_de[1] = { 0x3C020001 };
#endif
