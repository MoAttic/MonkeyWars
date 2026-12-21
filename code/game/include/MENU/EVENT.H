#ifndef MENU_EVENT_H
#define MENU_EVENT_H
extern s32 SmpOverlay_DispatchPakDialogEvent();
extern s32 Menu_DispatchSelectionMenuEvent();
extern s32 Join_DispatchJoinOptionsEvent();
extern s32 Selection_DispatchCharacterSelectionEvent();
extern s32 Menu_DispatchExtraOptionsEvent();
extern s32 Menu_DispatchSixChoiceEvent();
extern s32 Menu_DispatchOptionsTransitionEvent();
extern s32 Frontend_DispatchOptionsPageEvent();
extern s32 Frontend_DispatchCompactOptionsEvent();
extern s32 Frontend_DispatchTabOptionsEvent();
extern s32 Frontend_DispatchPlayModeEvent();
extern s32 CTrialCatalogue_DispatchCatalogueEvent();
extern s32 CTrialCatalogue_DispatchOptionsEvent();
extern s32 Frontend_DispatchMatchMenuEvent();
extern s32 Frontend_DispatchMatchOptionsEvent();
extern s32 ScenarioSetup_DispatchCatalogueEvent();
extern s32 Frontend_DispatchResultsEvent();
extern s32 Frontend_DispatchPlayerCountEvent();
extern s32 Frontend_DispatchPakProfileEvent();
extern s32 Frontend_DispatchPauseMenuEvent();
extern s32 Frontend_DispatchConfirmationEvent();
extern s32 Frontend_DispatchResidentActorEvent();
extern s32 Player_DispatchPlayerSettingsEvent();
extern s32 Player_DispatchAlternatePlayerSettingsEvent();
extern s32 Menu_DispatchScrollingChoiceEvent();
extern s32 Menu_DispatchTitleButtonEvent();
extern s32 Achieve_DispatchResultsActorEvent();
extern s32 Menu_DispatchSoundOptionsEvent();
extern s32 Menu_DispatchSoundSliderEvent();
extern s32 Frontend_DispatchProfileResetEvent();
extern s32 Frontend_DispatchNodePairMenuEvent();
extern s32 Frontend_DispatchEquipmentEvent();
#endif
