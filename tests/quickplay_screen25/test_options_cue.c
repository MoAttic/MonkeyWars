/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen 25 confirms a match over scenario setup and a trial over the trial catalogue, and it takes no options shortcut.
 * The real confirm code of both screens runs: in the Enhanced edition each hides the OPTIONS cue its screen keeps (setup
 * group 780, the catalogue's group 337), which the cartridge leaves dimmed under the prompt. A confirm with no setup open
 * is a named stop. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* The game's headers are written for the game's own flags, which allow their pointer conversions. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "TYPES.H"
#pragma GCC diagnostic pop

extern void ScenarioSetup_HideOptionsCue(void);
extern s32 CTrialCatalogue_ConfirmTrialStage(void);
extern s32 CTrialCatalogue_HandleTrialOptionRelease(void *first, void *second, u32 event, s32 value);
extern int Frontend_TrialPointerIndex(const Element *element);
extern int Frontend_TrialPointerSelect(int index);

#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_setupScreen;
N64cGuestPtr g_trialCatalogueScreen;
static const void *guest_table[16];
static unsigned guest_table_count;
void *n64c_guest_pointer(u32 word)
{
    if (word < 0x80010000u || (word & 3u)) return NULL;
    const unsigned idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
#else
#undef g_setupScreen
void *g_setupScreen;
ResultsOptionsScreen *g_trialCatalogueScreen;
#endif
struct ResultsOptionEntry g_trialCatalogueStages[64];
Shared_Game g_gameSettings;

static const char *stopped;
long long n64c_boot_missing(const char *symbol)
{
    stopped = symbol;
    return 0;
}

static const void *hidden;
static s32 hidden_value = -1;
void Widget_SetWidgetFlag08(SlotSelectionWidget *widget, s32 value)
{
    hidden = widget;
    hidden_value = value;
}

static s32 stage_kind = -1, stage_arena = -1, choice = -1;
static int handled_count;
static s32 last_sound = -1;
void Random_SetSelectedStage(s32 kind, s32 arena)
{
    stage_kind = kind;
    stage_arena = arena;
}
void Random_SetMenuChoiceResult(s32 result) { choice = result; }
void MarkMenuEventHandled(void) { ++handled_count; }
void Results_HideTrialCatalogueWidgets(void) {}
s32 Defs_TestBit(void *bits, s32 index)
{
    const u8 *b = bits;
    return (b[index >> 3] >> (index & 7)) & 1;
}
MenuWidget *Node_FindWidgetByResourceId(void *root, s32 id) { (void)root; (void)id; return NULL; }
void Results_RefreshTrialSelectionLabel(void) {}
void Results_ShowTrialPreviewBanner(void) {}
void Results_UpdateResultsHeading(void) {}
void Results_RefreshTrialCharacterPreview(void) {}
s32 SoundElement_PlayFlatSound(s32 id) { last_sound = id; return 0; }

int main(void)
{
    static SetupScreen setup;
    static ResultsOptionsScreen catalogue;
    static char setup_cue[64];
    static MenuWidget catalogue_cue;
    static Widget cue_child, other_widget;

    /* No setup screen: a named stop and nothing hidden. */
    ScenarioSetup_HideOptionsCue();
    assert(stopped && !strcmp(stopped, "the options cue requires scenario setup") && !hidden);

    /* Setup's confirm into Screen 25 hides the cue setup keeps, group 780. */
    stopped = NULL;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(setup.widget30C, setup_cue);
    GUEST_SET(g_setupScreen, &setup);
#else
    setup.widget30C = (void *)setup_cue;
    g_setupScreen = &setup;
#endif
    ScenarioSetup_HideOptionsCue();
    assert(!stopped && hidden == setup_cue && hidden_value == 0);

    /* Trial Catalog OPTIONS cue: clicking the cue or its unnamed C-Up child resolves to the shortcut slot (36)
     * in active browsing state (state == 3), selects as shortcut (returns 0 without altering selection), and
     * CTrialCatalogue_HandleTrialOptionRelease transitions to state 8 (Screen 11 Compact Options) on C-Up (control 0). */
    catalogue.state = 3;
    catalogue.selection = 2;
    catalogue_cue.resource = 337;
    catalogue_cue.alpha = 255;
    cue_child.id = -1; /* unnamed child C-Up prompt image */
    other_widget.id = 999;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(cue_child.parent, &catalogue_cue);
    GUEST_SET(catalogue.item, &catalogue_cue);
    GUEST_SET(g_trialCatalogueScreen, &catalogue);
#else
    cue_child.parent = (Widget *)(void *)&catalogue_cue;
    catalogue.item = &catalogue_cue;
    g_trialCatalogueScreen = &catalogue;
#endif
    assert(Frontend_TrialPointerIndex((const Element *)(const void *)&catalogue_cue) == 36);
    assert(Frontend_TrialPointerIndex((const Element *)(const void *)&cue_child) == 36);
    assert(Frontend_TrialPointerIndex((const Element *)(const void *)&other_widget) == -1);
    assert(Frontend_TrialPointerSelect(36) == 0 && catalogue.selection == 2);
    assert(Frontend_TrialPointerSelect(-1) == -1 && Frontend_TrialPointerSelect(0) == -1);

    /* Non-active state blocks the OPTIONS cue pointer hit and select. */
    catalogue.state = 1;
    assert(Frontend_TrialPointerIndex((const Element *)(const void *)&catalogue_cue) == -1);
    assert(Frontend_TrialPointerSelect(36) == -1);
    catalogue.state = 3;

    /* Button event 10 with control 0 (C-Up) triggers Compact Options (state = 8); control 10 (Z) does not. */
    handled_count = 0;
    last_sound = -1;
    assert(CTrialCatalogue_HandleTrialOptionRelease(NULL, NULL, 3u << 16, 10) == 0);
    assert(catalogue.state == 3 && handled_count == 0 && last_sound == -1);
    assert(CTrialCatalogue_HandleTrialOptionRelease(NULL, NULL, 3u << 16, 0) == 0);
    assert(catalogue.state == 8 && catalogue_cue.alpha == 90 && handled_count == 1 && last_sound == 3708);

    /* The catalogue's confirm commits the chosen trial, opens Screen 25 and hides the catalogue's cue, group 337. */
    hidden = NULL;
    hidden_value = -1;
    catalogue.selection = 2;
    g_trialCatalogueStages[2].first = 4;
    g_trialCatalogueStages[2].second = 9;
    assert(CTrialCatalogue_ConfirmTrialStage() == 0);
    assert(stage_kind == 4 && stage_arena == 9 && choice == 25);
    assert(hidden == &catalogue_cue && hidden_value == 0);

    puts("screen 25 hides the options cue and trial catalog routes compact options shortcut");
    return 0;
}
