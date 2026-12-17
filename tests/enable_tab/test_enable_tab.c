/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Proves ENABLE ALL CHEATS and ENABLE ALL UNLOCKS read-side hooks on real game functions:
 *   1. ENABLE ALL CHEATS on exposes every Rage Wars cheat menu toggle and every cheat option / level bit.
 *   2. ENABLE ALL UNLOCKS on exposes every character, every trial map, and every profile weapon / achievement unlock.
 *   3. Turning either row off restores the profile's own state unchanged.
 *   4. Serialized profile and game settings bytes written while both rows are on equal the bytes written with both off. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RG.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "TYPES.H"

/* Host toggles faked in-process for unit testing the game read-side hooks. */
static int g_hostAllCheats = 0;
static int g_hostAllUnlocks = 0;

int n64c_enable_all_cheats(void) { return g_hostAllCheats; }
int n64c_enable_all_unlocks(void) { return g_hostAllUnlocks; }

/* Game functions under test. */
extern void Menu_RefreshExtraOptionLocks(void);
extern s32 Option_UpdateOptionBit0Item(TextBoundsText *optionItem);
extern s32 Option_RefreshOptionBit1Item(struct MenuOptionLabel *optionItem);
extern s32 Option_UpdateOptionBit2Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit3Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit4Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit5Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit6Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit7Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit8Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit9Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit10Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit11Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit12Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit13Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit14Item(struct MenuOptionLabelView *item);
extern s32 Option_UpdateOptionBit15Item(struct MenuOptionLabelView *item);
extern s32 Menu_UpdateUnlockedOptionLabel(struct MenuOptionLabel *label, s32 optionMask, s32 *enabledText, s32 *disabledText);
extern s32 Encoded_FindUnlockedLevel(s32 index, s32 step, s32 mode);
extern s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex);
extern s32 Player_GetProfileAchievementFlag(Profile *profile, s32 achievementIndex);
extern s32 Player_TestAchievementFlag7(Profile *record, s32 index);
extern void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex);
extern void Player_SetAchievementFlagByIndex(Profile *player, s32 achievementIndex);
extern void Player_SetAchievementFlag7(Profile *record, s32 achievementIndex);
extern void Menu_RefreshCharacterUnlocks(void);
extern void Results_LoadTrialCompletionFlags(void);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

/* Guest-memory arena for 64-bit guest pointer translation. */
#if __SIZEOF_POINTER__ > 4
#define ARENA_BASE 0x80200000u
static unsigned char g_arena[65536];
static size_t g_arenaUsed = 16;

static void *arena_alloc(size_t bytes) {
    size_t aligned = (g_arenaUsed + 15u) & ~15u;
    assert(aligned + bytes <= sizeof g_arena);
    g_arenaUsed = aligned + bytes;
    memset(g_arena + aligned, 0, bytes);
    return g_arena + aligned;
}

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return NULL;
    assert(word >= ARENA_BASE && word - ARENA_BASE < sizeof g_arena);
    return g_arena + (word - ARENA_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (!host) return 0;
    const unsigned char *p = (const unsigned char *)host;
    if (p >= g_arena && p < g_arena + sizeof g_arena)
        return ARENA_BASE + (unsigned int)(p - g_arena);
    return 0x80300000u;
}
#else
static unsigned char g_arena[65536];
static size_t g_arenaUsed = 16;
static void *arena_alloc(size_t bytes) {
    size_t aligned = (g_arenaUsed + 15u) & ~15u;
    assert(aligned + bytes <= sizeof g_arena);
    g_arenaUsed = aligned + bytes;
    memset(g_arena + aligned, 0, bytes);
    return g_arena + aligned;
}
#endif

/* Game globals referenced by the TUs under test. */
Shared_Game g_gameSettings;
s32 g_menuOptionAvailabilityFlags;
u8 g_localPlayerProfiles[4][400];
s8 g_profileSlotIndices[4 * 400];
u8 g_profileUnlockedTrialBits[16];
s32 g_frontendKeyUnlockEntries[17][28];
s_CharacterData g_frontendKeyEntries[17];

#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_extraOptionsScreen;
N64cGuestPtr g_characterSelectionMenu;
N64cGuestPtr g_trialCatalogueScreen;
#else
NumberPadScreen *g_extraOptionsScreen;
SelectionScreenState *g_characterSelectionMenu;
ResultsOptionsScreen *g_trialCatalogueScreen;
#endif

/* Option text stubs referenced by OPTION.c. */
s32 g_menuOptionBit0EnabledText, g_menuOptionBit0DisabledText;
s32 g_menuOptionBit1EnabledText, g_menuOptionBit1DisabledText;
char g_menuOptionBit2EnabledText[4], g_menuOptionBit2DisabledText[4];
char g_menuOptionBit3EnabledText[4], g_menuOptionBit3DisabledText[4];
char g_menuOptionBit4EnabledText[4], g_menuOptionBit4DisabledText[4];
char g_menuOptionBit5EnabledText[4], g_menuOptionBit5DisabledText[4];
char g_menuOptionBit6EnabledText[4], g_menuOptionBit6DisabledText[4];
char g_menuOptionBit7EnabledText[4], g_menuOptionBit7DisabledText[4];
char g_menuOptionBit8EnabledText[4], g_menuOptionBit8DisabledText[4];
char g_menuOptionBit9EnabledText[4], g_menuOptionBit9DisabledText[4];
char g_menuOptionBit10EnabledText[4], g_menuOptionBit10DisabledText[4];
char g_menuOptionBit11EnabledText[4], g_menuOptionBit11DisabledText[4];
char g_menuOptionBit12EnabledText[4], g_menuOptionBit12DisabledText[4];
char g_menuOptionBit13EnabledText[4], g_menuOptionBit13DisabledText[4];
char g_menuOptionBit14EnabledText[4], g_menuOptionBit14DisabledText[4];
char g_menuOptionBit15EnabledText[4], g_menuOptionBit15DisabledText[4];

/* Widget tracking stubs for Menu_RefreshExtraOptionLocks and Menu_RefreshCharacterUnlocks. */
typedef struct {
    MenuWidget widget;
    u16 id;
    int flag100;
    int flag08;
} TrackedWidget;

static TrackedWidget g_widgets[64];
static int g_widgetCount;

static TrackedWidget *find_or_add_widget(u16 id) {
    for (int i = 0; i < g_widgetCount; ++i) {
        if (g_widgets[i].id == id) return &g_widgets[i];
    }
    assert(g_widgetCount < 64);
    TrackedWidget *w = &g_widgets[g_widgetCount++];
    memset(w, 0, sizeof *w);
    w->id = id;
    return w;
}

MenuWidget *Node_FindWidgetByResourceId(void *root, s32 id) {
    (void)root;
    return &find_or_add_widget((u16)id)->widget;
}

void Widget_SetWidgetFlag100(MenuWidget *record, int enable) {
    TrackedWidget *w = (TrackedWidget *)record;
    w->flag100 = enable;
}

void Widget_SetWidgetFlag08(SlotSelectionWidget *record, s32 enable) {
    TrackedWidget *w = (TrackedWidget *)record;
    w->flag08 = enable;
}

static int g_fakeMedalCount[4];
s32 Achieve_CountEarnedAchievements(s32 index) {
    return (index >= 0 && index < 4) ? g_fakeMedalCount[index] : 0;
}

static int g_trialWidgetsRefreshed;
void Results_RefreshTrialCatalogueWidgets(void) { g_trialWidgetsRefreshed++; }
s32 SmpButton_GetListSelection(void *b) { (void)b; return 0; }
void Menu_AdvanceTextRows(void) {}
void Cache_FreeMemory(void *p) { (void)p; }
s32 Results_IsUnlockLinked(s32 a, s32 b) { (void)a; (void)b; return 0; }

/* Place text stubs inside the arena on 64-bit if OPTION.c stores pointers via GUEST_SET. */
static void test_cheats_on_off_and_save_parity(void) {
    /* Screen 28 (Rage Wars cheat menu): thresholds at 6 (948), 10 (945), 12 (941), 14 (943). */
    NumberPadScreen *extra = (NumberPadScreen *)arena_alloc(sizeof *extra);
    void *win = arena_alloc(64);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_extraOptionsScreen, extra);
    GUEST_SET(extra->window, win);
#else
    g_extraOptionsScreen = extra;
    extra->window = win;
#endif
    extra->full = 0;

    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (int i = 0; i < 4; ++i) {
        g_profileSlotIndices[i * 400] = (i == 0) ? 0 : -1;
        g_fakeMedalCount[i] = 0;
    }

    const u16 lockIds[4] = {948, 945, 941, 943};

    /* Fresh profile with ENABLE ALL CHEATS off: all 4 cheat toggles locked. */
    g_hostAllCheats = 0;
    Menu_RefreshExtraOptionLocks();
    for (int i = 0; i < 4; ++i) {
        assert(find_or_add_widget(lockIds[i])->flag100 == 1);
    }

    /* Turn ENABLE ALL CHEATS on: all 4 cheat toggles unlocked without modifying profiles or extra->full. */
    g_hostAllCheats = 1;
    Menu_RefreshExtraOptionLocks();
    for (int i = 0; i < 4; ++i) {
        assert(find_or_add_widget(lockIds[i])->flag100 == 0);
    }
    assert(extra->full == 0);

    /* Turn ENABLE ALL CHEATS off: restores profile's own state (0 medals -> all locked; 10 medals -> 6 and 10 unlocked). */
    g_hostAllCheats = 0;
    Menu_RefreshExtraOptionLocks();
    for (int i = 0; i < 4; ++i) {
        assert(find_or_add_widget(lockIds[i])->flag100 == 1);
    }
    g_fakeMedalCount[0] = 10;
    Menu_RefreshExtraOptionLocks();
    assert(find_or_add_widget(948)->flag100 == 0);
    assert(find_or_add_widget(945)->flag100 == 0);
    assert(find_or_add_widget(941)->flag100 == 1);
    assert(find_or_add_widget(943)->flag100 == 1);

    /* Legacy cheat option availability bits (g_menuOptionAvailabilityFlags & Encoded_FindUnlockedLevel). */
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_menuOptionAvailabilityFlags = 0;

    /* Test Option_UpdateOptionBit0..15, Menu_UpdateUnlockedOptionLabel, and Encoded_FindUnlockedLevel. */
    TextBoundsText *opt0 = (TextBoundsText *)arena_alloc(sizeof *opt0);
    struct MenuOptionLabel *opt1 = (struct MenuOptionLabel *)arena_alloc(sizeof *opt1);
    struct MenuOptionLabelView *optN = (struct MenuOptionLabelView *)arena_alloc(sizeof *optN);
    s32 (*const bitUpdaters[14])(struct MenuOptionLabelView *) = {
        Option_UpdateOptionBit2Item,  Option_UpdateOptionBit3Item,  Option_UpdateOptionBit4Item,
        Option_UpdateOptionBit5Item,  Option_UpdateOptionBit6Item,  Option_UpdateOptionBit7Item,
        Option_UpdateOptionBit8Item,  Option_UpdateOptionBit9Item,  Option_UpdateOptionBit10Item,
        Option_UpdateOptionBit11Item, Option_UpdateOptionBit12Item, Option_UpdateOptionBit13Item,
        Option_UpdateOptionBit14Item, Option_UpdateOptionBit15Item,
    };
    struct MenuOptionLabel *lbl = (struct MenuOptionLabel *)arena_alloc(sizeof *lbl);
    s32 *onText = (s32 *)arena_alloc(sizeof *onText);
    s32 *offText = (s32 *)arena_alloc(sizeof *offText);

    g_hostAllCheats = 0;
    opt0->flags = 0;
    Option_UpdateOptionBit0Item(opt0);
    assert((opt0->flags & 0x01000000) == 0);
    opt1->flags = 0;
    Option_RefreshOptionBit1Item(opt1);
    assert((opt1->flags & 0x01000000) == 0);
    for (int i = 0; i < 14; ++i) {
        optN->flags = 0;
        bitUpdaters[i](optN);
        assert((optN->flags & 0x01000000) == 0);
    }
    for (int bit = 0; bit < 16; ++bit) {
        lbl->flags = 0;
        Menu_UpdateUnlockedOptionLabel(lbl, 1 << bit, onText, offText);
        assert((lbl->flags & 0x01000000) == 0);
    }
    assert(Encoded_FindUnlockedLevel(0, 1, 1) == -1);

    g_hostAllCheats = 1;
    opt0->flags = 0;
    Option_UpdateOptionBit0Item(opt0);
    assert((opt0->flags & 0x01000000) != 0);
    opt1->flags = 0;
    Option_RefreshOptionBit1Item(opt1);
    assert((opt1->flags & 0x01000000) != 0);
    for (int i = 0; i < 14; ++i) {
        optN->flags = 0;
        bitUpdaters[i](optN);
        assert((optN->flags & 0x01000000) != 0);
    }
    for (int bit = 0; bit < 16; ++bit) {
        lbl->flags = 0;
        Menu_UpdateUnlockedOptionLabel(lbl, 1 << bit, onText, offText);
        assert((lbl->flags & 0x01000000) != 0);
    }
    for (int level = 0; level < 11; ++level) {
        assert(Encoded_FindUnlockedLevel(level, 1, 1) == level);
    }

    /* Turning off restores g_menuOptionAvailabilityFlags and g_gameSettings.unlockedLevels unchanged. */
    g_hostAllCheats = 0;
    assert(g_menuOptionAvailabilityFlags == 0);
    assert(g_gameSettings.unlockedLevels == 0);
    assert(Encoded_FindUnlockedLevel(0, 1, 1) == -1);
    g_menuOptionAvailabilityFlags = 0x00000020;
    lbl->flags = 0;
    Menu_UpdateUnlockedOptionLabel(lbl, 0x00000020, onText, offText);
    assert((lbl->flags & 0x01000000) != 0);
    lbl->flags = 0;
    Menu_UpdateUnlockedOptionLabel(lbl, 0x00000040, onText, offText);
    assert((lbl->flags & 0x01000000) == 0);
}

static void test_unlocks_on_off_and_save_parity(void) {
    /* Fresh profile with zeroed unlock state. */
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < 4; ++i) {
        g_profileSlotIndices[i * 400] = (i == 0) ? 0 : -1;
    }
    for (int i = 0; i < 17; ++i) {
        g_frontendKeyUnlockEntries[i][0] = i;
        g_frontendKeyEntries[i].id = (u16)(200 + i);
    }

    SelectionScreenState *charScreen = (SelectionScreenState *)arena_alloc(sizeof *charScreen);
    void *charRoot = arena_alloc(64);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_characterSelectionMenu, charScreen);
    GUEST_SET(charScreen->screen, charRoot);
#else
    g_characterSelectionMenu = charScreen;
    charScreen->screen = charRoot;
#endif

    ResultsOptionsScreen *trialScreen = (ResultsOptionsScreen *)arena_alloc(sizeof *trialScreen);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_trialCatalogueScreen, trialScreen);
#else
    g_trialCatalogueScreen = trialScreen;
#endif
    trialScreen->player = 0;
    g_gameSettings.controllerMode = 1; /* 1P trials */

    /* Snapshot the profile and settings bytes before turning ENABLE ALL UNLOCKS on. */
    u8 savedProfilesOff[sizeof g_localPlayerProfiles];
    Shared_Game savedSettingsOff;
    memcpy(savedProfilesOff, g_localPlayerProfiles, sizeof savedProfilesOff);
    memcpy(&savedSettingsOff, &g_gameSettings, sizeof savedSettingsOff);

    /* OFF state on fresh profile: only default character slot 1 enabled in Arcade (trialKind 0), 0 trial maps owned, profile weapon flags 0. */
    g_hostAllUnlocks = 0;
    g_gameSettings.controllerMode = 0;
    Menu_RefreshCharacterUnlocks();
    for (int i = 0; i < 17; ++i) {
        int expectedDisabled = (i == 1) ? 0 : 1;
        assert(find_or_add_widget((u16)(200 + i))->flag100 == expectedDisabled);
    }
    g_gameSettings.controllerMode = 1;
    Results_LoadTrialCompletionFlags();
    for (int i = 0; i < 36; ++i) {
        assert(Defs_TestBit(trialScreen->owned, i) == 0);
    }
    for (int i = 0; i < 16; ++i) {
        assert(Player_HasProfileUnlockFlag(g_localPlayerProfiles[0], i) == 0);
        assert(Player_GetProfileAchievementFlag((Profile *)g_localPlayerProfiles[0], i) == 0);
    }

    /* ON state on fresh profile: every character, every trial map, and every profile unlock reads as available. */
    g_hostAllUnlocks = 1;
    g_gameSettings.controllerMode = 0;
    Menu_RefreshCharacterUnlocks();
    for (int i = 0; i < 17; ++i) {
        assert(find_or_add_widget((u16)(200 + i))->flag100 == 0);
    }
    g_gameSettings.controllerMode = 1;
    Results_LoadTrialCompletionFlags();
    for (int i = 0; i < 36; ++i) {
        assert(Defs_TestBit(trialScreen->owned, i) == 1);
    }
    for (int i = 0; i < 18; ++i) {
        assert(Player_HasProfileUnlockFlag(g_localPlayerProfiles[0], i) == 1);
        assert(Player_GetProfileAchievementFlag((Profile *)g_localPlayerProfiles[0], i) == 1);
    }

    /* Save bytes while ENABLE ALL UNLOCKS is ON must equal the save bytes written while OFF. */
    assert(memcmp(g_localPlayerProfiles, savedProfilesOff, sizeof savedProfilesOff) == 0);
    assert(memcmp(&g_gameSettings, &savedSettingsOff, sizeof savedSettingsOff) == 0);

    /* Turn ENABLE ALL UNLOCKS OFF again: restores the profile's own state unchanged. */
    g_hostAllUnlocks = 0;
    g_gameSettings.controllerMode = 0;
    Menu_RefreshCharacterUnlocks();
    for (int i = 0; i < 17; ++i) {
        int expectedDisabled = (i == 1) ? 0 : 1;
        assert(find_or_add_widget((u16)(200 + i))->flag100 == expectedDisabled);
    }
    g_gameSettings.controllerMode = 1;
    Results_LoadTrialCompletionFlags();
    for (int i = 0; i < 36; ++i) {
        assert(Defs_TestBit(trialScreen->owned, i) == 0);
    }
    for (int i = 0; i < 16; ++i) {
        assert(Player_HasProfileUnlockFlag(g_localPlayerProfiles[0], i) == 0);
        assert(Player_GetProfileAchievementFlag((Profile *)g_localPlayerProfiles[0], i) == 0);
    }

    /* Profile with partial progress: ON exposes all, OFF restores exact partial progress. */
    Player_SetAchievementFlag7((Profile *)g_localPlayerProfiles[0], 5);
    Player_SetAchievementFlag2F((Profile *)g_localPlayerProfiles[0], 3);
    Player_SetAchievementFlagByIndex((Profile *)g_localPlayerProfiles[0], 4);
    Defs_SetBitValue(((struct ResultsPreviewProfile *)g_localPlayerProfiles[0])->single, 7, 1);
    memcpy(savedProfilesOff, g_localPlayerProfiles, sizeof savedProfilesOff);

    g_hostAllUnlocks = 1;
    g_gameSettings.controllerMode = 0;
    Menu_RefreshCharacterUnlocks();
    g_gameSettings.controllerMode = 1;
    Results_LoadTrialCompletionFlags();
    assert(memcmp(g_localPlayerProfiles, savedProfilesOff, sizeof savedProfilesOff) == 0);

    g_hostAllUnlocks = 0;
    g_gameSettings.controllerMode = 0;
    Menu_RefreshCharacterUnlocks();
    assert(find_or_add_widget(205)->flag100 == 0);
    assert(find_or_add_widget(206)->flag100 == 1);
    g_gameSettings.controllerMode = 1;
    Results_LoadTrialCompletionFlags();
    assert(Defs_TestBit(trialScreen->owned, 7) == 1);
    assert(Defs_TestBit(trialScreen->owned, 8) == 0);
    assert(Player_HasProfileUnlockFlag(g_localPlayerProfiles[0], 3) == 1);
    assert(Player_HasProfileUnlockFlag(g_localPlayerProfiles[0], 2) == 0);
    assert(Player_GetProfileAchievementFlag((Profile *)g_localPlayerProfiles[0], 4) == 1);
    assert(Player_GetProfileAchievementFlag((Profile *)g_localPlayerProfiles[0], 5) == 0);
}

int main(void) {
    test_cheats_on_off_and_save_parity();
    test_unlocks_on_off_and_save_parity();
    printf("enable_tab unit tests: PASS\n");
    return 0;
}
