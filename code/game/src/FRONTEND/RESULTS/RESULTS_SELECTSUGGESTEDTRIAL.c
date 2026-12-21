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
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection = g_selectedLevelId;
#else
#line 17
    g_trialCatalogueScreen->selection = g_selectedLevelId;
#endif
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection >= 37) GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection = 0;
#else
#line 18
    if (g_trialCatalogueScreen->selection >= 37) g_trialCatalogueScreen->selection = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    if (Defs_TestBit(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->owned, GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection) != 0) {
#else
#line 19
    if (Defs_TestBit(g_trialCatalogueScreen->owned, g_trialCatalogueScreen->selection) != 0) {
#endif
        state = &g_gameSettings.counters;
        if (state->humanWon != 0) {
            /* The counters alias Game+0x5D8 in every version. */
            { void *whole = (u8 *)state - ((ptrdiff_t)offsetof(Shared_Game, counters)); config = whole; }
            switch (config->controllerMode) {
            case 1:
#if __SIZEOF_POINTER__ > 4
                preset = Achieve_CopyPreset(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection, 0, config->slots[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].kind);
#else
#line 26
                preset = Achieve_CopyPreset(g_trialCatalogueScreen->selection, 0, config->slots[g_trialCatalogueScreen->player].kind);
#endif
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                preset = Achieve_CopyPreset(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection, 1, 0);
#else
#line 29
                preset = Achieve_CopyPreset(g_trialCatalogueScreen->selection, 1, 0);
#endif
                break;
            case 3:
#if __SIZEOF_POINTER__ > 4
                preset = Achieve_CopyPreset(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection, 3, 0);
#else
#line 32
                preset = Achieve_CopyPreset(g_trialCatalogueScreen->selection, 3, 0);
#endif
                break;
            case 4:
#if __SIZEOF_POINTER__ > 4
                preset = Achieve_CopyPreset(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection, 2, 0);
#else
#line 35
                preset = Achieve_CopyPreset(g_trialCatalogueScreen->selection, 2, 0);
#endif
                break;
            default:
#if __SIZEOF_POINTER__ > 4
                preset = Achieve_CopyPreset(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection, 0, g_gameSettings.playerSettings[GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->player].character);
#else
#line 38
                preset = Achieve_CopyPreset(g_trialCatalogueScreen->selection, 0, g_gameSettings.playerSettings[g_trialCatalogueScreen->player].character);
#endif
                break;
            }
            choice = 0;
            if ((value = preset->bytes[1]) > 0) {
                choice = value - 1;
            } else {
                for (i = 0; i < 3; i++) {
                    if ((value = (preset->bytes + i)[2]) > 0) {
                        choice = value - 1;
                        break;
                    }
                }
            }
            if (choice >= 37) choice = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->selection = choice;
#else
#line 53
            g_trialCatalogueScreen->selection = choice;
#endif
        }
    }
}
