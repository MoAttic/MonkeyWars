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
    {0}
};
ResidentEventHandlerEntry g_selectionMenuHandlersTable[] = {
    {0}
};
ResidentEventHandlerEntry g_joinOptionsEventHandlers[] = {
    {0}
};
ResidentEventHandlerEntry g_characterSelectionEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_extraOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_sixChoiceMenuEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_optionsTransitionEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_gameOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_compactOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_tabOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_playModeEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_trialCatalogueEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_trialOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_matchMenuEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_matchOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_scenarioCatalogueEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_resultsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_playerCountEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_pakProfileHandlersTable[] = {
    {0}
};
ResidentEventHandlerEntry g_pauseMenuEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_confirmationMenuEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_residentActorEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_playerSettingsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_alternatePlayerSettingsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_scrollingChoiceEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_titleButtonEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_resultsActorEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_soundOptionsEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_soundSliderEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_profileResetEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_nodePairMenuEventTable[] = {
    {0}
};
ResidentEventHandlerEntry g_equipmentEventTable[] = {
    {0}
};
