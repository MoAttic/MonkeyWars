/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Proves the game side of the Cheats screen: each cheat's setting bit, the achievement total that unlocks it, the code
 * that opens every cheat, and the credits lines. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "PORT/CHEATS.H"
#include "TYPES.H"

static int g_hostAllCheats;
int mwui_enable_all_cheats(void) { return g_hostAllCheats; }

Shared_Game g_gameSettings;
/* The settings' first word holds the cheat bits. */
#define SETTINGS_WORD (*(s32 *)&g_gameSettings)
s8 g_profileSlotIndices[4 * 400];
static int g_medals[4];
s32 Achieve_CountEarnedAchievements(s32 index) { return index >= 0 && index < 4 ? g_medals[index] : 0; }

#if __SIZEOF_POINTER__ > 4
#define ARENA_BASE 0x80200000u
static unsigned char g_arena[4096];
static size_t g_used = 16;

static void *arena_alloc(size_t bytes) {
    size_t at = (g_used + 15u) & ~15u;
    assert(at + bytes <= sizeof g_arena);
    g_used = at + bytes;
    memset(g_arena + at, 0, bytes);
    return g_arena + at;
}

void *guest_pointer(unsigned int word) {
    if (word == 0) return NULL;
    assert(word >= ARENA_BASE && word - ARENA_BASE < sizeof g_arena);
    return g_arena + (word - ARENA_BASE);
}

static unsigned int word_of(const void *host) {
    return ARENA_BASE + (unsigned int)((const unsigned char *)host - g_arena);
}
__typeof__(g_creditsLocalizedLines[0]) g_creditsLocalizedLines[2];
#else
char **g_creditsLocalizedLines[2];
#endif
u8 g_languageIndex;
struct ControllerProfile g_combinedControllerProfile;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        assert(0);
    }
}

static void reset(void) {
    int i;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (i = 0; i < 4; ++i) {
        g_profileSlotIndices[i * 400] = i == 0 ? 0 : -1;
        g_medals[i] = 0;
    }
    g_hostAllCheats = 0;
    Cheat_Reset();
}

static void test_locks(void) {
    static const int need[CHEAT_COUNT] = {6, 10, 12, 14};
    int i, total;

    reset();
    for (i = 0; i < CHEAT_COUNT; ++i) {
        check(Cheat_Need(i) == need[i], "each cheat names the achievements that unlock it");
        check(Cheat_Locked(i), "a fresh profile has every cheat locked");
    }
    g_medals[0] = 10;
    check(Cheat_Total() == 10, "the total counts the profile's achievements");
    check(!Cheat_Locked(0) && !Cheat_Locked(1) && Cheat_Locked(2) && Cheat_Locked(3),
          "ten achievements open the first two cheats");
    g_medals[1] = 99;
    check(Cheat_Total() == 10, "a profile slot that is not in use adds nothing");
    g_profileSlotIndices[400] = 1;
    g_medals[1] = 4;
    check(Cheat_Total() == 14, "every profile in use is added");
    for (i = 0; i < CHEAT_COUNT; ++i) check(!Cheat_Locked(i), "fourteen achievements open every cheat");
    reset();
    g_hostAllCheats = 1;
    total = Cheat_Total();
    check(total >= 14, "ENABLE ALL CHEATS reaches the highest threshold");
    for (i = 0; i < CHEAT_COUNT; ++i) check(!Cheat_Locked(i), "ENABLE ALL CHEATS opens every cheat");
    check(Cheat_Locked(-1) && Cheat_Locked(CHEAT_COUNT), "a cheat that does not exist is never open");
}

static void test_state(void) {
    reset();
    g_hostAllCheats = 1;
    Cheat_Set(0, 1);
    Cheat_Set(3, 1);
    check(Cheat_IsOn(0) && !Cheat_IsOn(1) && !Cheat_IsOn(2) && Cheat_IsOn(3), "a cheat is set and cleared on its own");
    check((SETTINGS_WORD & 0x08000000) && (SETTINGS_WORD & 0x20000000) && !(SETTINGS_WORD & 0x10000000),
          "the cheats are the game's own setting bits");
    Cheat_Set(0, 0);
    check(!Cheat_IsOn(0) && Cheat_IsOn(3), "clearing one leaves the others");
    Cheat_Set(2, 1);
    check(SETTINGS_WORD & 0x8,"the third cheat is bit 0x8");
    Cheat_Set(1, 1);
    check(SETTINGS_WORD & 0x10000000,"the second cheat is bit 0x10000000");
    reset();
    Cheat_Set(0, 1);
    check(!Cheat_IsOn(0), "a locked cheat cannot be turned on");
    SETTINGS_WORD |= 0x08000000;
    Cheat_Set(0, 0);
    check(Cheat_IsOn(0), "a locked cheat that was on keeps what the profile saved");
    Cheat_Set(-1, 1);
    Cheat_Set(CHEAT_COUNT, 1);
    check(!Cheat_IsOn(-1) && !Cheat_IsOn(CHEAT_COUNT), "a cheat that does not exist is off");
}

static void test_code(void) {
    int i;

    reset();
    check(!Cheat_Enter(0) && !Cheat_Enter(0x432) && !Cheat_Enter(0x1433), "buttons that are not the code do nothing");
    check(Cheat_Locked(0), "a wrong press opens nothing");
    check(Cheat_Enter(0x433), "the code is taken");
    for (i = 0; i < CHEAT_COUNT; ++i) check(!Cheat_Locked(i), "the code opens every cheat");
    Cheat_Reset();
    check(Cheat_Locked(0), "opening the screen again clears the code");
    g_combinedControllerProfile.buttons = 0x430;
    check(!Cheat_Poll() && Cheat_Locked(0), "the buttons held that are not the code do nothing");
    g_combinedControllerProfile.buttons = 0x433;
    check(Cheat_Poll() && !Cheat_Locked(3), "the code held on the controllers opens every cheat");
    g_combinedControllerProfile.buttons = 0;
    check(!Cheat_Locked(3), "letting go of the code keeps the cheats open until the screen opens again");
    Cheat_Reset();
    check(Cheat_Locked(0), "the code is cleared before the console opens the cheats");
    Cheat_UnlockAll();
    for (i = 0; i < CHEAT_COUNT; ++i) check(!Cheat_Locked(i), "the console's unlock opens every cheat");
    Cheat_Reset();
    check(Cheat_Locked(0), "the console's unlock ends when the screen opens again");
}

static void test_credits(void) {
#if __SIZEOF_POINTER__ > 4
    __typeof__(g_creditsLocalizedLines[0]) *lines = arena_alloc(4 * sizeof *lines);
    char *one = (char *)arena_alloc(8);
    char *two = (char *)arena_alloc(8);
    strcpy(one, "ONE");
    strcpy(two, "TWO");
    lines[0].gword = word_of(one);
    lines[1].gword = word_of(two);
    g_creditsLocalizedLines[0].gword = word_of(lines);
    g_creditsLocalizedLines[1].gword = word_of(lines);
#else
    static char *lines[4] = {"ONE", "TWO", 0, 0};
    g_creditsLocalizedLines[0] = lines;
    g_creditsLocalizedLines[1] = lines;
#endif
    g_languageIndex = 0;
    check(Credits_Line(0) && !strcmp(Credits_Line(0), "ONE"), "the first credits line is read");
    check(Credits_Line(1) && !strcmp(Credits_Line(1), "TWO"), "the next credits line is read");
    check(Credits_Line(2) == NULL, "past the last line there is nothing");
    check(Credits_Line(-1) == NULL, "before the first line there is nothing");
}

int main(void) {
    test_locks();
    test_state();
    test_code();
    test_credits();
    puts("cheat_state ok");
    return 0;
}
