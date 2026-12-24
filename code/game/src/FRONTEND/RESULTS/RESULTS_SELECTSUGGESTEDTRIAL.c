#include "TYPES.H"
#include <stddef.h>
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "ACHIEVE/ACHIEVE.H"

extern s32 Defs_TestBit(void *bitArray, s32 index);
void Results_SelectSuggestedTrial(void) {
    CGameStatus *state;
    Shared_Game *config;
    Preset *preset;
    s32 value, choice, i;
    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = g_selectedLevelId;
    if (((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection >= 37) ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = 0;
    if (Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection) != 0) {
        state = &g_gameSettings.counters;
        if (state->humanWon != 0) {
            /* The counters alias Game+0x5D8 in every version. */
            { void *whole = (u8 *)state - ((ptrdiff_t)offsetof(Shared_Game, counters)); config = whole; }
            switch (config->controllerMode) {
            case 1:
                preset = Achieve_CopyPreset(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection, 0, config->playerSettings[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].character);
                break;
            case 2:
                preset = Achieve_CopyPreset(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection, 1, 0);
                break;
            case 3:
                preset = Achieve_CopyPreset(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection, 3, 0);
                break;
            case 4:
                preset = Achieve_CopyPreset(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection, 2, 0);
                break;
            default:
                preset = Achieve_CopyPreset(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection, 0, g_gameSettings.playerSettings[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->player].character);
                break;
            }
            choice = 0;
            if ((value = preset->header[0]) > 0) {
                choice = value - 1;
            } else {
                for (i = 0; i < 3; i++) {
                    if ((value = preset->header[i + 1]) > 0) {
                        choice = value - 1;
                        break;
                    }
                }
            }
            if (choice >= 37) choice = 0;
            ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = choice;
        }
    }
}
