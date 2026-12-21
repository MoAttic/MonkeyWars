#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"

CVector3 g_vertexLightAccumulation[3072];
void *g_sceneLightSources;
_Alignas(16) unsigned char g_tintedModelSharedMaterial[112];
int g_geometryOverrideMaterial[7];
int g_sessionOptionResetMode;

char g_debugVariableValueFormat[] = "%3.2f";
char g_debugVariableNamedFormat[] = "%s %s";
char g_debugVariableUnnamedFormat[] = "%s";
char g_debugVariableLabelBuffer[64];
char g_debugVariableValueBuffer[42];

struct CMenuFontInfo_t g_menuFontStyles[] = {
    {0, {0, 0, 192, 65, 0, 0, 192, 65}, 1.0f, 1.0f, 2, 255, 255, 200, 86, 71, 47, 0},
    {1, {0, 0, 48, 65, 0, 0, 32, 65}, 0.899999976f, 1.0f, 2, 255, 255, 200, 86, 71, 47, 0},
    {0, {103, 102, 102, 65, 102, 102, 134, 65}, 0.600000024f, 0.600000024f, 2, 255, 255, 200, 86, 71, 47, 0},
    {1, {0, 0, 16, 65, 0, 0, 240, 64}, 0.75f, 0.75f, 2, 255, 255, 200, 86, 71, 47, 0},
    {0, {103, 102, 102, 65, 102, 102, 134, 65}, 0.600000024f, 0.600000024f, 0, 255, 255, 200, 86, 71, 47, 0},
    {0, {0, 0, 192, 64, 102, 102, 6, 65}, 0.25f, 0.25f, 2, 255, 255, 200, 86, 71, 47, 0},
    {0, {154, 153, 153, 65, 0, 0, 192, 65}, 0.800000012f, 1.0f, 2, 255, 255, 200, 86, 71, 47, 0},
    {2, {0, 0, 0, 65, 0, 0, 0, 65}, 1.0f, 1.0f, 1, 255, 255, 200, 255, 255, 200, 0},
    {1, {0, 0, 16, 65, 0, 0, 32, 65}, 0.75f, 1.0f, 2, 255, 255, 200, 86, 71, 47, 0},
};
extern s32 Achieve_AcknowledgeResultsEvent();
extern s32 Achieve_CreateResultsScreen();
extern s32 Achieve_HandleResultsMenuChoice();
extern s32 Achieve_ResultScreenReturnZero();
extern s32 Achieve_UpdateResultSelectionMessage();
extern s32 Achieve_UpdateResultsScreen();
extern s32 CCharacterSelection_OpenCharacterSelectionScreen();
extern s32 CPlayerPreview_CloseSelectionMessageScreen();
extern s32 CScenarioSetup_OpenScenarioSetupScreen();
extern s32 CTrialCatalogue_CloseTrialOptionsScreen();
extern s32 CTrialCatalogue_ConfirmTrialStage();
extern s32 CTrialCatalogue_ExitTrialCatalogue();
extern s32 CTrialCatalogue_HandleTrialOptionRelease();
extern s32 CTrialCatalogue_SelectNeighborOne();
extern s32 CTrialCatalogue_SelectNeighborThree();
extern s32 CTrialCatalogue_SelectNeighborTwo();
extern s32 CTrialCatalogue_SelectNeighborZero();
extern s32 Character_UpdateCharacterPreview();
extern s32 Focus_FreeMenuBlock();
extern s32 Frontend_AcknowledgePage67Event();
extern s32 Frontend_AcknowledgeProfileResetEvent();
extern s32 Frontend_ActivateCompactOptionsPage();
extern s32 Frontend_ActivateMatchOptionAction();
extern s32 Frontend_ActivatePauseMenuAction();
extern s32 Frontend_ActivateResultsAction();
extern s32 Frontend_AnimateSlotSelectionMenu();
extern s32 Frontend_ApplyModeChoice();
extern int Frontend_CancelEquipmentSelection();
extern s32 Frontend_CancelNodePairMenu();
extern s32 Frontend_CancelPlayerCount();
extern s32 Frontend_ClearLoadingHints();
extern s32 Frontend_ClearPage67ModeFlag();
extern s32 Frontend_CloseCompactOptionsPage();
extern s32 Frontend_CloseMatchMenu();
extern s32 Frontend_CloseOptionsPage();
extern s32 Frontend_ConfirmEquipmentSelection();
extern int Frontend_ConfirmPlayerCount();
extern s32 Frontend_ConsumeConfirmationEvent();
extern s32 Frontend_ConsumePauseMenuEvent();
extern s32 Frontend_ConsumePlayModeEvent();
extern s32 Frontend_ConsumeResultsEvent();
extern s32 Frontend_ConsumeTabOptionsEvent();
extern s32 Frontend_CreateCourseOptionsMenu();
extern s32 Frontend_CreateGameOptionsScreen();
extern s32 Frontend_CreateMatchOptions();
extern s32 Frontend_CreatePakProfileScreen();
extern s32 Frontend_CreatePauseConfirmation();
extern s32 Frontend_CreatePauseMenu();
extern s32 Frontend_CreatePlayerCountScreen();
extern s32 Frontend_CreateProfileResetScreen();
extern s32 Frontend_CreateSlotSelectionMenu();
extern s32 Frontend_CreateTimedMenu();
extern s32 Frontend_DecreasePlayerCount();
extern s32 Frontend_DestroyCompactOptionsPage();
extern s32 Frontend_DestroyMatchOptions();
extern s32 Frontend_DestroyMatchResults();
extern s32 Frontend_DestroyPakProfileScreen();
extern s32 Frontend_DestroyPauseMenu();
extern s32 Frontend_DestroyPlayModeMenu();
extern s32 Frontend_DestroyPlayerCountScreen();
extern s32 Frontend_DestroyTabOptionsPage();
extern s32 Frontend_DrawSetupResultPanels();
extern s32 Frontend_ExitMatchOptions();
extern s32 Frontend_FreeEquipmentScreen();
extern s32 Frontend_FreePage67Screen();
extern s32 Frontend_FreeProfileResetScreen();
extern s32 Frontend_HandleCompactOptionsShortcut();
extern s32 Frontend_HandleMatchMenuMessage();
extern s32 Frontend_HandleOptionsPageShortcut();
extern s32 Frontend_HandlePage67Choice();
extern s32 Frontend_HandlePakProfileInput();
extern s32 Frontend_HandlePlayModeShortcut();
extern s32 Frontend_HandleProfileResetConfirm();
extern s32 Frontend_HandleResultsConfirmation();
extern s32 Frontend_HandleTabOptionsShortcut();
extern s32 Frontend_IgnorePage67Event();
extern s32 Frontend_IncreasePlayerCount();
extern s32 Frontend_InitPlayModeMenu();
extern s32 Frontend_PulseProfileResetWidget();
extern s32 Frontend_RefreshMatchSlotsOnZeroEvent();
extern s32 Frontend_RefreshMatchSlotsOnZeroEventAlt();
extern s32 Frontend_ResetMatchOptionOnEvent();
extern int Frontend_ResetNameRepeatOnEvent();
extern s32 Frontend_RestoreEquipmentSelections();
extern s32 Frontend_ResumeMatchOnInput();
extern s32 Frontend_ReturnConfirmationEventZero();
extern s32 Frontend_ReturnMatchOptionsEventZero();
extern s32 Frontend_ReturnPauseEventZero();
extern s32 Frontend_ReturnPauseEventZeroAlt();
extern s32 Frontend_ReturnProfileEventZero();
extern s32 Frontend_ScrollResultsBackward();
extern s32 Frontend_ScrollResultsForward();
extern s32 Frontend_SelectNextEquipmentChoice();
extern s32 Frontend_SelectNextEquipmentColumn();
extern s32 Frontend_SelectNextJoinModel();
extern s32 Frontend_SelectPreviousEquipmentChoice();
extern s32 Frontend_SelectPreviousEquipmentColumn();
extern s32 Frontend_SelectPreviousJoinModel();
extern s32 Frontend_SetPauseMenuInputMode();
extern s32 Frontend_UpdateMatchResultsTransition();
extern s32 Frontend_UpdateOptionsPageExit();
extern s32 Frontend_UpdatePage67Exit();
extern s32 Frontend_UpdatePakScreenExit();
extern s32 Frontend_UpdatePakScreenPanels();
extern s32 Frontend_UpdatePlayModeMenu();
extern s32 Frontend_UpdatePlayerCountScreen();
extern s32 Frontend_UpdateTimedTransition();
extern s32 Frontend_WrapNodePairUsRev1();
extern s32 Join_CycleJoinRequestRank();
extern s32 Join_DestroyJoinOptionsMenu();
extern s32 Join_PulseJoinSelectionHighlight();
extern s32 Join_RequestJoinOptionsExit();
extern s32 Join_RequestJoinOptionsExitAlternate();
extern s32 Join_SelectNextJoinRow();
extern s32 Join_SelectPreviousJoinRow();
extern s32 Menu_AnimateTabOptionsMenu();
extern int Menu_ApplySoundSliders();
extern s32 Menu_BeginSelectionMenuExit();
extern s32 Menu_CancelScrollingChoiceScreen();
extern s32 Menu_CancelSixChoiceMenu();
extern s32 Menu_CancelSoundOptionsScreen();
extern s32 Menu_CancelSoundSliderPopup();
extern s32 Menu_CancelTitleButtonScreen();
extern s32 Menu_ChooseSixChoiceOption();
extern s32 Menu_ConfirmExtraOptions();
extern s32 Menu_ConfirmSoundOptionsScreen();
extern s32 Menu_ConfirmSoundSliderPopup();
extern s32 Menu_ConsumeOptionsTransitionEvent();
extern s32 Menu_ConsumeSelectionMenuEvent();
extern s32 Menu_CreateOptionsImageTransition();
extern s32 Menu_CreateSixChoiceMenu();
extern s32 Menu_CreateSoundOptionsScreen();
extern s32 Menu_CreateSoundSliders();
extern s32 Menu_CreateTitleButtonScreen();
extern s32 Menu_CreateUnlockGatedListScreen();
extern s32 Menu_DestroyExtraOptionsMenu();
extern s32 Menu_DestroyOptionsImageTransition();
extern s32 Menu_DestroyOptionsPage();
extern s32 Menu_DestroySixChoiceMenu();
extern s32 Menu_DrawMenuBlockModel();
extern s32 Menu_DrawOptionsImageTransition();
extern s32 Menu_FinishTabOptionsTransition();
extern s32 Menu_FreeScrollingChoiceScreen();
extern s32 Menu_FreeSoundOptionsScreen();
extern s32 Menu_FreeSoundSliders();
extern s32 Menu_FreeTitleButtonScreen();
extern s32 Menu_HandleExtraOptionsChoice();
extern s32 Menu_HandleNextProfileEvent();
extern s32 Menu_HandleOptionsTransitionRequest();
extern s32 Menu_HandleScrollingChoice();
extern s32 Menu_HandleTitleButtonChoice();
extern s32 Menu_OpenRuleToggleScreen();
extern s32 Menu_PositionSelectionMenuModel();
extern s32 Menu_RenderPlayerCharacterPreviews();
extern s32 Menu_RequestOptionsImageTransition();
extern s32 Menu_SoundOptionsReturnZero();
extern s32 Menu_SoundSliderReturnZero();
extern s32 Menu_StartOptionsImageTransition();
extern s32 Menu_UpdateExtraOptionsMenu();
extern s32 Menu_UpdateScrollingChoiceScreen();
extern s32 Menu_UpdateSixChoiceMenu();
extern s32 Menu_UpdateSoundOptionsScreen();
extern s32 Menu_UpdateTitleButtonScreen();
extern s32 Menu_WrapScrollingChoiceNodes();
extern s32 Menu_WrapTitleButtonScreenNodes();
extern s32 Options_CreateOptionsPage();
extern s32 Options_OpenOptionsScreen();
extern s32 PAKInterface_ActivatePlayerPanelAction();
extern s32 PAKInterface_HandleNextPanelSelection();
extern s32 PAKInterface_HandlePakMenuConfirm();
extern s32 PAKInterface_HandlePlayerPanelBack();
extern s32 PAKInterface_MoveNameCursorBackward();
extern s32 PAKInterface_MoveNameCursorForward();
extern s32 Player_BuildItemLabelList();
extern s32 Player_CancelAlternatePlayerSettingsEntry();
extern s32 Player_CancelPlayerSettingsEntry();
extern s32 Player_ConfirmAlternatePlayerSettingsEntry();
extern s32 Player_ConfirmPlayerSettingsEntry();
extern s32 Player_CreateFourPlayerResults();
extern s32 Player_DrawFourPlayerResults();
extern s32 Player_EmptyAlternateSettingsEntryHook();
extern s32 Player_EmptyAlternateSettingsExitHook();
extern s32 Player_EmptySettingsConfirmHook();
extern s32 Player_EmptySettingsEntryHook();
extern s32 Player_FreeAlternatePlayerSettingsScreen();
extern s32 Player_FreePlayerSettingsScreen();
extern s32 Player_InitPlayerSettingsScreen();
extern s32 Player_SelectNextAlternatePlayerSettingsEntry();
extern s32 Player_SelectNextPlayerSettingsEntry();
extern s32 Player_SelectPreviousAlternatePlayerSettingsEntry();
extern s32 Player_SelectPreviousPlayerSettingsEntry();
extern s32 Player_StartFourPlayerResults();
extern s32 Player_UpdateFourPlayerResults();
extern s32 Player_UpdatePlayerSettingsExit();
extern s32 ProfileReset_ReturnUnhandledEvent();
extern s32 Results_AnimateResultsOptionsScreen();
extern s32 Results_CreateResultsOptionsScreen();
extern s32 Results_RenderResultsOptionsPreview();
extern s32 Results_ShowResultsPlayerModels();
extern s32 ScenarioSetup_BeginSetupConfirmation();
extern s32 ScenarioSetup_CloseSetupScreen();
extern s32 ScenarioSetup_EndSetupInput();
extern s32 ScenarioSetup_OpenResultsScreen();
extern s32 ScenarioSetup_RefreshSetupScreen();
extern s32 ScenarioSetup_ReturnSetupEventZeroAlt();
extern s32 ScenarioSetup_SelectNextCatalogueCategory();
extern s32 ScenarioSetup_SelectNextSetupItem();
extern s32 ScenarioSetup_SelectPreviousCatalogueCategory();
extern s32 ScenarioSetup_SelectPreviousCatalogueItem();
extern s32 ScenarioSetup_UpdateSetupTransition();
extern s32 Selection_ActivateCharacterSelectionMode();
extern s32 Selection_CancelCharacterConfirmation();
extern s32 Selection_DestroyCharacterSelectionMenu();
extern int Selection_HandleCharacterVariantCycle();
extern s32 Selection_ReadSelectionSlot();
extern s32 Selection_ReturnCharacterEventZeroA();
extern s32 Selection_ReturnCharacterEventZeroB();
extern s32 Selection_ReturnCharacterEventZeroC();
extern s32 Selection_ReturnCharacterEventZeroD();
extern s32 SmpOverlay_ConsumePakDialogEvent();
extern s32 SmpOverlay_CreatePakDialog();
extern s32 SmpOverlay_DestroyPakDialog();
extern s32 SmpOverlay_HandlePakDialogChoice();
extern s32 SmpOverlay_ReturnUnhandledPakDialogEvent();
extern int SmpOverlay_TickPakDialog();
extern s32 Timed_DestroyPauseConfirmation();
extern s32 Timed_FinishPauseConfirmationTransition();
extern s32 Timed_SetConfirmationInputMode();
extern s32 Timed_UpdateTimedScreen();
SpawnChoice g_spawnChoiceTableZero[] = {
    {-1, 0},
    {-1, 0},
};
SpawnChoice g_spawnChoiceTableTwo[] = {
    {1701, 1000},
    {1702, 500},
    {1703, 10},
    {-1, 0},
};
SpawnChoice g_spawnChoiceTableThree[] = {
    {1702, 500},
    {1703, 10},
    {-1, 0},
};
SpawnChoice g_spawnChoiceTableFour[] = {
    {1720, 1000},
    {1722, 500},
    {1723, 10},
    {-1, 0},
};
SpawnChoice g_spawnChoiceTableFive[] = {
    {-1, 0},
};
SpawnChoice g_spawnChoiceTableSix[] = {
    {-1, 0},
};
ResidentEventHandlerEntry g_pakDialogEventTable[] = {
    {3592, 29, SmpOverlay_TickPakDialog},
    {3590, 29, SmpOverlay_CreatePakDialog},
    {3587, 29, SmpOverlay_DestroyPakDialog},
    {1, 29, SmpOverlay_HandlePakDialogChoice},
    {2, 29, SmpOverlay_ConsumePakDialogEvent},
    {10, 29, SmpOverlay_ReturnUnhandledPakDialogEvent},
    {0}
};
ResidentEventHandlerEntry g_selectionMenuHandlersTable[] = {
    {3592, 16, Frontend_AnimateSlotSelectionMenu},
    {3591, 16, Menu_PositionSelectionMenuModel},
    {10, 16, Menu_HandleNextProfileEvent},
    {3594, 16, Menu_DrawMenuBlockModel},
    {3590, 16, Frontend_CreateSlotSelectionMenu},
    {3587, 16, Focus_FreeMenuBlock},
    {2, 16, Menu_BeginSelectionMenuExit},
    {1, 16, Menu_ConsumeSelectionMenuEvent},
    {0}
};
ResidentEventHandlerEntry g_joinOptionsEventHandlers[] = {
    {3590, 23, Frontend_CreateCourseOptionsMenu},
    {3587, 23, Join_DestroyJoinOptionsMenu},
    {3592, 23, Join_PulseJoinSelectionHighlight},
    {2, 23, Join_RequestJoinOptionsExitAlternate},
    {1, 23, Join_RequestJoinOptionsExit},
    {7, 23, Frontend_SelectPreviousJoinModel},
    {8, 23, Frontend_SelectNextJoinModel},
    {5, 23, Join_SelectPreviousJoinRow},
    {6, 23, Join_SelectNextJoinRow},
    {10, 23, Join_CycleJoinRequestRank},
    {0}
};
ResidentEventHandlerEntry g_characterSelectionEventTable[] = {
    {3591, 7, Selection_ActivateCharacterSelectionMode},
    {3592, 7, Character_UpdateCharacterPreview},
    {10, 7, Selection_HandleCharacterVariantCycle},
    {3594, 7, Menu_RenderPlayerCharacterPreviews},
    {3590, 7, CCharacterSelection_OpenCharacterSelectionScreen},
    {3587, 7, Selection_DestroyCharacterSelectionMenu},
    {2, 7, Selection_CancelCharacterConfirmation},
    {1, 7, Selection_ReadSelectionSlot},
    {8, 7, Selection_ReturnCharacterEventZeroA},
    {7, 7, Selection_ReturnCharacterEventZeroB},
    {5, 7, Selection_ReturnCharacterEventZeroC},
    {6, 7, Selection_ReturnCharacterEventZeroD},
    {0}
};
ResidentEventHandlerEntry g_extraOptionsEventTable[] = {
    {3592, 28, Menu_UpdateExtraOptionsMenu},
    {3590, 28, Menu_OpenRuleToggleScreen},
    {3587, 28, Menu_DestroyExtraOptionsMenu},
    {2, 28, Menu_ConfirmExtraOptions},
    {1, 28, Menu_HandleExtraOptionsChoice},
    {0}
};
ResidentEventHandlerEntry g_sixChoiceMenuEventTable[] = {
    {3592, 27, Menu_UpdateSixChoiceMenu},
    {3590, 27, Menu_CreateSixChoiceMenu},
    {3587, 27, Menu_DestroySixChoiceMenu},
    {2, 27, Menu_CancelSixChoiceMenu},
    {1, 27, Menu_ChooseSixChoiceOption},
    {0}
};
ResidentEventHandlerEntry g_optionsTransitionEventTable[] = {
    {3590, 25, Menu_CreateOptionsImageTransition},
    {3587, 25, Menu_DestroyOptionsImageTransition},
    {2, 25, Menu_ConsumeOptionsTransitionEvent},
    {1, 25, Menu_RequestOptionsImageTransition},
    {3594, 25, Menu_DrawOptionsImageTransition},
    {3592, 25, Menu_StartOptionsImageTransition},
    {10, 25, Menu_HandleOptionsTransitionRequest},
    {0}
};
ResidentEventHandlerEntry g_gameOptionsEventTable[] = {
    {3592, 4, Frontend_UpdateOptionsPageExit},
    {3590, 4, Options_CreateOptionsPage},
    {3587, 4, Menu_DestroyOptionsPage},
    {2, 4, Frontend_CloseOptionsPage},
    {1, 4, Frontend_HandleOptionsPageShortcut},
    {0}
};
ResidentEventHandlerEntry g_compactOptionsEventTable[] = {
    {3592, 11, Frontend_ActivateCompactOptionsPage},
    {3590, 11, Frontend_CreateGameOptionsScreen},
    {3587, 11, Frontend_DestroyCompactOptionsPage},
    {2, 11, Frontend_CloseCompactOptionsPage},
    {1, 11, Frontend_HandleCompactOptionsShortcut},
    {0}
};
ResidentEventHandlerEntry g_tabOptionsEventTable[] = {
    {3592, 22, Menu_AnimateTabOptionsMenu},
    {3594, 22, Menu_FinishTabOptionsTransition},
    {3590, 22, Options_OpenOptionsScreen},
    {3587, 22, Frontend_DestroyTabOptionsPage},
    {2, 22, Frontend_ConsumeTabOptionsEvent},
    {1, 22, Frontend_HandleTabOptionsShortcut},
    {0}
};
ResidentEventHandlerEntry g_playModeEventTable[] = {
    {3592, 3, Frontend_UpdatePlayModeMenu},
    {3590, 3, Frontend_InitPlayModeMenu},
    {3587, 3, Frontend_DestroyPlayModeMenu},
    {2, 3, Frontend_ConsumePlayModeEvent},
    {1, 3, Frontend_ApplyModeChoice},
    {10, 3, Frontend_HandlePlayModeShortcut},
    {0}
};
ResidentEventHandlerEntry g_trialCatalogueEventTable[] = {
    {3591, 10, Results_ShowResultsPlayerModels},
    {3592, 10, Results_AnimateResultsOptionsScreen},
    {10, 10, CTrialCatalogue_HandleTrialOptionRelease},
    {3594, 10, Results_RenderResultsOptionsPreview},
    {3590, 10, Results_CreateResultsOptionsScreen},
    {3587, 10, CTrialCatalogue_CloseTrialOptionsScreen},
    {2, 10, CTrialCatalogue_ExitTrialCatalogue},
    {1, 10, CTrialCatalogue_ConfirmTrialStage},
    {5, 10, CTrialCatalogue_SelectNeighborTwo},
    {6, 10, CTrialCatalogue_SelectNeighborThree},
    {8, 10, CTrialCatalogue_SelectNeighborZero},
    {7, 10, CTrialCatalogue_SelectNeighborOne},
    {0}
};
ResidentEventHandlerEntry g_trialOptionsEventTable[] = {
    {3591, 15, Results_ShowResultsPlayerModels},
    {3592, 15, Results_AnimateResultsOptionsScreen},
    {10, 15, CTrialCatalogue_HandleTrialOptionRelease},
    {3594, 15, Results_RenderResultsOptionsPreview},
    {3590, 15, Results_CreateResultsOptionsScreen},
    {3587, 15, CTrialCatalogue_CloseTrialOptionsScreen},
    {2, 15, CTrialCatalogue_ExitTrialCatalogue},
    {1, 15, CTrialCatalogue_ConfirmTrialStage},
    {5, 15, CTrialCatalogue_SelectNeighborTwo},
    {6, 15, CTrialCatalogue_SelectNeighborThree},
    {8, 15, CTrialCatalogue_SelectNeighborZero},
    {7, 15, CTrialCatalogue_SelectNeighborOne},
    {0}
};
ResidentEventHandlerEntry g_matchMenuEventTable[] = {
    {3590, 14, Frontend_ClearLoadingHints},
    {2, 14, Frontend_CloseMatchMenu},
    {1, 14, Frontend_HandleMatchMenuMessage},
    {0}
};
ResidentEventHandlerEntry g_matchOptionsEventTable[] = {
    {3590, 21, Frontend_CreateMatchOptions},
    {3587, 21, Frontend_DestroyMatchOptions},
    {3594, 21, Frontend_ReturnMatchOptionsEventZero},
    {2, 21, Frontend_ExitMatchOptions},
    {1, 21, Frontend_ActivateMatchOptionAction},
    {10, 21, Frontend_ResetMatchOptionOnEvent},
    {8, 878, Frontend_RefreshMatchSlotsOnZeroEventAlt},
    {7, 878, Frontend_RefreshMatchSlotsOnZeroEvent},
    {0}
};
ResidentEventHandlerEntry g_scenarioCatalogueEventTable[] = {
    {3592, 20, ScenarioSetup_UpdateSetupTransition},
    {3591, 20, ScenarioSetup_ReturnSetupEventZeroAlt},
    {10, 20, ScenarioSetup_BeginSetupConfirmation},
    {3590, 20, CScenarioSetup_OpenScenarioSetupScreen},
    {3587, 20, ScenarioSetup_CloseSetupScreen},
    {3594, 20, Frontend_DrawSetupResultPanels},
    {2, 20, ScenarioSetup_EndSetupInput},
    {1, 20, ScenarioSetup_RefreshSetupScreen},
    {5, 20, ScenarioSetup_SelectPreviousCatalogueItem},
    {6, 20, ScenarioSetup_SelectNextSetupItem},
    {8, 20, ScenarioSetup_SelectNextCatalogueCategory},
    {7, 20, ScenarioSetup_SelectPreviousCatalogueCategory},
    {0}
};
ResidentEventHandlerEntry g_resultsEventTable[] = {
    {3592, 17, Frontend_HandleResultsConfirmation},
    {3590, 17, ScenarioSetup_OpenResultsScreen},
    {3587, 17, Frontend_DestroyMatchResults},
    {2, 17, Frontend_ConsumeResultsEvent},
    {1, 17, Frontend_ActivateResultsAction},
    {3594, 17, Frontend_UpdateMatchResultsTransition},
    {5, 17, Frontend_ScrollResultsBackward},
    {6, 17, Frontend_ScrollResultsForward},
    {0}
};
ResidentEventHandlerEntry g_playerCountEventTable[] = {
    {3592, 26, Frontend_UpdatePlayerCountScreen},
    {3590, 26, Frontend_CreatePlayerCountScreen},
    {3587, 26, Frontend_DestroyPlayerCountScreen},
    {2, 26, Frontend_CancelPlayerCount},
    {1, 26, Frontend_ConfirmPlayerCount},
    {8, 26, Frontend_IncreasePlayerCount},
    {7, 26, Frontend_DecreasePlayerCount},
    {0}
};
ResidentEventHandlerEntry g_pakProfileHandlersTable[] = {
    {3591, 19, Frontend_ReturnProfileEventZero},
    {3594, 19, Frontend_UpdatePakScreenExit},
    {3592, 19, Frontend_UpdatePakScreenPanels},
    {3590, 19, Frontend_CreatePakProfileScreen},
    {3587, 19, Frontend_DestroyPakProfileScreen},
    {2, 19, PAKInterface_HandlePlayerPanelBack},
    {1, 19, PAKInterface_ActivatePlayerPanelAction},
    {10, 19, Frontend_HandlePakProfileInput},
    {11, 19, Frontend_ResetNameRepeatOnEvent},
    {5, 19, PAKInterface_HandlePakMenuConfirm},
    {6, 19, PAKInterface_HandleNextPanelSelection},
    {8, 19, PAKInterface_MoveNameCursorForward},
    {7, 19, PAKInterface_MoveNameCursorBackward},
    {0}
};
ResidentEventHandlerEntry g_pauseMenuEventTable[] = {
    {3591, 1, Frontend_SetPauseMenuInputMode},
    {3592, 1, Frontend_ReturnPauseEventZeroAlt},
    {3594, 1, Frontend_ReturnPauseEventZero},
    {3590, 1, Frontend_CreatePauseMenu},
    {3587, 1, Frontend_DestroyPauseMenu},
    {1, 1, Frontend_ActivatePauseMenuAction},
    {2, 1, Frontend_ConsumePauseMenuEvent},
    {10, 1, Frontend_ResumeMatchOnInput},
    {0}
};
ResidentEventHandlerEntry g_confirmationMenuEventTable[] = {
    {3591, 31, Timed_SetConfirmationInputMode},
    {3592, 31, Frontend_ReturnConfirmationEventZero},
    {3594, 31, Timed_FinishPauseConfirmationTransition},
    {3590, 31, Frontend_CreatePauseConfirmation},
    {3587, 31, Timed_DestroyPauseConfirmation},
    {1, 31, Timed_UpdateTimedScreen},
    {2, 31, Frontend_ConsumeConfirmationEvent},
    {0}
};
ResidentEventHandlerEntry g_residentActorEventTable[] = {
    {3591, 32, Frontend_ClearPage67ModeFlag},
    {3592, 32, Frontend_IgnorePage67Event},
    {3594, 32, Frontend_UpdatePage67Exit},
    {3590, 32, Frontend_CreateTimedMenu},
    {3587, 32, Frontend_FreePage67Screen},
    {1, 32, Frontend_HandlePage67Choice},
    {2, 32, Frontend_AcknowledgePage67Event},
    {0}
};
ResidentEventHandlerEntry g_playerSettingsEventTable[] = {
    {3591, 5, Player_EmptySettingsEntryHook},
    {3592, 5, Player_UpdatePlayerSettingsExit},
    {3590, 5, Player_InitPlayerSettingsScreen},
    {3587, 5, Player_FreePlayerSettingsScreen},
    {10, 5, Player_EmptySettingsConfirmHook},
    {2, 5, Player_CancelPlayerSettingsEntry},
    {1, 5, Player_ConfirmPlayerSettingsEntry},
    {8, 94, Player_SelectNextPlayerSettingsEntry},
    {7, 94, Player_SelectPreviousPlayerSettingsEntry},
    {0}
};
ResidentEventHandlerEntry g_alternatePlayerSettingsEventTable[] = {
    {3591, 12, Player_EmptyAlternateSettingsEntryHook},
    {3592, 12, Player_EmptyAlternateSettingsExitHook},
    {3590, 12, Player_BuildItemLabelList},
    {3587, 12, Player_FreeAlternatePlayerSettingsScreen},
    {2, 12, Player_CancelAlternatePlayerSettingsEntry},
    {1, 12, Player_ConfirmAlternatePlayerSettingsEntry},
    {8, 454, Player_SelectNextAlternatePlayerSettingsEntry},
    {7, 454, Player_SelectPreviousAlternatePlayerSettingsEntry},
    {0}
};
ResidentEventHandlerEntry g_scrollingChoiceEventTable[] = {
    {3592, 9, Menu_UpdateScrollingChoiceScreen},
    {3590, 9, Menu_CreateUnlockGatedListScreen},
    {3591, 9, Menu_WrapScrollingChoiceNodes},
    {3587, 9, Menu_FreeScrollingChoiceScreen},
    {1, 9, Menu_HandleScrollingChoice},
    {2, 9, Menu_CancelScrollingChoiceScreen},
    {0}
};
ResidentEventHandlerEntry g_titleButtonEventTable[] = {
    {3592, 30, Menu_UpdateTitleButtonScreen},
    {3590, 30, Menu_CreateTitleButtonScreen},
    {3591, 30, Menu_WrapTitleButtonScreenNodes},
    {3587, 30, Menu_FreeTitleButtonScreen},
    {1, 30, Menu_HandleTitleButtonChoice},
    {2, 30, Menu_CancelTitleButtonScreen},
    {0}
};
ResidentEventHandlerEntry g_resultsActorEventTable[] = {
    {3592, 18, Achieve_UpdateResultSelectionMessage},
    {3591, 18, Achieve_ResultScreenReturnZero},
    {3590, 18, Achieve_CreateResultsScreen},
    {3587, 18, CPlayerPreview_CloseSelectionMessageScreen},
    {2, 18, Achieve_AcknowledgeResultsEvent},
    {1, 18, Achieve_HandleResultsMenuChoice},
    {3594, 18, Achieve_UpdateResultsScreen},
    {0}
};
ResidentEventHandlerEntry g_soundOptionsEventTable[] = {
    {3591, 6, Menu_SoundOptionsReturnZero},
    {3592, 6, Menu_UpdateSoundOptionsScreen},
    {3590, 6, Menu_CreateSoundOptionsScreen},
    {3587, 6, Menu_FreeSoundOptionsScreen},
    {2, 6, Menu_CancelSoundOptionsScreen},
    {1, 6, Menu_ConfirmSoundOptionsScreen},
    {0}
};
ResidentEventHandlerEntry g_soundSliderEventTable[] = {
    {3591, 13, Menu_SoundSliderReturnZero},
    {3592, 13, Menu_ApplySoundSliders},
    {3590, 13, Menu_CreateSoundSliders},
    {3587, 13, Menu_FreeSoundSliders},
    {2, 13, Menu_CancelSoundSliderPopup},
    {1, 13, Menu_ConfirmSoundSliderPopup},
    {0}
};
ResidentEventHandlerEntry g_profileResetEventTable[] = {
    {3592, 24, Frontend_PulseProfileResetWidget},
    {3590, 24, Frontend_CreateProfileResetScreen},
    {3587, 24, Frontend_FreeProfileResetScreen},
    {1, 24, ProfileReset_ReturnUnhandledEvent},
    {2, 24, Frontend_AcknowledgeProfileResetEvent},
    {10, 24, Frontend_HandleProfileResetConfirm},
    {0}
};
ResidentEventHandlerEntry g_nodePairMenuEventTable[] = {
    {3590, 33, Frontend_WrapNodePairUsRev1},
    {2, 33, Frontend_CancelNodePairMenu},
    {1, 33, Frontend_UpdateTimedTransition},
    {0}
};
ResidentEventHandlerEntry g_equipmentEventTable[] = {
    {3591, 8, Player_StartFourPlayerResults},
    {3592, 8, Player_UpdateFourPlayerResults},
    {3594, 8, Player_DrawFourPlayerResults},
    {3590, 8, Player_CreateFourPlayerResults},
    {3587, 8, Frontend_FreeEquipmentScreen},
    {10, 8, Frontend_RestoreEquipmentSelections},
    {2, 8, Frontend_CancelEquipmentSelection},
    {1, 8, Frontend_ConfirmEquipmentSelection},
    {7, 30000, Frontend_SelectPreviousEquipmentChoice},
    {5, 30000, Frontend_SelectPreviousEquipmentColumn},
    {8, 30000, Frontend_SelectNextEquipmentChoice},
    {6, 30000, Frontend_SelectNextEquipmentColumn},
    {0}
};
