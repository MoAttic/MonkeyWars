#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "TYPES.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "ACHIEVE/ACHIEVE.H"

/* Grants unowned unlocks for the completed game using its mode and player kind; an unsigned local carries the globals address before the category value to preserve register scheduling, and the default kind calls the table selector directly. */









extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct GameSettingsModeStatusView)

#include "COMMON/PROFILE_FIELDS.H"
#define g_activeProfileCharacterSelections ((s8 *)(SettingsStorage() + 0x150))
 /* MIXED: this unit views g_gameSettings as GameSettingsModeStatusView */
extern void *g_trialCatalogueScreen;
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);

void Results_MarkLinkedTrialsAvailable(s32 entryIndex) {
    struct GameSettingsModeStatusView *globals;
    struct TableFrontendMarkLinkedTrialsAvailable *table;
    unsigned int category;
    s32 kind;
    s32 value;
    s32 i;

    globals = &g_gameSettings;
#line 33
    switch (globals->mode) {
    case 1:
        kind = globals->status[((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->player].kind;
        category = 0;
        break;
    case 2:
        category = 1;
        kind = 0;
        break;
    case 3:
        category = 3;
        kind = 0;
        break;
    case 4:
        category = 2;
        kind = 0;
        break;
    default:
        kind = g_activeProfileCharacterSelections[((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->player * 150];
        table = Achieve_CopyPreset(entryIndex, 0,kind);
#line 53
        goto selected;
        break;
    }
    table = Achieve_CopyPreset(entryIndex, category, kind);
#line 57
selected:
    if ((value = table->first) > 0) {

        if (Defs_TestBit(((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->owned, value-1) == 0) {
            Defs_SetBitValue(((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->unlocked, value-1, 1);
        }
    }
    for (i = 0; i < 3; i++) {
        if ((value = table->items[i]) > 0) {

            if (Defs_TestBit(((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->owned, value-1) == 0) {
                Defs_SetBitValue(((struct ScreenFrontendMarkLinkedTrialsAvailable *)(g_trialCatalogueScreen))->unlocked, value-1, 1);
            }
        }
    }
}
