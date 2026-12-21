#include <stdint.h>
#include "MENU/BUILD/DEFINITION_DATA.H"
#include "MENU/BUILD/DEFINITION_ROWS.H"

#if defined(VERSION_US_REV1)
extern char Snapshot_BeginProfileSave_PagedAddress[];
extern char Snapshot_BeginProfileLoad_PagedAddress[];
extern char Snapshot_CheckControllerPak_PagedAddress[];
extern char Snapshot_BeginSnapshotSave_PagedAddress[];
extern char Snapshot_BeginBlockLoad_PagedAddress[];
extern char g_menuPaged_Snapshot_SelectNote[];
extern char g_menuPaged_Snapshot_UpdateNoteLabel[];
extern char Snapshot_UpdateSpaceLabel_PagedAddress[];
extern char Snapshot_HandleMenuAction_PagedAddress[];
extern char Snapshot_CloseNoteBrowser_PagedAddress[];
extern char Snapshot_UpdateScoreTitle_PagedAddress[];
extern char Pak_ConfirmProfileOrDeleteNote_PagedAddress[];
extern char Pak_ClosePromptByKind_PagedAddress[];
extern char Pak_ConfirmPendingOperation_PagedAddress[];
extern char Timer_CancelPendingOperation_PagedAddress[];
extern char Timer_CheckMenuPakChange_PagedAddress[];
extern char Timer_CheckChangedMenuChannel_PagedAddress[];
extern char Timer_UpdateManagerStatus_PagedAddress[];
extern char Timer_UpdateManagerChannelLabel_PagedAddress[];
extern char Timer_SetManagerHeading_PagedAddress[];
extern char Timer_EnableAlternatePrompt_PagedAddress[];
extern char Timer_DisableAlternatePrompt_PagedAddress[];
extern char Timer_UpdateAlternatePromptLabel_PagedAddress[];
extern char Timer_UpdatePreviewDepthLabel_PagedAddress[];
extern char Timer_FormatPreviewPageCount_PagedAddress[];
extern char Timer_FormatPreviewValue_PagedAddress[];
extern char Timer_DispatchPreviewHandle_PagedAddress[];
extern char Timer_FormatPreviewDottedTriple_PagedAddress[];
extern char Timer_UpdateAlternateActionLabel_PagedAddress[];
extern char Timer_OpenSelectedPrompt_PagedAddress[];
extern char Timer_EnableProfilePreview_PagedAddress[];
extern char Timer_ClearProfilePreview_PagedAddress[];
extern char Timer_DisablePreviewSelection_PagedAddress[];
extern char Timer_UpdatePreviewKindLabel_PagedAddress[];
extern char Status_FormatRightAlignedPreviewName_PagedAddress[];
extern char Status_UpdateStatusText_PagedAddress[];
extern char Pak_FormatPreviewFourDigitValue_PagedAddress[];
extern char Pak_UpdateProfileActionLabel_PagedAddress[];
extern char Pak_OpenProfileActionPrompt_PagedAddress[];
extern char Pak_SelectPromptKindZero_PagedAddress[];
extern char Pak_SelectPromptKindOne_PagedAddress[];
extern char Pak_SelectPromptKindTwo_PagedAddress[];
extern char Pak_SelectPromptKindThree_PagedAddress[];
extern char Pak_SelectPromptKindFour_PagedAddress[];
extern char Pak_SelectPromptKindFive_PagedAddress[];
extern char Pak_SelectPromptKindSix_PagedAddress[];
extern char Pak_SelectPromptKindSeven_PagedAddress[];
extern char Pak_SelectPromptKindEight_PagedAddress[];
extern char Pak_SelectPromptKindNine_PagedAddress[];
extern char Pak_SelectPromptKindNinePending_PagedAddress[];
extern char Pak_SelectPromptKindTen_PagedAddress[];
extern char Pak_SelectPromptKindEleven_PagedAddress[];
extern char Pak_SelectPromptKindTwelve_PagedAddress[];
extern char Pak_SelectPromptKindThirteen_PagedAddress[];
extern char Pak_SelectPromptKindFourteen_PagedAddress[];
extern char Pak_SelectPromptKindFifteen_PagedAddress[];
extern char Pak_SelectPromptActionHeading_PagedAddress[];
extern char Pak_SelectPromptTextGroupOne_PagedAddress[];
extern char Pak_SelectPromptTextGroupTwo_PagedAddress[];
extern char Pak_SelectPromptTextGroupThree_PagedAddress[];
extern char Pak_SelectPromptTextGroupFour_PagedAddress[];
extern char Pak_SelectPromptTextGroupFive_PagedAddress[];
extern char Pak_SelectModalPromptLabel_PagedAddress[];
extern char Pak_CheckOperationPakChange_PagedAddress[];
extern char Pak_EnableOperationHeading_PagedAddress[];
extern char Pak_DisableOperationHeading_PagedAddress[];
extern char Pak_SelectOperationHeading_PagedAddress[];
extern char Pak_SelectOperationDescription_PagedAddress[];
extern char Pak_FormatOperationChannelLabel_PagedAddress[];
extern char Pak_OpenPakChannel_PagedAddress[];
extern char Pak_OpenPakStatusPrompt_PagedAddress[];
extern char Pak_CancelPakAction_PagedAddress[];
extern char Pak_SelectPakLoadHeading_PagedAddress[];
extern char Pak_CheckPakActionChange_PagedAddress[];
extern char Pak_SelectPakOperationZero_PagedAddress[];
extern char Pak_SelectPakOperationOne_PagedAddress[];
extern char Pak_SelectPakOperationTwo_PagedAddress[];
extern char Pak_SelectPakOperationThree_PagedAddress[];
extern char Pak_SelectPakOperationFour_PagedAddress[];
extern char Pak_SelectPakOperationTextOne_PagedAddress[];
extern char Frontend_SelectPakOperationTextTwo_PagedAddress[];
extern char Frontend_SelectPakOperationTextThree_PagedAddress[];
extern char Frontend_SelectPakOperationTextFour_PagedAddress[];
extern char Frontend_SelectPakOperationTextFive_PagedAddress[];
extern char Frontend_SelectPakConfirmationLabel_PagedAddress[];
extern char Frontend_SelectPakActionLabel_PagedAddress[];
extern char Option_InitializeTwentyItemDefinition_PagedAddress[];
extern char Option_SelectLabelAfterOptionBits_PagedAddress[];
extern char Option_InitializeThirtyThreeItemDefinition_PagedAddress[];
extern char Option_DrawFirstTextItem_PagedAddress[];
extern char Option_UpdateFirstTextItem_PagedAddress[];
extern char Option_SelectFirstTextItem_PagedAddress[];
extern char Option_SelectLocalizedTextItem_PagedAddress[];
extern char Option_SelectPenultimateLocalizedTextItem_PagedAddress[];
extern char Option_SelectLastLocalizedTextItem_PagedAddress[];
extern char Option_UpdateLabelAfterLocalizedText_PagedAddress[];
extern char Option_UpdateLabelAfterOptionBits_PagedAddress[];
extern char Option_ToggleOptionBit0_PagedAddress[];
extern char Option_UpdateOptionBit0Item_PagedAddress[];
extern char Option_ToggleOptionBit1_PagedAddress[];
extern char Option_UpdateOptionBit1Item_PagedAddress[];
extern char Option_ToggleOptionBit2_PagedAddress[];
extern char Option_UpdateOptionBit2Item_PagedAddress[];
extern char Option_ToggleOptionBit3_PagedAddress[];
extern char Option_UpdateOptionBit3Item_PagedAddress[];
extern char Option_ToggleOptionBit4_PagedAddress[];
extern char Option_UpdateOptionBit4Item_PagedAddress[];
extern char Option_ToggleOptionBit5_PagedAddress[];
extern char Option_UpdateOptionBit5Item_PagedAddress[];
extern char Option_ToggleOptionBit6_PagedAddress[];
extern char Option_UpdateOptionBit6Item_PagedAddress[];
extern char Option_ToggleOptionBit7_PagedAddress[];
extern char Option_UpdateOptionBit7Item_PagedAddress[];
extern char Option_ToggleOptionBit8_PagedAddress[];
extern char Option_UpdateOptionBit8Item_PagedAddress[];
extern char Option_ToggleOptionBit9_PagedAddress[];
extern char Option_UpdateOptionBit9Item_PagedAddress[];
extern char Option_ToggleOptionBit10_PagedAddress[];
extern char Option_UpdateOptionBit10Item_PagedAddress[];
extern char Option_ToggleOptionBit11_PagedAddress[];
extern char Option_UpdateOptionBit11Item_PagedAddress[];
extern char Option_ToggleOptionBit12_PagedAddress[];
extern char Option_UpdateOptionBit12Item_PagedAddress[];
extern char Option_ToggleOptionBit13_PagedAddress[];
extern char Option_UpdateOptionBit13Item_PagedAddress[];
extern char Option_ToggleOptionBit14_PagedAddress[];
extern char Option_UpdateOptionBit14Item_PagedAddress[];
extern char Option_ToggleOptionBit15_PagedAddress[];
extern char Option_UpdateOptionBit15Item_PagedAddress[];
extern char Menu_SelectLabelBeforeSessionOptionPage_PagedAddress[];
extern char Menu_HandleSessionOptionPage_PagedAddress[];
extern char CMenuProfile_HasRoundProgress_PagedAddress[];
extern char CMenuProfile_ResetPlayerControllerProfile_PagedAddress[];
extern char CMenuProfile_HasSavedRoundProgress_PagedAddress[];
extern char CMenuProfile_AdjustControllerSelection_PagedAddress[];
extern char CMenuProfile_FormatProfileQuantityLabel_PagedAddress[];
extern char CMenuProfile_ToggleProfileMode_PagedAddress[];
extern char CMenuProfile_SelectLeadLabelItem_PagedAddress[];
extern char CMenuProfile_BindSelectedDebugField_PagedAddress[];
extern char CMenuProfile_SelectLabelAfterModeToggle_PagedAddress[];
extern char CMenuProfile_UpdateProfileModeLabel_PagedAddress[];
extern char CMenuProfile_EnableOwnerControllerPak_PagedAddress[];
extern char CMenuProfile_EnableControllerPakAndClearState_PagedAddress[];
extern char CMenuProfile_HasProfileRoundProgress_PagedAddress[];
extern char CMenuProfile_OpenTimedPlayerDialog_PagedAddress[];
extern char CMenuProfile_UpdateTimedPlayerDialogItem_PagedAddress[];
extern char CMenuProfile_UpdatePlayerModelItem_PagedAddress[];
extern char CMenuProfile_HasDialogRoundProgress_PagedAddress[];
extern char CMenuProfile_OpenPrimaryPlayerDialog_PagedAddress[];
extern char CMenuProfile_OpenAlternatePlayerDialog_PagedAddress[];
extern char Initial_ToggleMenuRowOption_PagedAddress[];
extern char Confirming_SelectToggleRowText_PagedAddress[];
extern char Snapshot_RestoreSaveBlock_PagedAddress[];
extern char Initial_SelectMenuRowLabelItem_PagedAddress[];
extern char Initial_ProbeMenuControllerPak_PagedAddress[];
extern char Initial_EnableMenuControllerPak_PagedAddress[];
extern char Initial_OpenDialogWithControllerPak_PagedAddress[];
extern char Initial_OpenDialogAfterTimerReset_PagedAddress[];
extern char Initial_RequestTransitionWithPakDisabled_PagedAddress[];
extern char Initial_SelectInitialController_PagedAddress[];
extern char Initial_UpdateMultiplayerAvailability_PagedAddress[];
extern char Initial_OpenLocalPlayerSetup_PagedAddress[];
extern char Initial_SelectThirdTrailingLabelItem_PagedAddress[];
extern char Initial_SelectFirstTrailingLabelItem_PagedAddress[];
extern char Initial_SelectSecondTrailingLabelItem_PagedAddress[];
extern char Initial_OpenTrackPreviewMenu_PagedAddress[];
extern char Multi_CompleteGameOverDelay_PagedAddress[];
extern char Multi_DecreaseGameOverTimer_PagedAddress[];
extern char CMenuProfile_UpdatePlayerAnimationChoice_PagedAddress[];
extern char g_menuPaged_Menu_DrawMenuOptionSprite[];
extern char Menu_DrawMenuModel_PagedAddress[];
extern char g_menuPaged_Menu_DrawMenuEntries[];
extern char g_menuPaged_Menu_DrawMenuItemLabel[];
extern char g_menuPaged_Menu_DrawLocalizedMenuItemText[];
extern char g_menuPaged_Menu_TryCreateMenu[];

#line 180
struct {
    unsigned int parameter1;
    MenuBuildItemRow items1[1];
    short type1;
    unsigned short reserved021;
    unsigned int flags1;
    short x1;
    short y1;
    unsigned char red1;
    unsigned char green1;
    unsigned char blue1;
    unsigned char alpha1;
    int resource1;
    uintptr_t resourceCallback1;
    uintptr_t callback1;
    uintptr_t initializeCallback1;
} g_menuItemFragment12 = {
    0x00000000,
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7738, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
    },
    0x0000,
    0x0000,
    0x00011001,
    0x0000,
    0x0000,
    0x00,
    0x00,
    0xFF,
    0x01,
    0x800D773C,
    (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel,
    (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel,
    (uintptr_t)g_menuPaged_Snapshot_SelectNote,
};
#line 215

#line 216
struct {
    unsigned int parameter1;
    MenuBuildItemRow items1[8];
    MenuBuildDefinitionRow definitions1[5];
    MenuBuildItemRow items2[10];
    MenuBuildDefinitionRow definitions2[2];
    MenuBuildItemRow items3[9];
    MenuBuildDefinitionRow definitions3[3];
    MenuBuildItemRow items4[8];
    MenuBuildDefinitionRow definitions4[17];
    MenuBuildItemRow items5[8];
    MenuBuildDefinitionRow definitions5[2];
    MenuBuildItemRow items6[8];
    MenuBuildDefinitionRow definitions6[5];
} g_menuPakOptionsData = {
    0x00000000,
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7740, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7744, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7748, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D774C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7750, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0003, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Snapshot_UpdateSpaceLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x000A, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdateManagerChannelLabel_PagedAddress, (uintptr_t)Snapshot_HandleMenuAction_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0004, 0x00, 0x00, 0xFF, 0x01, 0x800D7778, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_SetManagerHeading_PagedAddress, (uintptr_t)Snapshot_CloseNoteBrowser_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044EDA0, 0x0016, 0x0000, (uintptr_t)Snapshot_BeginProfileLoad_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Timer_CheckMenuPakChange_PagedAddress, 0x0015, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044EDA0, 0x0016, 0x0000, (uintptr_t)Snapshot_BeginProfileSave_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Timer_CheckMenuPakChange_PagedAddress, 0x0014, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044EDA0, 0x0016, 0x0000, (uintptr_t)Snapshot_BeginBlockLoad_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Timer_CheckChangedMenuChannel_PagedAddress, 0x0015, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044EDA0, 0x0016, 0x0000, (uintptr_t)Snapshot_BeginSnapshotSave_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Timer_CheckChangedMenuChannel_PagedAddress, 0x0014, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044EDA0, 0x0016, 0x0000, (uintptr_t)Snapshot_CheckControllerPak_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Timer_UpdateManagerStatus_PagedAddress, 0x0014, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x90000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000801, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D77CC, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdateAlternatePromptLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0014, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_DispatchPreviewHandle_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D77E8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_FormatPreviewDottedTriple_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x000A, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdatePreviewDepthLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D77E0, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_FormatPreviewPageCount_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D77E4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_FormatPreviewValue_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0014, 0x00, 0x00, 0xFF, 0x01, 0x800D7810, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdateAlternateActionLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010040, 0x007D, 0x000A, 0x00, 0x01, 0x00, 0x00, 0x800D7A90, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Snapshot_RestoreSaveBlock_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024040, 0x000A, 0x0000, 0xFF, 0x00, 0x00, 0x00, 0x800D7A94, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Timer_OpenSelectedPrompt_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044F16C, 0x000A, 0x0000, (uintptr_t)Timer_EnableAlternatePrompt_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0008, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F16C, 0x000A, 0x0000, (uintptr_t)Timer_DisableAlternatePrompt_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0009, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x90000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D77EC, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdatePreviewKindLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0032, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Status_FormatRightAlignedPreviewName_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0002, 0x00, 0x00, 0xFF, 0x01, 0x800D7804, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Status_UpdateStatusText_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0002, 0x00, 0x00, 0xFF, 0x01, 0x800D7808, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_FormatPreviewFourDigitValue_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0002, 0x00, 0x00, 0xFF, 0x01, 0x800D780C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Snapshot_UpdateScoreTitle_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0010, 0x00, 0x00, 0xFF, 0x01, 0x800D7810, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_UpdateProfileActionLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010040, 0x007D, 0x000A, 0x00, 0x01, 0x00, 0x00, 0x800D7A90, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Pak_ConfirmProfileOrDeleteNote_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024040, 0x000A, 0x0000, 0xFF, 0x00, 0x00, 0x00, 0x800D7A94, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Pak_OpenProfileActionPrompt_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044F31C, 0x0009, 0x0000, (uintptr_t)Timer_EnableProfilePreview_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F31C, 0x0009, 0x0000, (uintptr_t)Timer_ClearProfilePreview_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0008, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F31C, 0x0009, 0x0000, (uintptr_t)Timer_DisablePreviewSelection_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0008, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x90000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptActionHeading_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x001E, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptTextGroupOne_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptTextGroupTwo_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptTextGroupThree_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptTextGroupFour_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPromptTextGroupFive_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0019, 0x00, 0x00, 0xFF, 0x01, 0x800D7824, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectModalPromptLabel_PagedAddress, (uintptr_t)Pak_ClosePromptByKind_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindZero_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindOne_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindTwo_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindThree_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindFour_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindFive_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindSix_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindSeven_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindEight_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindNine_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindNinePending_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindTen_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindEleven_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindTwelve_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindFifteen_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindThirteen_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F4CC, 0x0008, 0x0000, (uintptr_t)Pak_SelectPromptKindFourteen_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x90000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D796C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0028, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectOperationHeading_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectOperationDescription_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_FormatOperationChannelLabel_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0014, 0x00, 0x00, 0xFF, 0x01, 0x800D7988, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Pak_OpenPakChannel_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D798C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Pak_OpenPakStatusPrompt_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPakLoadHeading_PagedAddress, (uintptr_t)Pak_CancelPakAction_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044F850, 0x0008, 0x0000, (uintptr_t)Pak_EnableOperationHeading_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckOperationPakChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F850, 0x0008, 0x0000, (uintptr_t)Pak_DisableOperationHeading_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckOperationPakChange_PagedAddress, 0x0005, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x90000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000801, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Pak_SelectPakOperationTextOne_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0023, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakOperationTextTwo_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0004, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakOperationTextThree_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0004, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakOperationTextFour_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0004, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakOperationTextFive_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00012001, 0x0000, 0x0023, 0x00, 0x00, 0xFF, 0x01, 0x800D7A08, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakConfirmationLabel_PagedAddress, (uintptr_t)Pak_ConfirmPendingOperation_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00012001, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7A0C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Frontend_SelectPakActionLabel_PagedAddress, (uintptr_t)Timer_CancelPendingOperation_PagedAddress, 0x00000000 },
    },
    {
        { 0x0044F9B8, 0x0008, 0x0000, (uintptr_t)Pak_SelectPakOperationZero_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckPakActionChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F9B8, 0x0008, 0x0000, (uintptr_t)Pak_SelectPakOperationOne_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckPakActionChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F9B8, 0x0008, 0x0000, (uintptr_t)Pak_SelectPakOperationTwo_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckPakActionChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F9B8, 0x0008, 0x0000, (uintptr_t)Pak_SelectPakOperationThree_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckPakActionChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x0044F9B8, 0x0008, 0x0000, (uintptr_t)Pak_SelectPakOperationFour_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Pak_CheckPakActionChange_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
};
#line 342

unsigned int g_GMenucheatcodedataEncodedWordsBlock2[1] = { 0x00010201 };

struct MenuCheatCodeData g_menuCheatCodeData[12] = {
    { 0x800E21AC, 0x800D7AE0, 0x00000020, 0x00000001 },
    { 0x800E219C, 0x800D7AE8, 0x00000080, 0x00000001 },
    { 0x800E2194, 0x800D7AEC, 0x00000100, 0x00000001 },
    { 0x800E2188, 0x800D7AE4, 0x00000040, 0x00000001 },
    { 0x800E217C, 0x800D7AF0, 0x00000200, 0x00000001 },
    { 0x800E2168, 0x800D7AF4, 0x00000400, 0x00000001 },
    { 0x800E215C, 0x800D7AF8, 0x00000800, 0x00000001 },
    { 0x800E2154, 0x800D7AFC, 0x00001000, 0x00000001 },
    { 0x800E2148, 0x800D7B04, 0x00004000, 0x00000001 },
    { 0x800E213C, 0x800D7B08, 0x00008000, 0x00000001 },
    { 0x800E2124, 0x800E5CDC, 0xFFFFFFFF, 0x00000001 },
    { 0x800E2110, 0x800E5CF8, 0x0400C7E0, 0x00000001 },
};

#line 360
struct {
    MenuBuildItemRow items1[33];
    MenuBuildDefinitionRow definitions1[1];
    MenuBuildItemRow items2[20];
    MenuBuildDefinitionRow definitions2[1];
} g_menuPakOptionsDataPart3 = {
    {
        { 0x0001, 0x0000, 0x50000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7AA4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00210041, 0x0000, 0x0014, 0x00, 0x00, 0xFF, 0x01, 0x800E5CC4, (uintptr_t)Option_DrawFirstTextItem_PagedAddress, (uintptr_t)Option_UpdateFirstTextItem_PagedAddress, (uintptr_t)Option_SelectFirstTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010050, 0x0050, 0x0014, 0x06, 0x01, 0xFF, 0x07, 0x800D7E48, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xFE, 0x07, 0x800D7E50, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xFD, 0x07, 0x800D7E58, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xFC, 0x07, 0x800D7E60, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xFB, 0x07, 0x800D7E68, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xFA, 0x07, 0x800D7E70, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0xFA, 0xF9, 0x07, 0x800D7E78, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010050, 0x0050, 0x0008, 0x06, 0x01, 0xF9, 0x07, 0x800D7E80, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7E88, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7E90, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7E98, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EA0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EA8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0xFA, 0xF9, 0x07, 0x800D7EB0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010050, 0x0050, 0x0008, 0x06, 0x01, 0xF9, 0x07, 0x800D7EB8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EC0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EC8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7ED0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7ED8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EE0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0xFA, 0xF9, 0x07, 0x800D7EE8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010050, 0x0050, 0x0008, 0x06, 0x01, 0xF9, 0x08, 0x800D7EF0, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x07, 0x800D7EF8, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x06, 0x800D7F00, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x05, 0x800D7F08, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x04, 0x800D7F10, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0x01, 0xF9, 0x03, 0x800D7F70, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectPenultimateLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00024050, 0x0008, 0x0000, 0xFF, 0xFA, 0xF9, 0x02, 0x800D7F78, (uintptr_t)g_menuPaged_Menu_DrawLocalizedMenuItemText, 0x00000000, (uintptr_t)Option_SelectLastLocalizedTextItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0014, 0x00, 0x00, 0x00, 0x00, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateLabelAfterLocalizedText_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00310201, 0x0000, 0x0018, 0x00, 0x00, 0xFE, 0xE2, 0x800D7AB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)g_menuPaged_Menu_TryCreateMenu, 0x00000000 },
    },
    {
        { 0x0044FC50, 0x0021, 0x0000, (uintptr_t)Option_InitializeThirtyThreeItemDefinition_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0002, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x50000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7A98, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7B3C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit0Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit0_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B44, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit1Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit1_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B4C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit2Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit2_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B54, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit3Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit3_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B5C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit4Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit4_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B64, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit5Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit5_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B6C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit6Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit6_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B7C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit8Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit8_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B74, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit7Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit7_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B84, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit9Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit9_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B8C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit10Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit10_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B94, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit11Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit11_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7B9C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit12Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit12_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7BA4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit13Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit13_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7BAC, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit14Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit14_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7BB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateOptionBit15Item_PagedAddress, (uintptr_t)Option_ToggleOptionBit15_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Option_UpdateLabelAfterOptionBits_PagedAddress, (uintptr_t)Option_SelectLabelAfterOptionBits_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00000201, 0x0000, 0x00C0, 0x00, 0x00, 0xFF, 0x01, 0x800D7AB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)g_menuPaged_Menu_TryCreateMenu, 0x00000000 },
    },
    {
        { 0x00450118, 0x0014, 0x0000, (uintptr_t)Option_InitializeTwentyItemDefinition_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0013, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
};
#line 430

unsigned int g_GMenucheatcodedataEncodedWordsBlock3[1] = {
    0x00000000,
};

#line 435
struct {
    MenuBuildItemRow items1[3];
    MenuBuildDefinitionRow definitions1[1];
    MenuBuildItemRow items2[8];
    MenuBuildDefinitionRow definitions2[1];
    MenuBuildItemRow items3[5];
    MenuBuildDefinitionRow definitions3[1];
} g_menuPakOptionsDataPart5 = {
    {
        { 0x0000, 0x0000, 0x00000021, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7AB8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0028, 0x00, 0x00, 0xFF, 0x01, 0x800D7A90, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Menu_SelectLabelBeforeSessionOptionPage_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7A94, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Menu_HandleSessionOptionPage_PagedAddress, 0x00000000 },
    },
    {
        { 0x00450410, 0x0003, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0001, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D7698, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D769C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D76A0, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D76A4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D76A8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D76AC, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x800D76B0, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x800D7694, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)CMenuProfile_ResetPlayerControllerProfile_PagedAddress, 0x00000000 },
    },
    {
        { 0x004504A0, 0x0008, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)CMenuProfile_HasRoundProgress_PagedAddress, 0x0007, 0x0000, 0x0000, 0x0000, 0x00450698 },
    },
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x02, 0x800D7668, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)CMenuProfile_SelectLeadLabelItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010101, 0x0000, 0x0008, 0x00, 0x00, 0x00, 0x00, 0x800D766C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)CMenuProfile_BindSelectedDebugField_PagedAddress, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0008, 0x00, 0x00, 0xFE, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)CMenuProfile_FormatProfileQuantityLabel_PagedAddress, (uintptr_t)CMenuProfile_AdjustControllerSelection_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00411001, 0x0000, 0x0002, 0x00, 0x00, 0xFF, 0x01, 0x800D7688, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)CMenuProfile_UpdateProfileModeLabel_PagedAddress, (uintptr_t)CMenuProfile_ToggleProfileMode_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0x0005, 0x00, 0x00, 0xFF, 0x01, 0x800D7694, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)CMenuProfile_SelectLabelAfterModeToggle_PagedAddress, 0x00000000 },
    },
    {
        { 0x004505E4, 0x0005, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)CMenuProfile_HasSavedRoundProgress_PagedAddress, 0x0004, 0x0000, 0x0000, 0x0000, 0x00450758 },
    },
};
#line 475

unsigned int g_GMenucheatcodedataEncodedWordsBlock4[12] = {
    0x00000460, 0x0000000B, 0x00000000, 0x00000000, 0xC2480000, 0xC4610000, 0x40000000, 0x40000000,
    0x40000000, 0x00000032, 0x00000050, 0x3DB2B8C4,
};

#line 481
struct {
    MenuBuildItemRow items1[3];
    MenuBuildDefinitionRow definitions1[2];
    MenuBuildItemRow items2[4];
    MenuBuildDefinitionRow definitions2[1];
} g_menuPakOptionsDataPart7 = {
    {
        { 0x0001, 0x0000, 0x30000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000387, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0003, 0x0000, 0x00410021, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x004506BC, (uintptr_t)Menu_DrawMenuModel_PagedAddress, (uintptr_t)CMenuProfile_UpdatePlayerModelItem_PagedAddress, (uintptr_t)CMenuProfile_UpdatePlayerAnimationChoice_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0019, 0x00, 0x00, 0xFF, 0x01, 0x800D7664, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)CMenuProfile_UpdateTimedPlayerDialogItem_PagedAddress, (uintptr_t)CMenuProfile_OpenTimedPlayerDialog_PagedAddress, 0x00000000 },
    },
    {
        { 0x004506EC, 0x0003, 0x0000, (uintptr_t)CMenuProfile_EnableOwnerControllerPak_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)CMenuProfile_HasProfileRoundProgress_PagedAddress, 0x0001, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x004506EC, 0x0003, 0x0000, (uintptr_t)CMenuProfile_EnableControllerPakAndClearState_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)CMenuProfile_HasProfileRoundProgress_PagedAddress, 0x0001, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x30000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000387, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D76B8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010101, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D76BC, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)CMenuProfile_OpenPrimaryPlayerDialog_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010101, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D76C0, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)CMenuProfile_OpenAlternatePlayerDialog_PagedAddress, 0x00000000 },
    },
    {
        { 0x004507A0, 0x0004, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)CMenuProfile_HasDialogRoundProgress_PagedAddress, 0x0002, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
};
#line 506

float g_cheatMenuAnimationStepSamples[16] = {
    -0.5f, -0.4f, -0.3f, -0.2f, -0.1f, 0.0f,
    0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f,
    0.7f, 0.8f, 0.9f, 1.0f,
};

#line 513
struct {
    MenuBuildItemRow items1[11];
    MenuBuildDefinitionRow definitions1[1];
    MenuBuildItemRow items2[4];
    MenuBuildDefinitionRow definitions2[1];
    MenuBuildItemRow items3[5];
    MenuBuildDefinitionRow definitions3[2];
    MenuBuildItemRow items4[1];
    MenuBuildDefinitionRow definitions4[1];
    MenuBuildItemRow items5[7];
    MenuBuildDefinitionRow definitions5[1];
} g_menuPakOptionsDataPart9 = {
    {
        { 0x0001, 0x0000, 0x10000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000201, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7D3C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x001E, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00410041, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7E14, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Confirming_SelectToggleRowText_PagedAddress, (uintptr_t)Initial_ToggleMenuRowOption_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010201, 0x0000, 0x002D, 0x00, 0x00, 0xFF, 0x01, 0x800D7AB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)g_menuPaged_Menu_TryCreateMenu, 0x00000000 },
    },
    {
        { 0x00450894, 0x000B, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x000A, 0x0000, 0x0000, 0x0000, 0x00450AD4 },
    },
    {
        { 0x0001, 0x0000, 0x10000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7C90, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7D3C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_SelectMenuRowLabelItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010201, 0x0000, 0x0038, 0x00, 0x00, 0xFF, 0x01, 0x800D7AB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)g_menuPaged_Menu_TryCreateMenu, 0x00000000 },
    },
    {
        { 0x00450A44, 0x0004, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0002, 0x0000, 0x0000, 0x0000, 0x00450D38 },
    },
    {
        { 0x0001, 0x0000, 0x10000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000021, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D7C80, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0036, 0x00, 0x00, 0xFF, 0x01, 0x800D7C84, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_OpenDialogWithControllerPak_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x0004, 0x00, 0x00, 0xFF, 0x01, 0x800D7C88, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_OpenDialogAfterTimerReset_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010201, 0x0000, 0x0049, 0x00, 0x00, 0xFF, 0x01, 0x800D765C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_RequestTransitionWithPakDisabled_PagedAddress, 0x00000000 },
    },
    {
        { 0x00450AF8, 0x0005, 0x0000, (uintptr_t)Initial_ProbeMenuControllerPak_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0002, 0x0000, 0x0000, 0x0000, 0x00000000 },
        { 0x00450AF8, 0x0005, 0x0000, (uintptr_t)Initial_EnableMenuControllerPak_PagedAddress, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0002, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
    {
        { 0x0001, 0x0000, 0x10000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
    },
    {
        { 0x00450BF4, 0x0001, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0002, 0x0000, 0x0000, 0x0000, 0x00450D38 },
    },
    {
        { 0x0001, 0x0000, 0x10000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000384, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00000081, 0x0000, 0x001E, 0x00, 0x00, 0xFF, 0x01, 0x800D7C80, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_SelectInitialController_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7C8C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Initial_UpdateMultiplayerAvailability_PagedAddress, (uintptr_t)Initial_OpenLocalPlayerSetup_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7AA4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_SelectFirstTrailingLabelItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7DA8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_SelectSecondTrailingLabelItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7DA4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_SelectThirdTrailingLabelItem_PagedAddress, 0x00000000 },
        { 0x0000, 0x0000, 0x00010081, 0x0000, 0x000C, 0x00, 0x00, 0xFF, 0x01, 0x800D7DB4, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, (uintptr_t)Initial_OpenTrackPreviewMenu_PagedAddress, 0x00000000 },
    },
    {
        { 0x00450C3C, 0x0007, 0x0000, 0x00000000, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, 0x00000000, 0x0001, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
};
#line 580

unsigned int g_GMenucheatcodedataEncodedWords[1] = {
    0x00000000,
};

#line 585
struct {
    MenuBuildItemRow items1[2];
    MenuBuildDefinitionRow definitions1[1];
} g_menuPakOptionsDataPart11 = {
    {
        { 0x0001, 0x0000, 0x00000000, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x00000064, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00000089, 0x0000, 0x0028, 0x00, 0x00, 0x00, 0x00, 0x800D7F80, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Multi_DecreaseGameOverTimer_PagedAddress, 0x00000000, 0x00000000 },
    },
    {
        { 0x00450D60, 0x0002, 0x0000, 0x0043EF20, 0x00000000, (uintptr_t)g_menuPaged_Menu_DrawMenuEntries, (uintptr_t)Multi_CompleteGameOverDelay_PagedAddress, 0x0001, 0x0000, 0x0000, 0x0000, 0x00000000 },
    },
};
#line 597

unsigned int g_GMenucheatcodedataEncodedWordsBlock1[1] = {
    0x00020000,
};

#line 602
struct {
    MenuBuildItemRow items1[3];
    short type1;
    unsigned short reserved021;
    unsigned int flags1;
    short x1;
    short y1;
} g_menuPakOptionsDataPart13 = {
    {
        { 0x0001, 0x0000, 0x50000000, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x00000385, (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x08000801, 0x0000, 0x0008, 0x00, 0x00, 0xFF, 0x01, 0x800D76F8, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00010080, 0x0023, 0x0016, 0x00, 0x00, 0x00, 0x00, 0x800D7E1C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, 0x00000000, 0x00000000, 0x00000000 },
    },
    0x0001,
    0x0000,
    0x00024010,
    0x0003,
    0x0000,
};
#line 621
#endif
