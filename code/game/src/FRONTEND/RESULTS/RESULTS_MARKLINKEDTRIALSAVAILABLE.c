#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "TYPES.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "ACHIEVE/ACHIEVE.H"

/* Grants unowned unlocks for the completed game using its mode and player kind; an unsigned local carries the globals address before the category value to preserve register scheduling, and the default kind calls the table selector directly. */









extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct GameSettingsModeStatusView)
extern s8 g_activeProfileCharacterSelections[]; /* MIXED: this unit views g_gameSettings as GameSettingsModeStatusView */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_trialCatalogueScreen;
#else
#line 19
extern GUEST_PTR_FIELD(void *) g_trialCatalogueScreen;
#define g_trialCatalogueScreen STORAGE_VIEW(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)
#endif
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);

void Results_MarkLinkedTrialsAvailable(s32 entryIndex) {
    struct GameSettingsModeStatusView *globals;
    struct TableFrontendMarkLinkedTrialsAvailable *table;
    unsigned int category;
    s32 kind;
    s32 value;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    category=GUEST_WORD(unsigned int, &g_gameSettings);
    globals=GUEST_PTR(category, struct GameSettingsModeStatusView *);
#else
#line 31
    category=(unsigned int)&g_gameSettings;
    globals=(struct GameSettingsModeStatusView *)category;
#endif
#line 33
    switch (globals->mode) {
    case 1:
#if __SIZEOF_POINTER__ > 4
        kind = globals->status[GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->player].kind;
#else
#line 35
        kind = globals->status[g_trialCatalogueScreen->player].kind;
#endif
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
#if __SIZEOF_POINTER__ > 4
        kind = g_activeProfileCharacterSelections[GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->player * 150];
#else
#line 51
        kind = g_activeProfileCharacterSelections[g_trialCatalogueScreen->player * 150];
#endif
        table = Achieve_CopyPreset(entryIndex, 0,kind);
#line 53
        goto selected;
        break;
    }
    table = Achieve_CopyPreset(entryIndex, category, kind);
#line 57
selected:
    if ((value = table->first) > 0) {

#if __SIZEOF_POINTER__ > 4
        if (Defs_TestBit(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->owned, value-1) == 0) {
#else
#line 60
        if (Defs_TestBit(g_trialCatalogueScreen->owned, value-1) == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->unlocked, value-1, 1);
#else
#line 61
            Defs_SetBitValue(g_trialCatalogueScreen->unlocked, value-1, 1);
#endif
        }
    }
    for (i = 0; i < 3; i++) {
        if ((value = table->items[i]) > 0) {

#if __SIZEOF_POINTER__ > 4
            if (Defs_TestBit(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->owned, value-1) == 0) {
#else
#line 67
            if (Defs_TestBit(g_trialCatalogueScreen->owned, value-1) == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
                Defs_SetBitValue(GUEST_GET(g_trialCatalogueScreen, struct ScreenFrontendMarkLinkedTrialsAvailable *)->unlocked, value-1, 1);
#else
#line 68
                Defs_SetBitValue(g_trialCatalogueScreen->unlocked, value-1, 1);
#endif
            }
        }
    }
}
